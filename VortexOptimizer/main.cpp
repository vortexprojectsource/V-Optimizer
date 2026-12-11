#include <windows.h>
#include <shellscalingapi.h>
#include "AppWindow.h"
#include "AntiCrack.h"
#include "WebViewHost.h"

#pragma comment(lib, "Shcore.lib")

int WINAPI wWinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPWSTR lpCmdLine,
    _In_ int nCmdShow)
{
    AntiCrack::Initialize();

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) {
        return 1;
    }

    bool startHidden = false;
    bool isAutoStart = false;
    if (lpCmdLine) {
        if (wcsstr(lpCmdLine, L"--minimized") != nullptr ||
            wcsstr(lpCmdLine, L"-minimized") != nullptr ||
            wcsstr(lpCmdLine, L"/minimized") != nullptr ||
            wcsstr(lpCmdLine, L"--tray") != nullptr) {
            nCmdShow = SW_HIDE;
            startHidden = true;
            isAutoStart = true;
        }
        if (wcsstr(lpCmdLine, L"--autostart") != nullptr ||
            wcsstr(lpCmdLine, L"-autostart") != nullptr) {
            isAutoStart = true;
        }
    }

    HANDLE hInstanceMutex = CreateMutexW(nullptr, FALSE, L"Local\\VortexOptimizerPro_SingleInstance");
    if (hInstanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND hExisting = FindWindowW(L"VortexOptimizerWindowClass", nullptr);
        if (hExisting) {
            AllowSetForegroundWindow(ASFW_ANY);
            PostMessageW(hExisting, AppWindow::GetWakeupMessage(), startHidden ? 0 : 1, 0);
        }
        CloseHandle(hInstanceMutex);
        CoUninitialize();
        return 0;
    }

    AppWindow app;
    if (app.Create(hInstance, nCmdShow, startHidden, isAutoStart)) {
        AntiCrack::CorruptSectionHeadersInMemory();
        app.RunMessageLoop();
    }

    if (hInstanceMutex) CloseHandle(hInstanceMutex);

    CoUninitialize();
    return 0;
}
