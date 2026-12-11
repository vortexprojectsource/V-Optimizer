#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
#include <cwchar>

namespace vx_ipc {

static constexpr DWORD kMagic = 0x56584950; // 'VXIP'
static constexpr DWORD kVersion = 1;
static constexpr LPARAM kHookMagicLParam = 0x56584354; // 'VXCT'

struct StatusBlock {
    DWORD magic;
    DWORD version;
    DWORD pid;
    volatile LONG armed;         // 1 = active, 0 = disarmed/unhooked
    volatile LONG hooksActive;   // 1 = hooks installed in target
    volatile LONG priorityAbove; // 1 = AboveNormal priority applied in-process
};

inline void MakeCoreMapName(DWORD pid, wchar_t* out, size_t cch) {
    _snwprintf_s(out, cch, _TRUNCATE, L"Local\\VxCoreStatus_%lu", static_cast<unsigned long>(pid));
}

inline void MakeSyncMapName(DWORD pid, wchar_t* out, size_t cch) {
    _snwprintf_s(out, cch, _TRUNCATE, L"Local\\VxSyncStatus_%lu", static_cast<unsigned long>(pid));
}

inline bool IsHostEmulatorExe() {
    wchar_t path[MAX_PATH] = { 0 };
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    const wchar_t* base = path;
    for (const wchar_t* p = path; *p; ++p) {
        if (*p == L'\\' || *p == L'/') base = p + 1;
    }
    return (_wcsicmp(base, L"HD-Player.exe") == 0);
}

inline bool ShouldPinInHost() {
    if (IsHostEmulatorExe()) return true;
    wchar_t buf[8] = { 0 };
    return GetEnvironmentVariableW(L"VORTEX_PIN_PAYLOAD", buf, 8) > 0 && buf[0] == L'1';
}

} // namespace vx_ipc
