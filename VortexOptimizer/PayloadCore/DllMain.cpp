#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#include <psapi.h>

#include "../VxIpc.h"
#include "Config.h"
#include "HookEngine.h"
#include "GlPostProcessor.h"
#include "DxgiPostProcessor.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <unordered_set>

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

// Executable xor eax,eax; ret gadget for WH_GETMESSAGE handle-free mapping
#pragma section(".gadget", read, execute)
extern "C" __declspec(allocate(".gadget")) const unsigned char g_vxLoaderGadget[] = { 0x31, 0xC0, 0xC3 };

namespace {

using namespace vortex::payload;

HMODULE g_hSelf = nullptr;
HANDLE g_workerThread = nullptr;
HANDLE g_stopEvent = nullptr;
HANDLE g_ipcMap = nullptr;
vx_ipc::StatusBlock* g_ipc = nullptr;

bool g_pinnedInEmu = false;
std::atomic<bool> g_shuttingDown{ false };
std::atomic<bool> g_armed{ true };
std::atomic<bool> g_rearmRequested{ false };
std::atomic<bool> g_unhookRequested{ false };
std::atomic<bool> g_preparedUnload{ false };
std::atomic<long> g_inFlight{ 0 };
HookEngine& GetHooks() {
    static HookEngine* h = new HookEngine();
    return *h;
}

using PFN_GdiSwapBuffers = BOOL(WINAPI*)(HDC);
using PFN_WglSwapBuffers = BOOL(WINAPI*)(HDC);
using PFN_EglSwapBuffers = unsigned int(WINAPI*)(void*, void*);
using PFN_DxgiPresent = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);

PFN_GdiSwapBuffers g_origGdiSwapBuffers = nullptr;
PFN_WglSwapBuffers g_origWglSwapBuffers = nullptr;
PFN_EglSwapBuffers g_origEglSwapBuffers = nullptr;
PFN_DxgiPresent g_origDxgiPresent = nullptr;

bool g_hookedGdi = false;
bool g_hookedWgl = false;
bool g_hookedEgl = false;
bool g_hookedDxgi = false;
bool g_dxgiProbed = false;
double g_prevTimerResMs = 0.0;

thread_local int tl_swapDepth = 0;
thread_local bool tl_threadBoosted = false;

SRWLOCK g_uncapLock = SRWLOCK_INIT;
std::unordered_set<uintptr_t> g_uncappedCtxs;

struct InFlightGuard {
    InFlightGuard() { g_inFlight.fetch_add(1, std::memory_order_acquire); }
    ~InFlightGuard() { g_inFlight.fetch_sub(1, std::memory_order_release); }
};

void BoostRenderThreadOnce() {
    if (tl_threadBoosted) return;
    tl_threadBoosted = true;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    HMODULE hAvrt = LoadLibraryW(L"avrt.dll");
    if (hAvrt) {
        using PFN_AvSet = HANDLE(WINAPI*)(LPCWSTR, LPDWORD);
        auto pAvSet = reinterpret_cast<PFN_AvSet>(GetProcAddress(hAvrt, "AvSetMmThreadCharacteristicsW"));
        if (pAvSet) {
            DWORD idx = 0;
            pAvSet(L"Games", &idx);
        }
    }
}

using PFN_wglGetCurrentContext = HGLRC(WINAPI*)();
PFN_wglGetCurrentContext GetWglCurrentContextFn() {
    HMODULE hGl = GetModuleHandleW(L"opengl32.dll");
    return hGl ? reinterpret_cast<PFN_wglGetCurrentContext>(GetProcAddress(hGl, "wglGetCurrentContext")) : nullptr;
}

void ApplyWglUncapOnce(HGLRC rc) {
    if (!rc) return;
    uintptr_t k = reinterpret_cast<uintptr_t>(rc);
    AcquireSRWLockShared(&g_uncapLock);
    bool seen = (g_uncappedCtxs.find(k) != g_uncappedCtxs.end());
    ReleaseSRWLockShared(&g_uncapLock);
    if (seen) return;

    AcquireSRWLockExclusive(&g_uncapLock);
    g_uncappedCtxs.insert(k);
    ReleaseSRWLockExclusive(&g_uncapLock);

    HMODULE hGl = GetModuleHandleW(L"opengl32.dll");
    if (!hGl) return;
    using PFN_wglGPA = void* (WINAPI*)(const char*);
    auto pGPA = reinterpret_cast<PFN_wglGPA>(GetProcAddress(hGl, "wglGetProcAddress"));
    if (!pGPA) return;
    using PFN_wglSwapIntervalEXT = BOOL(WINAPI*)(int);
    auto pInterval = reinterpret_cast<PFN_wglSwapIntervalEXT>(pGPA("wglSwapIntervalEXT"));
    if (pInterval) pInterval(0);
}

void* GetEglCurrentContext() {
    HMODULE hEgl = GetModuleHandleW(L"libEGL.dll");
    if (!hEgl) return nullptr;
    using PFN_eglGetCurrentContext = void* (WINAPI*)();
    auto fn = reinterpret_cast<PFN_eglGetCurrentContext>(GetProcAddress(hEgl, "eglGetCurrentContext"));
    return fn ? fn() : nullptr;
}

void ApplyEglUncapOnce(void* dpy, void* ctx) {
    if (!dpy || !ctx) return;
    uintptr_t k = reinterpret_cast<uintptr_t>(ctx);
    AcquireSRWLockShared(&g_uncapLock);
    bool seen = (g_uncappedCtxs.find(k) != g_uncappedCtxs.end());
    ReleaseSRWLockShared(&g_uncapLock);
    if (seen) return;

    AcquireSRWLockExclusive(&g_uncapLock);
    g_uncappedCtxs.insert(k);
    ReleaseSRWLockExclusive(&g_uncapLock);

    HMODULE hEgl = GetModuleHandleW(L"libEGL.dll");
    if (!hEgl) return;
    using PFN_eglSwapInterval = unsigned int(WINAPI*)(void*, int);
    auto fn = reinterpret_cast<PFN_eglSwapInterval>(GetProcAddress(hEgl, "eglSwapInterval"));
    if (fn) fn(dpy, 0);
}

inline bool ShouldProcessFrame() {
    return !g_shuttingDown.load(std::memory_order_relaxed) &&
           g_armed.load(std::memory_order_relaxed);
}

BOOL WINAPI Hook_GdiSwapBuffers(HDC hdc) {
    InFlightGuard guard;
    if (tl_swapDepth == 0 && ShouldProcessFrame()) {
        ++tl_swapDepth;
        BoostRenderThreadOnce();
        if (auto pWglCur = GetWglCurrentContextFn()) {
            if (HGLRC rc = pWglCur()) {
                ApplyWglUncapOnce(rc);
                GlPostManager::Instance().OnPresent(rc, hdc, nullptr, false, "gdi32!SwapBuffers");
            }
        }
        BOOL ok = g_origGdiSwapBuffers ? g_origGdiSwapBuffers(hdc) : FALSE;
        --tl_swapDepth;
        return ok;
    }
    return g_origGdiSwapBuffers ? g_origGdiSwapBuffers(hdc) : FALSE;
}

BOOL WINAPI Hook_WglSwapBuffers(HDC hdc) {
    InFlightGuard guard;
    if (tl_swapDepth == 0 && ShouldProcessFrame()) {
        ++tl_swapDepth;
        BoostRenderThreadOnce();
        if (auto pWglCur = GetWglCurrentContextFn()) {
            if (HGLRC rc = pWglCur()) {
                ApplyWglUncapOnce(rc);
                GlPostManager::Instance().OnPresent(rc, hdc, nullptr, false, "opengl32!wglSwapBuffers");
            }
        }
        BOOL ok = g_origWglSwapBuffers ? g_origWglSwapBuffers(hdc) : FALSE;
        --tl_swapDepth;
        return ok;
    }
    return g_origWglSwapBuffers ? g_origWglSwapBuffers(hdc) : FALSE;
}

void QueryEglSurfaceDims(void* dpy, void* surf, int& outW, int& outH) {
    outW = 0; outH = 0;
    HMODULE hEgl = GetModuleHandleW(L"libEGL.dll");
    if (!hEgl) return;
    using PFN_eglQuerySurface = unsigned int(WINAPI*)(void*, void*, int, int*);
    auto fn = reinterpret_cast<PFN_eglQuerySurface>(GetProcAddress(hEgl, "eglQuerySurface"));
    if (fn) {
        fn(dpy, surf, 0x3057 /*EGL_WIDTH*/, &outW);
        fn(dpy, surf, 0x3056 /*EGL_HEIGHT*/, &outH);
    }
}

unsigned int WINAPI Hook_EglSwapBuffers(void* dpy, void* surf) {
    InFlightGuard guard;
    if (tl_swapDepth == 0 && ShouldProcessFrame()) {
        ++tl_swapDepth;
        BoostRenderThreadOnce();
        if (void* ectx = GetEglCurrentContext()) {
            ApplyEglUncapOnce(dpy, ectx);
            int ew = 0, eh = 0;
            QueryEglSurfaceDims(dpy, surf, ew, eh);
            GlPostManager::Instance().OnPresent(ectx, nullptr, GetForegroundWindow(), true, "libEGL!eglSwapBuffers", ew, eh);
        }
        unsigned int ok = g_origEglSwapBuffers ? g_origEglSwapBuffers(dpy, surf) : 0;
        --tl_swapDepth;
        return ok;
    }
    return g_origEglSwapBuffers ? g_origEglSwapBuffers(dpy, surf) : 0;
}

HRESULT STDMETHODCALLTYPE Hook_DxgiPresent(IDXGISwapChain* sc, UINT syncInterval, UINT flags) {
    InFlightGuard guard;
    if (tl_swapDepth == 0 && ShouldProcessFrame()) {
        ++tl_swapDepth;
        BoostRenderThreadOnce();
        DxgiPostManager::Instance().OnPresent(sc, GlPostManager::Instance().HasRecentChildGlViewport());
        HRESULT hr = g_origDxgiPresent ? g_origDxgiPresent(sc, syncInterval, flags) : S_OK;
        --tl_swapDepth;
        return hr;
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

void TryInstallPresentHooks() {
    if (!g_hookedGdi) {
        if (HMODULE hGdi = GetModuleHandleW(L"gdi32.dll")) {
            if (void* fn = reinterpret_cast<void*>(GetProcAddress(hGdi, "SwapBuffers"))) {
                g_hookedGdi = GetHooks().InstallInline("gdi32!SwapBuffers", fn,
                                                       reinterpret_cast<void*>(&Hook_GdiSwapBuffers),
                                                       reinterpret_cast<void**>(&g_origGdiSwapBuffers));
            }
        }
    }
    if (!g_hookedWgl) {
        if (HMODULE hGl = GetModuleHandleW(L"opengl32.dll")) {
            if (void* fn = reinterpret_cast<void*>(GetProcAddress(hGl, "wglSwapBuffers"))) {
                g_hookedWgl = GetHooks().InstallInline("opengl32!wglSwapBuffers", fn,
                                                       reinterpret_cast<void*>(&Hook_WglSwapBuffers),
                                                       reinterpret_cast<void**>(&g_origWglSwapBuffers));
            }
        }
    }
    if (!g_hookedEgl) {
        if (HMODULE hEgl = GetModuleHandleW(L"libEGL.dll")) {
            if (void* fn = reinterpret_cast<void*>(GetProcAddress(hEgl, "eglSwapBuffers"))) {
                g_hookedEgl = GetHooks().InstallInline("libEGL!eglSwapBuffers", fn,
                                                       reinterpret_cast<void*>(&Hook_EglSwapBuffers),
                                                       reinterpret_cast<void**>(&g_origEglSwapBuffers));
            }
        }
    }
    TryInstallDxgiVtableHook();
}

void EnableTimerAndProcessBoost() {
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED);
    timeBeginPeriod(1);

    if (g_pinnedInEmu) {
        if (SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS) && g_ipc) {
            InterlockedExchange(&g_ipc->priorityAbove, 1);
        }
    }

    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    if (hNt) {
        using PFN_NtSetTimerResolution = LONG(NTAPI*)(ULONG, BOOLEAN, PULONG);
        auto fn = reinterpret_cast<PFN_NtSetTimerResolution>(GetProcAddress(hNt, "NtSetTimerResolution"));
        if (fn) {
            ULONG cur = 0;
            if (fn(5000, TRUE, &cur) == 0) {
                g_prevTimerResMs = static_cast<double>(cur) / 10000.0;
            }
        }
    }

    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
}

void LoadSiblingOptOnce() {
    if (!g_pinnedInEmu || !g_hSelf) return;
    if (GetModuleHandleW(L"vx_opt.dll")) return;
    wchar_t modPath[MAX_PATH] = { 0 };
    DWORD n = GetModuleFileNameW(g_hSelf, modPath, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    wchar_t* slash = wcsrchr(modPath, L'\\');
    if (!slash) return;
    *(slash + 1) = L'\0';
    wcscat_s(modPath, L"vx_opt.dll");
    if (GetFileAttributesW(modPath) != INVALID_FILE_ATTRIBUTES) {
        LoadLibraryW(modPath);
    }
}

void PublishIpcInit() {
    if (g_ipcMap) return;
    wchar_t mapName[96] = { 0 };
    vx_ipc::MakeCoreMapName(GetCurrentProcessId(), mapName, _countof(mapName));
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
            g_ipc->priorityAbove = 0;
        }
    }
}

void CloseIpc() {
    if (g_ipc) {
        UnmapViewOfFile(g_ipc);
        g_ipc = nullptr;
    }
    if (g_ipcMap) {
        CloseHandle(g_ipcMap);
        g_ipcMap = nullptr;
    }
}

void DisarmAllHooks() {
    g_armed.store(false, std::memory_order_release);
    if (g_ipc) {
        InterlockedExchange(&g_ipc->armed, 0);
        InterlockedExchange(&g_ipc->hooksActive, 0);
    }
    for (int i = 0; i < 40 && g_inFlight.load(std::memory_order_acquire) > 0; ++i) {
        Sleep(10);
    }
    GetHooks().RemoveAll(true);
    DxgiPostManager::Instance().ClearAll();
    g_hookedGdi = false;
    g_hookedWgl = false;
    g_hookedEgl = false;
    g_hookedDxgi = false;
    g_dxgiProbed = false;
    g_origGdiSwapBuffers = nullptr;
    g_origWglSwapBuffers = nullptr;
    g_origEglSwapBuffers = nullptr;
    g_origDxgiPresent = nullptr;
    {
        AcquireSRWLockExclusive(&g_uncapLock);
        g_uncappedCtxs.clear();
        ReleaseSRWLockExclusive(&g_uncapLock);
    }
    timeEndPeriod(1);
    SetThreadExecutionState(ES_CONTINUOUS);
    if (g_pinnedInEmu) {
        SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
        if (g_ipc) InterlockedExchange(&g_ipc->priorityAbove, 0);
    }
}

void BuildFxDumpText(const VisualConfig& cfg, char* txt, size_t cap) {
    auto glSum = GlPostManager::Instance().BuildSummary();
    auto dxSum = DxgiPostManager::Instance().BuildSummary();

    bool useDx = (!glSum.fxOk && dxSum.totalSwaps > 0);
    int w = useDx ? dxSum.w : glSum.primaryW;
    int h = useDx ? dxSum.h : glSum.primaryH;
    bool fxOk = useDx ? dxSum.fxOk : glSum.fxOk;
    int failCode = useDx ? dxSum.failCode : glSum.failCode;

    int pos = snprintf(txt, cap,
                       "vortex-engine r70 fx-dump (multi-context GL/WGL/EGL + DXGI)\n"
                       "hooks gdi32=%d wgl=%d egl=%d dxgi=%d timer_prev_ms=%.2f\n"
                       "fx_ok=%d fail_code=%d viewport=%dx%d lane=%s dialect=%s\n"
                       "swaps=%llu enhanced=%llu active_ctx=%llu dxgi_swaps=%llu dxgi_fx=%llu dxgi_ok=%d dxgi_fail=%d fps_hook=%.1f\n"
                       "preset=%d presetname=%s enh=%d sat=%.2f con=%.2f shp=%.2f warm=%.3f bloom=%.2f lift=%.2f mblur=%.2f vig=%.2f hdr=%.2f amb=%.2f\n",
                       g_hookedGdi ? 1 : 0, g_hookedWgl ? 1 : 0, g_hookedEgl ? 1 : 0, g_hookedDxgi ? 1 : 0,
                       g_prevTimerResMs,
                       fxOk ? 1 : 0, failCode, w, h,
                       useDx ? "dxgi!Present" : (glSum.lane[0] ? glSum.lane : "none"),
                       useDx ? "HLSL_4_0" : (glSum.dialect[0] ? glSum.dialect : "none"),
                       static_cast<unsigned long long>(glSum.totalSwaps),
                       static_cast<unsigned long long>(glSum.enhancedSwaps),
                       static_cast<unsigned long long>(glSum.activeContexts),
                       static_cast<unsigned long long>(dxSum.totalSwaps),
                       static_cast<unsigned long long>(dxSum.enhancedSwaps),
                       dxSum.fxOk ? 1 : 0,
                       dxSum.failCode,
                       glSum.fpsHook,
                       cfg.preset, cfg.presetName, cfg.ShouldEnhance() ? 1 : 0,
                       cfg.sat, cfg.con, cfg.shp, cfg.warm, cfg.bloom, cfg.lift, cfg.mblur, cfg.vig, cfg.hdr, cfg.amb);

    if (pos > 0 && static_cast<size_t>(pos) + 512 < cap) {
        if (glSum.ringCount > 0) {
            pos += snprintf(txt + pos, cap - pos,
                            "frame_ms avg=%.2f p95=%.2f min=%.2f max=%.2f n=%d\n",
                            glSum.avgMs, glSum.p95Ms, glSum.minMs, glSum.maxMs, glSum.ringCount);
        }
        if (glSum.glRenderer[0] || glSum.glVersion[0]) {
            pos += snprintf(txt + pos, cap - pos,
                            "gl_renderer=%s | gl_version=%s | hwnd_class=%s\n",
                            glSum.glRenderer, glSum.glVersion, glSum.hwndClass);
        }
        if (glSum.lastErr[0]) {
            pos += snprintf(txt + pos, cap - pos, "last_err=%s\n", glSum.lastErr);
        }
        if (glSum.contextList[0]) {
            snprintf(txt + pos, cap - pos, "contexts=%s\n", glSum.contextList);
        }
    }
}

void WriteFxDumpIfEnabled(const VisualConfig& cfg) {
    if (!cfg.fxdump) return;

    char txt[4096]{};
    BuildFxDumpText(cfg, txt, sizeof(txt));

    wchar_t finalPath[MAX_PATH]{};
    wchar_t tmpPath[MAX_PATH]{};
    ConfigStore::GetProgramDataFile(L"vx_fx.txt", finalPath, MAX_PATH);
    ConfigStore::GetProgramDataFile(L"vx_fx.tmp", tmpPath, MAX_PATH);

    HANDLE hf = CreateFileW(tmpPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(hf, txt, static_cast<DWORD>(std::strlen(txt)), &written, nullptr);
        CloseHandle(hf);
        MoveFileExW(tmpPath, finalPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    }
}

DWORD WINAPI WorkerProc(LPVOID) {
    PublishIpcInit();
    ConfigStore::Instance().ForceReloadNow();
    VisualConfig initCfg = ConfigStore::Instance().GetSnapshot(false);
    if (initCfg.unload == 0) {
        g_armed.store(true, std::memory_order_release);
        EnableTimerAndProcessBoost();
        LoadSiblingOptOnce();
        TryInstallPresentHooks();
        if (g_ipc) {
            InterlockedExchange(&g_ipc->armed, 1);
            InterlockedExchange(&g_ipc->hooksActive, (g_hookedGdi || g_hookedWgl || g_hookedEgl || g_hookedDxgi) ? 1 : 0);
        }
    } else {
        g_armed.store(false, std::memory_order_release);
        if (g_ipc) InterlockedExchange(&g_ipc->armed, 0);
    }

    ULONGLONG lastDumpMs = 0;
    bool selfUnload = false;
    while (!g_shuttingDown.load(std::memory_order_acquire)) {
        if (g_unhookRequested.exchange(false, std::memory_order_acq_rel)) {
            if (!g_pinnedInEmu) {
                selfUnload = true;
                break;
            }
            DisarmAllHooks();
        }

        if (g_rearmRequested.exchange(false, std::memory_order_acq_rel)) {
            ConfigStore::Instance().ForceReloadNow();
            g_armed.store(true, std::memory_order_release);
            EnableTimerAndProcessBoost();
            LoadSiblingOptOnce();
            TryInstallPresentHooks();
            if (g_ipc) {
                InterlockedExchange(&g_ipc->armed, 1);
                InterlockedExchange(&g_ipc->hooksActive, (g_hookedGdi || g_hookedWgl || g_hookedEgl || g_hookedDxgi) ? 1 : 0);
            }
        }

        VisualConfig cfg = ConfigStore::Instance().GetSnapshot(true);
        if (cfg.unload != 0) {
            if (!g_pinnedInEmu) {
                selfUnload = true;
                break;
            }
            if (g_armed.load(std::memory_order_acquire)) {
                DisarmAllHooks();
            }
        } else if (g_armed.load(std::memory_order_acquire)) {
            TryInstallPresentHooks();
            if (g_ipc) {
                InterlockedExchange(&g_ipc->hooksActive, (g_hookedGdi || g_hookedWgl || g_hookedEgl || g_hookedDxgi) ? 1 : 0);
            }
        }

        ULONGLONG now = GetTickCount64();
        if (g_armed.load(std::memory_order_acquire) && cfg.fxdump && (now - lastDumpMs >= 250)) {
            WriteFxDumpIfEnabled(cfg);
            lastDumpMs = now;
        }

        if (WaitForSingleObject(g_stopEvent, 150) == WAIT_OBJECT_0) {
            break;
        }
    }

    if (selfUnload && !g_preparedUnload.exchange(true, std::memory_order_acq_rel)) {
        g_shuttingDown.store(true, std::memory_order_release);
        DisarmAllHooks();
        CloseIpc();
        if (g_workerThread) {
            CloseHandle(g_workerThread);
            g_workerThread = nullptr;
        }
        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
        FreeLibraryAndExitThread(g_hSelf, 0);
    }
    return 0;
}

} // namespace

static bool IsVortexHookMessage(int code, LPARAM lParam, WPARAM& inOutWParam) {
    if (code < 0) return false;
    if (lParam == 0) return true; // Direct or CreateRemoteThread invocation
    if (code == HC_ACTION) {
        const auto* cwp = reinterpret_cast<const CWPSTRUCT*>(lParam);
        if (cwp->message == WM_NULL && cwp->lParam == vx_ipc::kHookMagicLParam) {
            inOutWParam = cwp->wParam;
            return true;
        }
    }
    return false;
}

extern "C" __declspec(dllexport) LRESULT CALLBACK VortexHook(int code, WPARAM wParam, LPARAM lParam) {
    WPARAM ignored = wParam;
    if (IsVortexHookMessage(code, lParam, ignored)) {
        g_unhookRequested.store(false, std::memory_order_release);
        g_rearmRequested.store(true, std::memory_order_release);
        g_armed.store(true, std::memory_order_release);
        if (g_ipc) InterlockedExchange(&g_ipc->armed, 1);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

extern "C" __declspec(dllexport) LRESULT CALLBACK VortexUnhook(int code, WPARAM wParam, LPARAM lParam) {
    WPARAM ignored = wParam;
    if (IsVortexHookMessage(code, lParam, ignored)) {
        g_rearmRequested.store(false, std::memory_order_release);
        g_armed.store(false, std::memory_order_release);
        g_unhookRequested.store(true, std::memory_order_release);
        if (g_ipc) InterlockedExchange(&g_ipc->armed, 0);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

extern "C" __declspec(dllexport) LRESULT CALLBACK VortexSetPriority(int code, WPARAM wParam, LPARAM lParam) {
    WPARAM effWParam = wParam;
    if (IsVortexHookMessage(code, lParam, effWParam)) {
        const bool above = (effWParam != 0);
        if (SetPriorityClass(GetCurrentProcess(), above ? ABOVE_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS)) {
            if (g_ipc) InterlockedExchange(&g_ipc->priorityAbove, above ? 1 : 0);
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

extern "C" __declspec(dllexport) void WINAPI VortexPrepareUnload() {
    if (g_preparedUnload.exchange(true, std::memory_order_acq_rel)) return;
    g_shuttingDown.store(true, std::memory_order_release);
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_workerThread) {
        WaitForSingleObject(g_workerThread, 1500);
        CloseHandle(g_workerThread);
        g_workerThread = nullptr;
    }
    if (g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
    DisarmAllHooks();
    CloseIpc();
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hSelf = hModule;
        DisableThreadLibraryCalls(hModule);
        if (vx_ipc::ShouldPinInHost()) {
            HMODULE pinned = nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                               reinterpret_cast<LPCWSTR>(hModule), &pinned);
            g_pinnedInEmu = true;
        }
        g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        g_workerThread = CreateThread(nullptr, 0, WorkerProc, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_shuttingDown.store(true, std::memory_order_release);
        if (g_stopEvent) SetEvent(g_stopEvent);
        if (!g_preparedUnload.load(std::memory_order_acquire)) {
            if (g_workerThread) {
                CloseHandle(g_workerThread);
                g_workerThread = nullptr;
            }
            if (g_stopEvent) {
                CloseHandle(g_stopEvent);
                g_stopEvent = nullptr;
            }
            if (!reserved) {
                GetHooks().RemoveAll(false);
                timeEndPeriod(1);
                SetThreadExecutionState(ES_CONTINUOUS);
            }
            CloseIpc();
        }
    }
    return TRUE;
}

extern "C" __declspec(dllexport) int WINAPI VortexGetDiagText(char* outBuf, int cap) {
    if (!outBuf || cap <= 0) return 0;
    VisualConfig cfg = ConfigStore::Instance().GetSnapshot(false);
    BuildFxDumpText(cfg, outBuf, static_cast<size_t>(cap));
    return static_cast<int>(std::strlen(outBuf));
}
