#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include <atomic>
#include <cstring>

#include "../VxIpc.h"
#include "../PayloadCore/HookEngine.h"
#include "../PayloadCore/Config.h"

#pragma section(".gadget", read, execute)
extern "C" __declspec(allocate(".gadget")) const unsigned char g_vxVsyncGadget[] = { 0x31, 0xC0, 0xC3 };

namespace {

HMODULE g_hModule = nullptr;
HANDLE  g_workerThread = nullptr;
HANDLE  g_stopEvent = nullptr;
HANDLE  g_ipcMap = nullptr;
vx_ipc::StatusBlock* g_ipc = nullptr;

bool g_pinnedInEmu = false;
std::atomic<bool> g_shuttingDown{ false };
std::atomic<bool> g_armed{ true };
std::atomic<bool> g_rearmRequested{ false };
std::atomic<bool> g_unhookRequested{ false };
std::atomic<long> g_inFlightHooks{ 0 };

struct InFlightGuard {
    InFlightGuard()  { g_inFlightHooks.fetch_add(1, std::memory_order_acq_rel); }
    ~InFlightGuard() { g_inFlightHooks.fetch_sub(1, std::memory_order_acq_rel); }
};

using PFN_wglGetProcAddress    = PROC(WINAPI*)(LPCSTR);
using PFN_wglSwapIntervalEXT   = BOOL(WINAPI*)(int);
using PFN_wglSwapIntervalSGI   = int(WINAPI*)(int);
using PFN_eglSwapInterval      = unsigned int(WINAPI*)(void*, int);
using PFN_DxgiPresent          = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);

PFN_wglGetProcAddress  g_origWglGetProcAddress  = nullptr;
PFN_wglSwapIntervalEXT g_origWglSwapIntervalEXT = nullptr;
PFN_wglSwapIntervalSGI g_origWglSwapIntervalSGI = nullptr;
PFN_eglSwapInterval    g_origEglSwapInterval    = nullptr;
PFN_DxgiPresent        g_origDxgiPresent        = nullptr;

bool g_hookedGetProc = false;
bool g_hookedWglExt  = false;
bool g_hookedWglSgi  = false;
bool g_hookedEgl     = false;
bool g_hookedDxgi    = false;
bool g_dxgiProbed    = false;

vortex::payload::HookEngine& GetHooks() {
    static vortex::payload::HookEngine engine;
    return engine;
}

inline bool IsVsyncActive() {
    return !g_shuttingDown.load(std::memory_order_relaxed) &&
           g_armed.load(std::memory_order_relaxed);
}

BOOL WINAPI Hook_WglSwapIntervalEXT(int interval) {
    InFlightGuard guard;
    if (!IsVsyncActive()) {
        return g_origWglSwapIntervalEXT ? g_origWglSwapIntervalEXT(interval) : TRUE;
    }
    return g_origWglSwapIntervalEXT ? g_origWglSwapIntervalEXT(0) : TRUE;
}

int WINAPI Hook_WglSwapIntervalSGI(int interval) {
    InFlightGuard guard;
    if (!IsVsyncActive()) {
        return g_origWglSwapIntervalSGI ? g_origWglSwapIntervalSGI(interval) : 0;
    }
    return g_origWglSwapIntervalSGI ? g_origWglSwapIntervalSGI(0) : 0;
}

PROC WINAPI Hook_WglGetProcAddress(LPCSTR procName) {
    InFlightGuard guard;
    PROC p = g_origWglGetProcAddress ? g_origWglGetProcAddress(procName) : nullptr;
    if (!p || !procName || !IsVsyncActive()) {
        return p;
    }

    if (std::strcmp(procName, "wglSwapIntervalEXT") == 0) {
        if (!g_hookedWglExt) {
            g_hookedWglExt = GetHooks().InstallInline("ICD!wglSwapIntervalEXT",
                                                      reinterpret_cast<void*>(p),
                                                      reinterpret_cast<void*>(&Hook_WglSwapIntervalEXT),
                                                      reinterpret_cast<void**>(&g_origWglSwapIntervalEXT));
        }
        if (g_hookedWglExt) {
            typedef BOOL(WINAPI* PFN_SET)(int);
            reinterpret_cast<PFN_SET>(Hook_WglSwapIntervalEXT)(0);
        }
    } else if (std::strcmp(procName, "wglSwapIntervalSGI") == 0) {
        if (!g_hookedWglSgi) {
            g_hookedWglSgi = GetHooks().InstallInline("ICD!wglSwapIntervalSGI",
                                                      reinterpret_cast<void*>(p),
                                                      reinterpret_cast<void*>(&Hook_WglSwapIntervalSGI),
                                                      reinterpret_cast<void**>(&g_origWglSwapIntervalSGI));
        }
    }
    return p;
}

unsigned int WINAPI Hook_EglSwapInterval(void* dpy, int interval) {
    InFlightGuard guard;
    if (!IsVsyncActive()) {
        return g_origEglSwapInterval ? g_origEglSwapInterval(dpy, interval) : 1;
    }
    return g_origEglSwapInterval ? g_origEglSwapInterval(dpy, 0) : 1;
}

HRESULT STDMETHODCALLTYPE Hook_DxgiPresent(IDXGISwapChain* sc, UINT syncInterval, UINT flags) {
    InFlightGuard guard;
    if (IsVsyncActive()) {
        syncInterval = 0;
    }
    return g_origDxgiPresent ? g_origDxgiPresent(sc, syncInterval, flags) : S_OK;
}

void TryInstallDxgiVtableHook() {
    if (g_hookedDxgi || g_dxgiProbed) return;
    HMODULE hD3d11 = GetModuleHandleW(L"d3d11.dll");
    HMODULE hDxgi = GetModuleHandleW(L"dxgi.dll");
    if (!hD3d11 || !hDxgi) return;

    g_dxgiProbed = true;
    using PFN_D3D11CreateDeviceAndSwapChain = HRESULT(WINAPI*)(
        IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT,
        UINT, const DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**, ID3D11Device**,
        D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    auto pCreate = reinterpret_cast<PFN_D3D11CreateDeviceAndSwapChain>(
        GetProcAddress(hD3d11, "D3D11CreateDeviceAndSwapChain"));
    if (!pCreate) return;

    HWND hDummy = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPEDWINDOW, 0, 0, 16, 16,
                                  nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hDummy) return;

    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferCount = 1;
    scd.BufferDesc.Width = 16;
    scd.BufferDesc.Height = 16;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hDummy;
    scd.SampleDesc.Count = 1;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    IDXGISwapChain* sc = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = pCreate(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &fl, 1,
                         D3D11_SDK_VERSION, &scd, &sc, &dev, nullptr, &ctx);
    if (FAILED(hr)) {
        hr = pCreate(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, &fl, 1,
                     D3D11_SDK_VERSION, &scd, &sc, &dev, nullptr, &ctx);
    }
    if (SUCCEEDED(hr) && sc) {
        void** vtbl = *reinterpret_cast<void***>(sc);
        if (vtbl && vtbl[8]) {
            g_hookedDxgi = GetHooks().InstallVTable("IDXGISwapChain::Present",
                                                    &vtbl[8],
                                                    reinterpret_cast<void*>(&Hook_DxgiPresent),
                                                    reinterpret_cast<void**>(&g_origDxgiPresent));
        }
    }
    if (ctx) ctx->Release();
    if (dev) dev->Release();
    if (sc) sc->Release();
    DestroyWindow(hDummy);
}

void TryInstallVsyncHooks() {
    if (HMODULE hGl = GetModuleHandleW(L"opengl32.dll")) {
        if (!g_hookedGetProc) {
            if (void* fn = reinterpret_cast<void*>(GetProcAddress(hGl, "wglGetProcAddress"))) {
                g_hookedGetProc = GetHooks().InstallInline("opengl32!wglGetProcAddress", fn,
                                                           reinterpret_cast<void*>(&Hook_WglGetProcAddress),
                                                           reinterpret_cast<void**>(&g_origWglGetProcAddress));
            }
        }
        if (!g_hookedWglExt) {
            if (void* fn = reinterpret_cast<void*>(GetProcAddress(hGl, "wglSwapIntervalEXT"))) {
                g_hookedWglExt = GetHooks().InstallInline("opengl32!wglSwapIntervalEXT", fn,
                                                          reinterpret_cast<void*>(&Hook_WglSwapIntervalEXT),
                                                          reinterpret_cast<void**>(&g_origWglSwapIntervalEXT));
            }
        }
        if (!g_hookedWglSgi) {
            if (void* fn = reinterpret_cast<void*>(GetProcAddress(hGl, "wglSwapIntervalSGI"))) {
                g_hookedWglSgi = GetHooks().InstallInline("opengl32!wglSwapIntervalSGI", fn,
                                                          reinterpret_cast<void*>(&Hook_WglSwapIntervalSGI),
                                                          reinterpret_cast<void**>(&g_origWglSwapIntervalSGI));
            }
        }
    }

    if (!g_hookedEgl) {
        HMODULE hEgl = GetModuleHandleW(L"libEGL.dll");
        if (!hEgl) hEgl = GetModuleHandleW(L"libEGL_translator.dll");
        if (hEgl) {
            if (void* fn = reinterpret_cast<void*>(GetProcAddress(hEgl, "eglSwapInterval"))) {
                g_hookedEgl = GetHooks().InstallInline("libEGL!eglSwapInterval", fn,
                                                       reinterpret_cast<void*>(&Hook_EglSwapInterval),
                                                       reinterpret_cast<void**>(&g_origEglSwapInterval));
            }
        }
    }

    TryInstallDxgiVtableHook();
}

void WaitForInFlightHooks(DWORD maxWaitMs) {
    ULONGLONG deadline = GetTickCount64() + maxWaitMs;
    while (g_inFlightHooks.load(std::memory_order_acquire) > 0 && GetTickCount64() < deadline) {
        Sleep(5);
    }
}

void PublishSyncIpc() {
    if (g_ipcMap) return;
    wchar_t mapName[96] = { 0 };
    vx_ipc::MakeSyncMapName(GetCurrentProcessId(), mapName, _countof(mapName));
    g_ipcMap = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                  sizeof(vx_ipc::StatusBlock), mapName);
    if (g_ipcMap) {
        g_ipc = reinterpret_cast<vx_ipc::StatusBlock*>(
            MapViewOfFile(g_ipcMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(vx_ipc::StatusBlock)));
        if (g_ipc) {
            std::memset(g_ipc, 0, sizeof(*g_ipc));
            g_ipc->magic = vx_ipc::kMagic;
            g_ipc->version = vx_ipc::kVersion;
            g_ipc->pid = GetCurrentProcessId();
            g_ipc->armed = 1;
            g_ipc->hooksActive = 0;
        }
    }
}

void CloseSyncIpc() {
    if (g_ipc) {
        UnmapViewOfFile(g_ipc);
        g_ipc = nullptr;
    }
    if (g_ipcMap) {
        CloseHandle(g_ipcMap);
        g_ipcMap = nullptr;
    }
}

void DisarmVsyncHooks(bool suspendThreads) {
    g_armed.store(false, std::memory_order_release);
    if (g_ipc) {
        InterlockedExchange(&g_ipc->armed, 0);
        InterlockedExchange(&g_ipc->hooksActive, 0);
    }
    WaitForInFlightHooks(150);
    GetHooks().RemoveAll(suspendThreads);
    g_hookedGetProc = false;
    g_hookedWglExt = false;
    g_hookedWglSgi = false;
    g_hookedEgl = false;
    g_hookedDxgi = false;
    g_dxgiProbed = false;
    g_origWglGetProcAddress = nullptr;
    g_origWglSwapIntervalEXT = nullptr;
    g_origWglSwapIntervalSGI = nullptr;
    g_origEglSwapInterval = nullptr;
    g_origDxgiPresent = nullptr;
}

void ShutdownHooks(bool suspendThreads) {
    g_shuttingDown.store(true, std::memory_order_release);
    DisarmVsyncHooks(suspendThreads);
    CloseSyncIpc();
}

DWORD WINAPI WorkerProc(LPVOID) {
    PublishSyncIpc();
    vortex::payload::ConfigStore::Instance().ForceReloadNow();
    auto initCfg = vortex::payload::ConfigStore::Instance().GetSnapshot(false);
    if (initCfg.unload == 0) {
        g_armed.store(true, std::memory_order_release);
        TryInstallVsyncHooks();
        if (g_ipc) {
            InterlockedExchange(&g_ipc->armed, 1);
            InterlockedExchange(&g_ipc->hooksActive, (g_hookedGetProc || g_hookedWglExt || g_hookedEgl || g_hookedDxgi) ? 1 : 0);
        }
    } else {
        g_armed.store(false, std::memory_order_release);
        if (g_ipc) InterlockedExchange(&g_ipc->armed, 0);
    }

    bool selfUnload = false;
    while (!g_shuttingDown.load(std::memory_order_acquire)) {
        if (g_unhookRequested.exchange(false, std::memory_order_acq_rel)) {
            if (!g_pinnedInEmu) {
                selfUnload = true;
                break;
            }
            DisarmVsyncHooks(true);
        }

        if (g_rearmRequested.exchange(false, std::memory_order_acq_rel)) {
            vortex::payload::ConfigStore::Instance().ForceReloadNow();
            g_armed.store(true, std::memory_order_release);
            TryInstallVsyncHooks();
            if (g_ipc) {
                InterlockedExchange(&g_ipc->armed, 1);
                InterlockedExchange(&g_ipc->hooksActive, (g_hookedGetProc || g_hookedWglExt || g_hookedEgl || g_hookedDxgi) ? 1 : 0);
            }
        }

        auto cfg = vortex::payload::ConfigStore::Instance().GetSnapshot(true);
        if (cfg.unload != 0) {
            if (!g_pinnedInEmu) {
                selfUnload = true;
                break;
            }
            if (g_armed.load(std::memory_order_acquire)) {
                DisarmVsyncHooks(true);
            }
        } else if (g_armed.load(std::memory_order_acquire)) {
            TryInstallVsyncHooks();
            if (g_ipc) {
                InterlockedExchange(&g_ipc->hooksActive, (g_hookedGetProc || g_hookedWglExt || g_hookedEgl || g_hookedDxgi) ? 1 : 0);
            }
        }

        if (WaitForSingleObject(g_stopEvent, 150) == WAIT_OBJECT_0) {
            break;
        }
    }

    ShutdownHooks(true);
    if (selfUnload && g_hModule) {
        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
        FreeLibraryAndExitThread(g_hModule, 0);
    }
    return 0;
}

} // namespace

static bool IsVortexSyncHookMessage(int code, LPARAM lParam) {
    if (code < 0) return false;
    if (lParam == 0) return true;
    if (code == HC_ACTION) {
        const auto* cwp = reinterpret_cast<const CWPSTRUCT*>(lParam);
        return (cwp->message == WM_NULL && cwp->lParam == vx_ipc::kHookMagicLParam);
    }
    return false;
}

extern "C" __declspec(dllexport) LRESULT CALLBACK VortexHook(int code, WPARAM wParam, LPARAM lParam) {
    if (IsVortexSyncHookMessage(code, lParam)) {
        g_unhookRequested.store(false, std::memory_order_release);
        g_rearmRequested.store(true, std::memory_order_release);
        g_armed.store(true, std::memory_order_release);
        if (g_ipc) InterlockedExchange(&g_ipc->armed, 1);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

extern "C" __declspec(dllexport) LRESULT CALLBACK VortexUnhook(int code, WPARAM wParam, LPARAM lParam) {
    if (IsVortexSyncHookMessage(code, lParam)) {
        g_rearmRequested.store(false, std::memory_order_release);
        g_armed.store(false, std::memory_order_release);
        g_unhookRequested.store(true, std::memory_order_release);
        if (g_ipc) InterlockedExchange(&g_ipc->armed, 0);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        g_hModule = hModule;
        DisableThreadLibraryCalls(hModule);
        if (vx_ipc::ShouldPinInHost()) {
            HMODULE pinned = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                               reinterpret_cast<LPCWSTR>(hModule), &pinned);
            g_pinnedInEmu = true;
        }
        g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        g_workerThread = CreateThread(nullptr, 0, WorkerProc, nullptr, 0, nullptr);
        break;
    case DLL_PROCESS_DETACH:
        g_shuttingDown.store(true, std::memory_order_release);
        if (g_stopEvent) SetEvent(g_stopEvent);
        if (lpReserved == nullptr) {
            if (g_workerThread) {
                WaitForSingleObject(g_workerThread, 1500);
                CloseHandle(g_workerThread);
                g_workerThread = nullptr;
            }
            if (g_stopEvent) {
                CloseHandle(g_stopEvent);
                g_stopEvent = nullptr;
            }
            ShutdownHooks(false);
        }
        break;
    }
    return TRUE;
}
