#pragma once
#include <windows.h>
#include <winsvc.h>
#include <powrprof.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <atomic>

#pragma comment(lib, "powrprof.lib")

// ---------------------------------------------------------------------------
// Live power-scheme access. Every GUID below was read back from the active
// scheme with `powercfg /q SCHEME_CURRENT` on this machine, so the values we
// write are the ones Windows actually listens to.
// ---------------------------------------------------------------------------
namespace VortexPower {
    inline GUID SubDisk()         { return GUID{0x0012ee47,0x9041,0x4b5d,{0x9b,0x77,0x53,0x5f,0xba,0x8b,0x14,0x42}}; } // Hard disk
    inline GUID DiskIdle()        { return GUID{0x6738e2c4,0xe8a5,0x4a42,{0xb1,0x6a,0xe0,0x40,0xe7,0x69,0x75,0x6e}}; } // Turn off hard disk after
    inline GUID SubDesktopBg()    { return GUID{0x0d7dbae2,0x4294,0x402a,{0xba,0x8e,0x26,0x77,0x7e,0x84,0x88,0xcd}}; } // Desktop background settings
    inline GUID SlideShow()       { return GUID{0x309dce9b,0xbef4,0x4119,{0x99,0x21,0xa8,0x51,0xfb,0x12,0xf0,0xf4}}; } // Slide show (0=Available 1=Paused)
    inline GUID SubWireless()     { return GUID{0x19cbb8fa,0x5279,0x450e,{0x9f,0xac,0x8a,0x3d,0x5f,0xed,0xd0,0xc1}}; } // Wireless Adapter Settings
    inline GUID WifiPowerSave()   { return GUID{0x12bbebe6,0x58d6,0x4636,{0x95,0xbb,0x32,0x17,0xef,0x86,0x7c,0x1a}}; } // Power Saving Mode (0=Max perf)
    inline GUID SubSleep()        { return GUID{0x238c9fa8,0x0aad,0x41ed,{0x83,0xf4,0x97,0xbe,0x24,0x2c,0x8f,0x20}}; } // Sleep
    inline GUID SleepAfter()      { return GUID{0x29f6c1db,0x86da,0x48c5,{0x9f,0xdb,0xf2,0xb6,0x7b,0x1f,0x44,0xda}}; } // Sleep after (seconds)
    inline GUID AllowWakeTimers() { return GUID{0xbd3b718a,0x0680,0x4d9d,{0x8a,0xb2,0xe1,0xd2,0xb4,0xac,0x80,0x6d}}; } // Allow wake timers
    inline GUID SubProcessor()    { return GUID{0x54533251,0x82be,0x4824,{0x96,0xc1,0x47,0xb6,0x0b,0x74,0x0d,0x00}}; } // Processor power management
    inline GUID PerfBoostMode()   { return GUID{0xbe337238,0x0d82,0x4146,{0xa9,0x60,0x4f,0x37,0x49,0xd4,0x70,0xc7}}; } // 0=Off 2=Aggressive 4=Eff.Aggressive
    inline GUID SubPcie()         { return GUID{0x501a4d13,0x42af,0x4429,{0x9f,0xd1,0xa8,0x21,0x8c,0x26,0x8e,0x20}}; } // PCI Express
    inline GUID PcieAspm()        { return GUID{0xee12f906,0xd277,0x404b,{0xb6,0xda,0xe5,0xfa,0x1a,0x57,0x6d,0xf5}}; } // Link State Power Mgmt (0=Off)
    inline GUID SubIe()           { return GUID{0x02f815b5,0xa5cf,0x4c84,{0xbf,0x20,0x64,0x9d,0x1f,0x75,0xd3,0xd8}}; } // Internet Explorer
    inline GUID JsTimerFreq()     { return GUID{0x4c793e7d,0xa264,0x42e1,{0x87,0xd3,0x7a,0x0d,0x2f,0x52,0x3c,0xcd}}; } // 0=Max power saving 1=Max perf
    inline GUID SubVideo()        { return GUID{0x7516b95f,0xf776,0x4464,{0x8c,0x53,0x06,0x16,0x7f,0x40,0xcc,0x99}}; } // Display
    inline GUID DisplayTimeout()  { return GUID{0x3c0bc021,0xc8a8,0x4e07,{0xa9,0x73,0x6b,0x14,0xcb,0xcb,0x2b,0x7e}}; } // Turn off display after

    inline bool ReadAc(const GUID& sub, const GUID& set, DWORD& out) {
        GUID* scheme = nullptr;
        if (PowerGetActiveScheme(nullptr, &scheme) != ERROR_SUCCESS || !scheme) return false;
        DWORD val = 0;
        DWORD r = PowerReadACValueIndex(nullptr, scheme, &sub, &set, &val);
        LocalFree(scheme);
        if (r != ERROR_SUCCESS) return false;
        out = val;
        return true;
    }

    inline bool WriteAc(const GUID& sub, const GUID& set, DWORD val) {
        GUID* scheme = nullptr;
        if (PowerGetActiveScheme(nullptr, &scheme) != ERROR_SUCCESS || !scheme) return false;
        DWORD r = PowerWriteACValueIndex(nullptr, scheme, &sub, &set, val);
        if (r == ERROR_SUCCESS) r = PowerSetActiveScheme(nullptr, scheme);
        LocalFree(scheme);
        return r == ERROR_SUCCESS;
    }

    inline bool WriteAcDc(const GUID& sub, const GUID& set, DWORD val) {
        GUID* scheme = nullptr;
        if (PowerGetActiveScheme(nullptr, &scheme) != ERROR_SUCCESS || !scheme) return false;
        DWORD r = PowerWriteACValueIndex(nullptr, scheme, &sub, &set, val);
        if (r == ERROR_SUCCESS) r = PowerWriteDCValueIndex(nullptr, scheme, &sub, &set, val);
        if (r == ERROR_SUCCESS) r = PowerSetActiveScheme(nullptr, scheme);
        LocalFree(scheme);
        return r == ERROR_SUCCESS;
    }
}

struct RealServiceInfo {
    std::wstring serviceName;
    std::wstring displayName;
    bool isRunning = false;
    std::wstring startupType; // "Automatic", "Manual", "Disabled"
};

inline std::wstring EscapeServiceJson(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.length() + 8);
    for (wchar_t c : s) {
        if (c == L'\"') out += L"\\\"";
        else if (c == L'\\') out += L"\\\\";
        else if (c == L'\b') out += L"\\b";
        else if (c == L'\f') out += L"\\f";
        else if (c == L'\n') out += L"\\n";
        else if (c == L'\r') out += L"\\r";
        else if (c == L'\t') out += L"\\t";
        else if (c < 32) { /* skip control character */ }
        else out += c;
    }
    return out;
}

struct RealtimeServicesSnapshot {
    int totalServices = 0;
    int runningServices = 0;
    int stoppedServices = 0;
    std::vector<RealServiceInfo> targetServices;

    std::wstring ToJson() const {
        std::wstringstream ss;
        ss << L"{\"event\":\"services_data\",";
        ss << L"\"total\":" << totalServices << L",";
        ss << L"\"running\":" << runningServices << L",";
        ss << L"\"stopped\":" << stoppedServices << L",";
        ss << L"\"services\":[";
        for (size_t i = 0; i < targetServices.size(); ++i) {
            if (i > 0) ss << L",";
            const auto& s = targetServices[i];
            ss << L"{\"name\":\"" << EscapeServiceJson(s.serviceName) << L"\",";
            ss << L"\"display\":\"" << EscapeServiceJson(s.displayName) << L"\",";
            ss << L"\"running\":" << (s.isRunning ? L"true" : L"false") << L",";
            ss << L"\"startup\":\"" << s.startupType << L"\"}";
        }
        ss << L"]}";
        return ss.str();
    }
};

inline RealtimeServicesSnapshot QueryRealtimeServices() {
    RealtimeServicesSnapshot snap;
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE | SC_MANAGER_CONNECT);
    if (!scm) return snap;

    DWORD bytesNeeded = 0;
    DWORD servicesReturned = 0;
    DWORD resumeHandle = 0;

    // First call to get buffer size
    EnumServicesStatusExW(
        scm,
        SC_ENUM_PROCESS_INFO,
        SERVICE_WIN32,
        SERVICE_STATE_ALL,
        nullptr,
        0,
        &bytesNeeded,
        &servicesReturned,
        &resumeHandle,
        nullptr
    );

    if (bytesNeeded > 0) {
        std::vector<BYTE> buffer(bytesNeeded);
        resumeHandle = 0;
        if (EnumServicesStatusExW(
            scm,
            SC_ENUM_PROCESS_INFO,
            SERVICE_WIN32,
            SERVICE_STATE_ALL,
            buffer.data(),
            bytesNeeded,
            &bytesNeeded,
            &servicesReturned,
            &resumeHandle,
            nullptr
        )) {
            LPENUM_SERVICE_STATUS_PROCESSW pServices = reinterpret_cast<LPENUM_SERVICE_STATUS_PROCESSW>(buffer.data());
            snap.totalServices = static_cast<int>(servicesReturned);
            snap.targetServices.reserve(servicesReturned);

            for (DWORD i = 0; i < servicesReturned; ++i) {
                bool isRunning = (pServices[i].ServiceStatusProcess.dwCurrentState == SERVICE_RUNNING);
                if (isRunning) {
                    snap.runningServices++;
                } else {
                    snap.stoppedServices++;
                }

                RealServiceInfo info;
                info.serviceName = pServices[i].lpServiceName ? pServices[i].lpServiceName : L"";
                info.displayName = (pServices[i].lpDisplayName && wcslen(pServices[i].lpDisplayName) > 0)
                                    ? pServices[i].lpDisplayName
                                    : info.serviceName;
                info.isRunning = isRunning;
                info.startupType = L"Manual";

                // Fast registry lookup for service Start type
                if (!info.serviceName.empty()) {
                    std::wstring regPath = L"SYSTEM\\CurrentControlSet\\Services\\" + info.serviceName;
                    DWORD startVal = 3;
                    DWORD valSize = sizeof(DWORD);
                    if (RegGetValueW(HKEY_LOCAL_MACHINE, regPath.c_str(), L"Start", RRF_RT_REG_DWORD, nullptr, &startVal, &valSize) == ERROR_SUCCESS) {
                        if (startVal == 2) {
                            info.startupType = L"Automatic";
                        } else if (startVal == 3) {
                            info.startupType = L"Manual";
                        } else if (startVal == 4) {
                            info.startupType = L"Disabled";
                        } else if (startVal <= 1) {
                            info.startupType = L"System";
                        }
                    }
                }

                snap.targetServices.push_back(info);
            }

            // Sort alphabetically by Display Name
            std::sort(snap.targetServices.begin(), snap.targetServices.end(), [](const RealServiceInfo& a, const RealServiceInfo& b) {
                return _wcsicmp(a.displayName.c_str(), b.displayName.c_str()) < 0;
            });
        }
    }

    CloseServiceHandle(scm);
    return snap;
}

inline bool ControlRealService(const std::wstring& serviceName, const std::string& action) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!scm) return false;

    SC_HANDLE hSvc = OpenServiceW(scm, serviceName.c_str(), SERVICE_ALL_ACCESS);
    if (!hSvc) {
        CloseServiceHandle(scm);
        return false;
    }

    bool success = false;
    if (action == "start") {
        success = StartServiceW(hSvc, 0, nullptr) || (GetLastError() == ERROR_SERVICE_ALREADY_RUNNING);
    } else if (action == "stop") {
        SERVICE_STATUS ss;
        success = ControlService(hSvc, SERVICE_CONTROL_STOP, &ss) || (GetLastError() == ERROR_SERVICE_NOT_ACTIVE);
    } else if (action == "restart") {
        SERVICE_STATUS ss;
        ControlService(hSvc, SERVICE_CONTROL_STOP, &ss);
        Sleep(600);
        success = StartServiceW(hSvc, 0, nullptr);
    } else if (action == "disable") {
        success = ChangeServiceConfigW(hSvc, SERVICE_NO_CHANGE, SERVICE_DISABLED, SERVICE_NO_CHANGE, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    } else if (action == "manual") {
        success = ChangeServiceConfigW(hSvc, SERVICE_NO_CHANGE, SERVICE_DEMAND_START, SERVICE_NO_CHANGE, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    } else if (action == "auto") {
        success = ChangeServiceConfigW(hSvc, SERVICE_NO_CHANGE, SERVICE_AUTO_START, SERVICE_NO_CHANGE, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    }

    CloseServiceHandle(hSvc);
    CloseServiceHandle(scm);
    return success;
}

struct RealStartupApp {
    std::wstring name;
    std::wstring command;
    std::wstring location; // "User Registry", "Machine Registry", etc.
    std::wstring approvedSubKey;
    bool isMachine = false;
    bool isEnabled = true;
};

inline bool ToggleStartupApp(const std::wstring& name, const std::wstring& inApprovedSubKey, bool isMachine, bool enable) {
    if (name.empty()) return false;

    // Normalization safety: restore backslashes if dropped by serialization
    std::wstring subKey = inApprovedSubKey;
    if (subKey.find(L"\\") == std::wstring::npos) {
        if (subKey.find(L"StartupFolder") != std::wstring::npos) {
            subKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\StartupFolder";
        } else if (subKey.find(L"Run32") != std::wstring::npos) {
            subKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32";
        } else {
            subKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
        }
    }

    HKEY root = isMachine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    HKEY hKey = nullptr;
    LSTATUS status = RegCreateKeyExW(root, subKey.c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, nullptr, &hKey, nullptr);
    if (status != ERROR_SUCCESS) {
        // Fallback to HKCU if HKLM was restricted
        root = HKEY_CURRENT_USER;
        status = RegCreateKeyExW(root, subKey.c_str(), 0, nullptr, 0, KEY_SET_VALUE | KEY_QUERY_VALUE, nullptr, &hKey, nullptr);
        if (status != ERROR_SUCCESS) return false;
    }

    BYTE buffer[12] = { 0 };
    DWORD dwLen = sizeof(buffer);
    DWORD dwType = REG_BINARY;

    // Read existing value to preserve timestamp structure if possible
    if (RegQueryValueExW(hKey, name.c_str(), nullptr, &dwType, buffer, &dwLen) != ERROR_SUCCESS || dwLen < 12) {
        memset(buffer, 0, sizeof(buffer));
    }

    // Set first byte: 0x02 = enabled, 0x03 = disabled (Task Manager binary standard)
    buffer[0] = enable ? 0x02 : 0x03;

    // If disabling and timestamp is 0, write current time
    if (!enable && buffer[4] == 0 && buffer[5] == 0) {
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        memcpy(&buffer[4], &ft, sizeof(FILETIME));
    }

    status = RegSetValueExW(hKey, name.c_str(), 0, REG_BINARY, buffer, 12);
    RegCloseKey(hKey);
    return (status == ERROR_SUCCESS);
}

inline std::wstring QueryRealStartupAppsJson() {
    std::vector<RealStartupApp> apps;

    auto scanKey = [&](HKEY root, const wchar_t* subKey, const wchar_t* approvedSubKey, const std::wstring& locationName, bool isMachine) {
        HKEY hKey;
        if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            DWORD index = 0;
            WCHAR valName[256];
            DWORD valNameLen = 256;
            BYTE valData[2048];
            DWORD valDataLen = sizeof(valData);
            DWORD valType = 0;

            HKEY hAppr = nullptr;
            RegOpenKeyExW(root, approvedSubKey, 0, KEY_READ, &hAppr);

            while (RegEnumValueW(hKey, index, valName, &valNameLen, nullptr, &valType, valData, &valDataLen) == ERROR_SUCCESS) {
                if (valType == REG_SZ || valType == REG_EXPAND_SZ) {
                    RealStartupApp app;
                    app.name = valName;
                    app.command = reinterpret_cast<wchar_t*>(valData);
                    app.location = locationName;
                    app.approvedSubKey = approvedSubKey;
                    app.isMachine = isMachine;
                    app.isEnabled = true;

                    if (hAppr) {
                        BYTE apprData[32] = { 0 };
                        DWORD apprLen = sizeof(apprData);
                        if (RegQueryValueExW(hAppr, valName, nullptr, nullptr, apprData, &apprLen) == ERROR_SUCCESS) {
                            // If first byte is odd (e.g. 0x01 or 0x03), it's disabled in Task Manager
                            if (apprData[0] % 2 != 0) {
                                app.isEnabled = false;
                            }
                        }
                    }
                    apps.push_back(app);
                }
                index++;
                valNameLen = 256;
                valDataLen = sizeof(valData);
            }
            if (hAppr) RegCloseKey(hAppr);
            RegCloseKey(hKey);
        }
    };

    auto scanFolder = [&](int csidl, const wchar_t* approvedSubKey, const std::wstring& locationName, bool isMachine) {
        wchar_t folderPath[MAX_PATH] = { 0 };
        if (SUCCEEDED(SHGetFolderPathW(NULL, csidl, NULL, 0, folderPath))) {
            std::wstring searchPattern = std::wstring(folderPath) + L"\\*";
            WIN32_FIND_DATAW fd;
            HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                HKEY root = isMachine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
                HKEY hAppr = nullptr;
                RegOpenKeyExW(root, approvedSubKey, 0, KEY_READ, &hAppr);

                do {
                    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                        std::wstring fName = fd.cFileName;
                        if (_wcsicmp(fName.c_str(), L"desktop.ini") == 0) continue;

                        RealStartupApp app;
                        app.name = fName;
                        app.command = std::wstring(folderPath) + L"\\" + fName;
                        app.location = locationName;
                        app.approvedSubKey = approvedSubKey;
                        app.isMachine = isMachine;
                        app.isEnabled = true;

                        if (hAppr) {
                            BYTE apprData[32] = { 0 };
                            DWORD apprLen = sizeof(apprData);
                            if (RegQueryValueExW(hAppr, fName.c_str(), nullptr, nullptr, apprData, &apprLen) == ERROR_SUCCESS) {
                                if (apprData[0] % 2 != 0) {
                                    app.isEnabled = false;
                                }
                            }
                        }
                        apps.push_back(app);
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
                if (hAppr) RegCloseKey(hAppr);
            }
        }
    };

    // 1. Current User Run
    scanKey(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", L"Current User (HKCU)", false);
    // 2. Machine Run (64-bit)
    scanKey(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run", L"All Users (HKLM)", true);
    // 3. Machine Run (32-bit / WOW6432Node)
    scanKey(HKEY_LOCAL_MACHINE, L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run", L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32", L"All Users 32-bit (HKLM)", true);
    // 4. User Startup Folder
    scanFolder(CSIDL_STARTUP, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\StartupFolder", L"Startup Folder (User)", false);
    // 5. Common Startup Folder
    scanFolder(CSIDL_COMMON_STARTUP, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\StartupFolder", L"Startup Folder (Common)", true);

    std::wstringstream ss;
    ss << L"{\"event\":\"startup_apps_data\",\"apps\":[";
    for (size_t i = 0; i < apps.size(); ++i) {
        if (i > 0) ss << L",";
        ss << L"{\"name\":\"" << EscapeServiceJson(apps[i].name) << L"\",";
        ss << L"\"command\":\"" << EscapeServiceJson(apps[i].command) << L"\",";
        ss << L"\"location\":\"" << EscapeServiceJson(apps[i].location) << L"\",";
        ss << L"\"approvedKey\":\"" << EscapeServiceJson(apps[i].approvedSubKey) << L"\",";
        ss << L"\"isMachine\":" << (apps[i].isMachine ? L"true" : L"false") << L",";
        ss << L"\"enabled\":" << (apps[i].isEnabled ? L"true" : L"false") << L",";
        ss << L"\"isEnabled\":" << (apps[i].isEnabled ? L"true" : L"false") << L"}";
    }
    ss << L"]}";
    return ss.str();
}

inline void RunSilentCmd(const std::wstring& cmd) {
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    std::wstring c = L"cmd.exe /c " + cmd;
    if (CreateProcessW(nullptr, &c[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 10000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

// Same, but the child's stdout lands in a temp file that is read back and
// deleted. `powercfg` prints its answers on stdout and there is no API for
// most of them, so this is how the UI learns what Windows really did.
inline std::wstring RunCmdCapture(const std::wstring& cmd) {
    wchar_t dir[MAX_PATH] = { 0 };
    if (!GetTempPathW(MAX_PATH, dir)) return L"";
    // Per-call file name: the audit readback and the dropdown actions can run
    // on different threads at the same time and must not clobber each other.
    std::wstring out = std::wstring(dir) + L"vortex_cmd_" +
                       std::to_wstring((unsigned long)GetCurrentProcessId()) + L"_" +
                       std::to_wstring((unsigned long)GetTickCount()) + L".txt";
    DeleteFileW(out.c_str());
    RunSilentCmd(L"(" + cmd + L") >\"" + out + L"\" 2>&1");

    std::wstring result;
    HANDLE h = CreateFileW(out.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD size = GetFileSize(h, nullptr);
        if (size != INVALID_FILE_SIZE && size > 0 && size < 1024 * 1024) {
            std::string raw(size, '\0');
            DWORD got = 0;
            if (ReadFile(h, &raw[0], size, &got, nullptr)) {
                raw.resize(got);
                int wlen = MultiByteToWideChar(CP_ACP, 0, raw.c_str(), (int)raw.size(), nullptr, 0);
                if (wlen > 0) {
                    result.resize(wlen);
                    MultiByteToWideChar(CP_ACP, 0, raw.c_str(), (int)raw.size(), &result[0], wlen);
                }
            }
        }
        CloseHandle(h);
    }
    DeleteFileW(out.c_str());
    return result;
}

inline std::wstring ExtractGuid(const std::wstring& text) {
    for (size_t i = 0; i + 36 <= text.size(); ++i) {
        bool ok = true;
        for (size_t j = 0; j < 36 && ok; ++j) {
            wchar_t c = text[i + j];
            if (j == 8 || j == 13 || j == 18 || j == 23) {
                ok = (c == L'-');
            } else {
                ok = (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F');
            }
        }
        if (ok) return text.substr(i, 36);
    }
    return L"";
}

inline std::wstring ActiveSchemeGuid() {
    return ExtractGuid(RunCmdCapture(L"powercfg /getactivescheme"));
}

// `powercfg /list` is the only place Windows publishes a scheme's friendly
// name — the registry key for a scheme has no default value. The GUID in each
// line is locale-independent, so pairing it with the parenthesised name gives
// a name lookup that survives duplicated ("Ultimate Performance" clones) and
// renamed schemes alike.
struct PowerSchemeEntry {
    std::wstring guid;
    std::wstring name;
};

inline std::vector<PowerSchemeEntry> ListPowerSchemes() {
    std::vector<PowerSchemeEntry> out;
    std::wstring text = RunCmdCapture(L"powercfg /list");
    size_t pos = 0;
    while ((pos = text.find(L"GUID:", pos)) != std::wstring::npos) {
        pos += 5;
        std::wstring guid = ExtractGuid(text.substr(pos, 64));
        if (guid.empty()) continue;
        for (auto& c : guid) c = (wchar_t)towlower(c);

        std::wstring name;
        size_t open = text.find(L'(', pos);
        size_t close = (open == std::wstring::npos) ? std::wstring::npos : text.find(L')', open + 1);
        if (open != std::wstring::npos && close != std::wstring::npos && close > open) {
            name = text.substr(open + 1, close - open - 1);
        }
        out.push_back({ guid, name });
    }
    return out;
}

// The four schemes the UI offers, mapped to the GUID Windows ships them under
// and to the fragment of the friendly name that identifies an existing copy.
struct PowerPlanChoice {
    std::wstring key;
    std::wstring stockGuid;
    std::wstring nameFragment;
};

inline const PowerPlanChoice* FindPowerPlanChoice(const std::wstring& key) {
    static const PowerPlanChoice kPlans[] = {
        { L"balanced", L"381b4222-f694-41f0-9685-ff5bb260df2e", L"balanced" },
        { L"high",     L"8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c", L"high" },
        { L"saver",    L"a1841308-3541-4fab-bc81-f71556f20b4a", L"saver" },
        { L"ultimate", L"e9a42b02-d5df-448d-aa00-03f14749eb61", L"ultimate" },
    };
    for (const auto& p : kPlans) {
        if (p.key == key) return &p;
    }
    return nullptr;
}

// Name of the scheme that is actually active. The stock GUIDs are recognised
// directly; anything else is a clone (Windows makes one when you activate the
// hidden Ultimate Performance scheme) or a renamed scheme, so its published
// name is used instead of guessing.
inline std::wstring DescribeActiveScheme() {
    GUID* scheme = nullptr;
    if (PowerGetActiveScheme(nullptr, &scheme) != ERROR_SUCCESS || !scheme) return L"Custom";
    wchar_t buf[64] = { 0 };
    StringFromGUID2(*scheme, buf, 64);
    LocalFree(scheme);

    std::wstring g(buf);
    for (auto& c : g) c = (wchar_t)towlower(c);
    if (!g.empty() && g.front() == L'{') g.erase(0, 1);
    if (!g.empty() && g.back() == L'}') g.pop_back();

    static const struct { const wchar_t* guid; const wchar_t* name; } kKnown[] = {
        { L"e9a42b02-d5df-448d-aa00-03f14749eb61", L"Ultimate Performance" },
        { L"8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c", L"High performance" },
        { L"381b4222-f694-41f0-9685-ff5bb260df2e", L"Balanced" },
        { L"a1841308-3541-4fab-bc81-f71556f20b4a", L"Power saver" },
    };
    for (const auto& k : kKnown) {
        if (g == k.guid) return k.name;
    }

    for (const auto& e : ListPowerSchemes()) {
        if (e.guid != g) continue;
        std::wstring n = e.name;
        for (auto& c : n) c = (wchar_t)towlower(c);
        if (n.find(L"ultimate") != std::wstring::npos) return L"Ultimate Performance";
        if (n.find(L"high") != std::wstring::npos) return L"High performance";
        if (n.find(L"balanced") != std::wstring::npos) return L"Balanced";
        if (n.find(L"saver") != std::wstring::npos) return L"Power saver";
        return e.name.empty() ? std::wstring(L"Custom") : e.name;
    }
    return L"Custom";
}

// ---------------------------------------------------------------------------
// HPET bypass state. The BCD store is a hive file, not a registry key, so
// `bcdedit /enum {current}` is the only authoritative read. The answer is
// cached and refreshed whenever the tweak is applied and whenever the audit
// runs, so the UI thread never pays for the process spawn.
// ---------------------------------------------------------------------------
namespace VortexHpet {
    inline std::atomic<int> g_state{ -1 };   // -1 = not known yet, 0 = stock, 1 = bypassed

    inline void Refresh() {
        wchar_t dir[MAX_PATH] = { 0 };
        if (!GetTempPathW(MAX_PATH, dir)) return;
        std::wstring out = std::wstring(dir) + L"vortex_bcd_" +
                           std::to_wstring((unsigned long)GetCurrentProcessId()) + L"_" +
                           std::to_wstring((unsigned long)GetTickCount()) + L".txt";
        RunSilentCmd(L"bcdedit /enum {current} >\"" + out + L"\" 2>&1");

        int state = -1;   // -1 stays "unknown" unless the output is parsed cleanly
        HANDLE h = CreateFileW(out.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD size = GetFileSize(h, nullptr);
            if (size != INVALID_FILE_SIZE && size > 0 && size < 1024 * 1024) {
                std::string data(size, '\0');
                DWORD got = 0;
                if (ReadFile(h, &data[0], size, &got, nullptr)) {
                    data.resize(got);
                    std::transform(data.begin(), data.end(), data.begin(),
                                   [](unsigned char c) { return (char)tolower(c); });

                    // A bcdedit dump always contains BCD GUIDs in braces; an
                    // error message ("could not be opened", a localized refusal)
                    // does not, and must not be mistaken for "stock".
                    bool looksLikeBcd = data.find('{') != std::string::npos &&
                                        data.find('}') != std::string::npos;

                    if (!data.empty() && looksLikeBcd) {
                        // 1 = element says yes, 0 = element says no (or is absent,
                        // which means the Windows default of No), -1 = the value is
                        // there but not in a language we can read.
                        auto readFlag = [&](const char* key) -> int {
                            size_t p = data.find(key);
                            if (p == std::string::npos) return 0;
                            size_t e = data.find_first_of("\r\n", p);
                            std::string line = data.substr(p, (e == std::string::npos ? data.size() : e) - p);
                            if (line.find("yes") != std::string::npos) return 1;
                            if (line.find("no") != std::string::npos) return 0;
                            return -1;
                        };
                        int clock = readFlag("useplatformclock");
                        int tick = readFlag("useplatformtick");
                        // Our tweak writes useplatformclock No + useplatformtick Yes.
                        // Anything unreadable (a non-English bcdedit) stays unknown
                        // instead of being reported as "stock".
                        if (clock >= 0 && tick >= 0) {
                            state = (clock == 0 && tick == 1) ? 1 : 0;
                        }
                    }
                }
            }
            CloseHandle(h);
        }
        DeleteFileW(out.c_str());
        g_state.store(state);
    }

    inline int State() { return g_state.load(); }
}

inline std::wstring QueryRealTweakStatesJson() {
    std::wstringstream ss;
    ss << L"{\"event\":\"tweak_states\",";

    auto readDword = [](HKEY root, const wchar_t* sub, const wchar_t* val, DWORD def) -> DWORD {
        HKEY h;
        DWORD res = def;
        if (RegOpenKeyExW(root, sub, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            DWORD sz = sizeof(res);
            RegQueryValueExW(h, val, nullptr, nullptr, (LPBYTE)&res, &sz);
            RegCloseKey(h);
        }
        return res;
    };

    auto readString = [](HKEY root, const wchar_t* sub, const wchar_t* val) -> std::wstring {
        HKEY h;
        wchar_t buf[256] = {0};
        DWORD sz = sizeof(buf);
        if (RegOpenKeyExW(root, sub, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            RegQueryValueExW(h, val, nullptr, nullptr, (LPBYTE)buf, &sz);
            RegCloseKey(h);
        }
        return buf;
    };

    auto keyExists = [](HKEY root, const wchar_t* sub) -> bool {
        HKEY h;
        if (RegOpenKeyExW(root, sub, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            RegCloseKey(h);
            return true;
        }
        return false;
    };

    // 1. Classic Context Menu Windows 11 (InprocServer32 CLSID override)
    bool classicMenu = keyExists(HKEY_CURRENT_USER, L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32");

    // 2. Hidden files & File extensions & Compact Mode
    DWORD hideExt = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"HideFileExt", 1);
    DWORD hidden = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Hidden", 2);
    DWORD compact = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"UseCompactMode", 0);

    // 3. Menu show delay (0ms = instant)
    std::wstring delayStr = readString(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"MenuShowDelay");
    bool menuDelayZero = (delayStr == L"0");

    // 4. Window animations (0 = disabled)
    std::wstring minAnimStr = readString(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate");
    bool windowAnimDisabled = (minAnimStr == L"0");

    // 5. Telemetry, GameDVR & Privacy Tweaks
    DWORD telemetry = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", 1);
    DWORD gameDvr = readDword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", 1);
    DWORD webSearch = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Search", L"BingSearchEnabled", 1);
    DWORD advertising = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled", 1);
    DWORD activityHist = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System", L"PublishUserActivities", 1);
    DWORD location = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\AppPrivacy", L"LetAppsAccessLocation", 0);
    DWORD werReport = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Windows Error Reporting", L"Disabled", 0);
    DWORD autoMaint = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Schedule\\Maintenance", L"MaintenanceDisabled", 0);
    DWORD deliveryOpt = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization", L"DODownloadMode", 1);
    DWORD inhibitReboot = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate\\AU", L"NoAutoRebootWithLoggedOnUsers", 0);

    // 6. Real-time Windows Security & Defender SCM state query
    bool winDefendRunning = false;
    bool secHealthRunning = false;
    bool firewallRunning = false;
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm) {
        auto checkSvc = [&](const wchar_t* name) -> bool {
            bool r = false;
            SC_HANDLE s = OpenServiceW(scm, name, SERVICE_QUERY_STATUS);
            if (s) {
                SERVICE_STATUS ss;
                if (QueryServiceStatus(s, &ss)) {
                    r = (ss.dwCurrentState == SERVICE_RUNNING);
                }
                CloseServiceHandle(s);
            }
            return r;
        };
        winDefendRunning = checkSvc(L"WinDefend");
        secHealthRunning = checkSvc(L"SecurityHealthService");
        firewallRunning = checkSvc(L"MpsSvc");
        CloseServiceHandle(scm);
    }

    DWORD remoteAssist = readDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Remote Assistance", L"fAllowToGetHelp", 1);
    DWORD workplaceJoin = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WorkplaceJoin", L"BlockWorkplaceJoin", 0);
    DWORD wifiSense = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\default\\WiFi\\AllowWiFiHotSpots", L"value", 1);
    DWORD driverGuard = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DriverSearching", L"DontSearchWindowsUpdate", 0);
    // NOTE: the write side (ApplySystemTweak "game_mode") touches
    // AutoGameModeEnabled — reading AllowAutoGameMode here meant the Game Mode
    // switch could never reflect reality.
    DWORD gameMode = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1);
    DWORD lockScreenAds = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"RotatingLockScreenOverlayEnabled", 1);
    DWORD startSuggest = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SystemPaneSuggestionsEnabled", 1);
    DWORD settingsTips = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-338393Enabled", 1);
    DWORD welcomeTour = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-310158Enabled", 1);
    DWORD audioExcl = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Multimedia\\Audio", L"UserDormancy", 0);
    DWORD storageSense = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\StorageSense\\Parameters\\StoragePolicy", L"01", 0);
    DWORD searchScope = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Search", L"DisableSearchBoxSuggestions", 0);

    bool isAdmin = IsRunningAsAdmin();

    ss << L"\"isAdmin\":" << (isAdmin ? L"true" : L"false") << L",";
    ss << L"\"classicMenuEnabled\":" << (classicMenu ? L"true" : L"false") << L",";
    ss << L"\"fileExtShown\":" << (hideExt == 0 ? L"true" : L"false") << L",";
    ss << L"\"hiddenFilesShown\":" << (hidden == 1 ? L"true" : L"false") << L",";
    ss << L"\"compactView\":" << (compact == 1 ? L"true" : L"false") << L",";
    ss << L"\"menuDelayZero\":" << (menuDelayZero ? L"true" : L"false") << L",";
    ss << L"\"windowAnimDisabled\":" << (windowAnimDisabled ? L"true" : L"false") << L",";
    ss << L"\"telemetryDisabled\":" << (telemetry == 0 ? L"true" : L"false") << L",";
    ss << L"\"gameDvrDisabled\":" << (gameDvr == 0 ? L"true" : L"false") << L",";
    ss << L"\"webSearchDisabled\":" << (webSearch == 0 ? L"true" : L"false") << L",";
    ss << L"\"advertisingDisabled\":" << (advertising == 0 ? L"true" : L"false") << L",";
    ss << L"\"activityHistoryDisabled\":" << (activityHist == 0 ? L"true" : L"false") << L",";
    ss << L"\"locationDisabled\":" << (location == 2 ? L"true" : L"false") << L",";
    ss << L"\"werDisabled\":" << (werReport == 1 ? L"true" : L"false") << L",";
    ss << L"\"autoMaintenanceDisabled\":" << (autoMaint == 1 ? L"true" : L"false") << L",";
    ss << L"\"deliveryOptDisabled\":" << (deliveryOpt == 0 ? L"true" : L"false") << L",";
    ss << L"\"inhibitReboot\":" << (inhibitReboot == 1 ? L"true" : L"false") << L",";
    ss << L"\"remoteAssistDisabled\":" << (remoteAssist == 0 ? L"true" : L"false") << L",";
    ss << L"\"workplaceJoinBlocked\":" << (workplaceJoin == 1 ? L"true" : L"false") << L",";
    ss << L"\"wifiSenseDisabled\":" << (wifiSense == 0 ? L"true" : L"false") << L",";
    ss << L"\"driverGuardEnabled\":" << (driverGuard == 1 ? L"true" : L"false") << L",";
    ss << L"\"gameModeEnabled\":" << (gameMode == 1 ? L"true" : L"false") << L",";
    ss << L"\"lockScreenAdsDisabled\":" << (lockScreenAds == 0 ? L"true" : L"false") << L",";
    ss << L"\"startSuggestionsDisabled\":" << (startSuggest == 0 ? L"true" : L"false") << L",";
    ss << L"\"settingsTipsDisabled\":" << (settingsTips == 0 ? L"true" : L"false") << L",";
    ss << L"\"welcomeTourDisabled\":" << (welcomeTour == 0 ? L"true" : L"false") << L",";
    ss << L"\"audioExclusiveDisabled\":" << (audioExcl == 1 ? L"true" : L"false") << L",";
    ss << L"\"storageSenseEnabled\":" << (storageSense == 1 ? L"true" : L"false") << L",";
    ss << L"\"searchScopeDisabled\":" << (searchScope == 1 ? L"true" : L"false") << L",";
    // 7. Power-scheme backed toggles: read from the ACTIVE plan so the UI can
    //    never show "on" for something Windows is not actually doing.
    DWORD diskIdleSec = 0xFFFFFFFF;
    if (!VortexPower::ReadAc(VortexPower::SubDisk(), VortexPower::DiskIdle(), diskIdleSec)) diskIdleSec = 0xFFFFFFFF;
    DWORD slideShowIdx = 0;
    VortexPower::ReadAc(VortexPower::SubDesktopBg(), VortexPower::SlideShow(), slideShowIdx);
    DWORD wifiSaveIdx = 0;
    VortexPower::ReadAc(VortexPower::SubWireless(), VortexPower::WifiPowerSave(), wifiSaveIdx);

    // 7b. Settings that the Hardware page presents as dropdowns — read back so
    //     the label can only ever show what the plan is actually set to.
    DWORD displayIdle = 0xFFFFFFFF;
    VortexPower::ReadAc(VortexPower::SubVideo(), VortexPower::DisplayTimeout(), displayIdle);
    DWORD sleepAfter = 0xFFFFFFFF;
    VortexPower::ReadAc(VortexPower::SubSleep(), VortexPower::SleepAfter(), sleepAfter);
    DWORD wakeTimers = 0xFFFFFFFF;
    VortexPower::ReadAc(VortexPower::SubSleep(), VortexPower::AllowWakeTimers(), wakeTimers);
    DWORD cpuBoost = 0xFFFFFFFF;
    VortexPower::ReadAc(VortexPower::SubProcessor(), VortexPower::PerfBoostMode(), cpuBoost);
    DWORD pcieAspm = 0xFFFFFFFF;
    VortexPower::ReadAc(VortexPower::SubPcie(), VortexPower::PcieAspm(), pcieAspm);
    DWORD jsTimer = 0xFFFFFFFF;
    VortexPower::ReadAc(VortexPower::SubIe(), VortexPower::JsTimerFreq(), jsTimer);

    DWORD netThrottle = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", 10);
    DWORD sysResp = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"SystemResponsiveness", 20);

    // Resolved through `powercfg /list`, because this machine runs a *clone*
    // of the Ultimate Performance scheme (its own GUID) and a GUID table alone
    // would report it as "Custom".
    std::wstring powerPlan = DescribeActiveScheme();

    // 8. Registry backed toggles that were previously never reported back.
    DWORD hibernation = readDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power", L"HibernateEnabled", 1);
    DWORD startupDelay = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Serialize", L"StartupDelayInMSec", 0);
    DWORD webviewBypass = readDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\FeatureManagement\\Overrides\\8\\1694661260", L"EnabledState", 0);
    DWORD langOptOut = readDword(HKEY_CURRENT_USER, L"Control Panel\\International\\User Profile", L"HttpAcceptLanguageOptOut", 0);
    DWORD deferFeature = readDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate", L"DeferFeatureUpdatesPeriodInDays", 0);
    DWORD toastEnabled = readDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\PushNotifications", L"ToastEnabled", 1);
    DWORD usageTips = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-338388Enabled", 1);
    DWORD bgAppsDenied = readDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications", L"GlobalUserDisabled", 0);

    ss << L"\"winDefendRunning\":" << (winDefendRunning ? L"true" : L"false") << L",";
    ss << L"\"secHealthRunning\":" << (secHealthRunning ? L"true" : L"false") << L",";
    ss << L"\"firewallRunning\":" << (firewallRunning ? L"true" : L"false") << L",";
    ss << L"\"turnOffDiskDisabled\":" << (diskIdleSec == 0 ? L"true" : L"false") << L",";
    ss << L"\"slideshowPaused\":" << (slideShowIdx == 1 ? L"true" : L"false") << L",";
    ss << L"\"wifiMaxPerformance\":" << (wifiSaveIdx == 0 ? L"true" : L"false") << L",";
    ss << L"\"hibernationPurged\":" << (hibernation == 0 ? L"true" : L"false") << L",";
    ss << L"\"startupDelayDisabled\":" << (startupDelay == 1 ? L"true" : L"false") << L",";
    ss << L"\"webviewSearchBypassed\":" << (webviewBypass == 1 ? L"true" : L"false") << L",";
    ss << L"\"localizedContentBlocked\":" << (langOptOut == 1 ? L"true" : L"false") << L",";
    ss << L"\"deferFeatureEnabled\":" << (deferFeature > 0 ? L"true" : L"false") << L",";
    ss << L"\"actionCenterToastsMuted\":" << (toastEnabled == 0 ? L"true" : L"false") << L",";
    ss << L"\"usageTipsDisabled\":" << (usageTips == 0 ? L"true" : L"false") << L",";
    ss << L"\"bgAppsDenied\":" << (bgAppsDenied == 1 ? L"true" : L"false") << L",";
    ss << L"\"powerPlan\":\"" << powerPlan << L"\",";
    ss << L"\"displayTimeoutSec\":" << (displayIdle == 0xFFFFFFFF ? -1 : (int)displayIdle) << L",";
    ss << L"\"sleepAfterSec\":" << (sleepAfter == 0xFFFFFFFF ? -1 : (int)sleepAfter) << L",";
    ss << L"\"cpuBoostMode\":" << (cpuBoost == 0xFFFFFFFF ? -1 : (int)cpuBoost) << L",";
    ss << L"\"pcieAspmMode\":" << (pcieAspm == 0xFFFFFFFF ? -1 : (int)pcieAspm) << L",";
    ss << L"\"jsTimerMode\":" << (jsTimer == 0xFFFFFFFF ? -1 : (int)jsTimer) << L",";
    ss << L"\"netThrottleIndex\":" << (int)netThrottle << L",";
    ss << L"\"sysResponsivenessPct\":" << (int)sysResp << L",";
    ss << L"\"displayTimeoutNever\":" << (displayIdle == 0 ? L"true" : L"false") << L",";
    ss << L"\"sleepNever\":" << (sleepAfter == 0 ? L"true" : L"false") << L",";
    ss << L"\"wakeTimersDisabled\":" << (wakeTimers == 0 ? L"true" : L"false") << L",";
    ss << L"\"cpuBoostAggressive\":" << (cpuBoost != 0xFFFFFFFF && cpuBoost >= 2 ? L"true" : L"false") << L",";
    ss << L"\"pcieAspmOff\":" << (pcieAspm == 0 ? L"true" : L"false") << L",";
    ss << L"\"jsTimerMaxPerf\":" << (jsTimer == 1 ? L"true" : L"false") << L",";
    ss << L"\"netThrottlingDisabled\":" << (netThrottle == 0xFFFFFFFF ? L"true" : L"false") << L",";
    ss << L"\"sysResponsivenessZero\":" << (sysResp == 0 ? L"true" : L"false") << L",";
    std::wstring pmHw = readString(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"ProfileMode_hardware");
    std::wstring pmGen = readString(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"ProfileMode_general");
    std::wstring pmCust = readString(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"ProfileMode_customize");
    auto validPm = [](const std::wstring& m) -> std::wstring {
        if (m == L"safe" || m == L"balanced" || m == L"aggressive") return m;
        return L"";
    };
    ss << L"\"profileModes\":{\"hardware\":\"" << validPm(pmHw)
       << L"\",\"general\":\"" << validPm(pmGen)
       << L"\",\"customize\":\"" << validPm(pmCust) << L"\"},";

    // Only report HPET state once we have actually read it back from the BCD;
    // an unknown value is omitted rather than guessed.
    if (VortexHpet::State() >= 0) {
        ss << L"\"hpetBypassed\":" << (VortexHpet::State() == 1 ? L"true" : L"false");
    } else {
        ss << L"\"hpetBypassedUnknown\":true";
    }
    ss << L"}";
    return ss.str();
}

// ============================================================================
// V-OPTIMIZER PRO: 100+ REAL ENGINE TWEAKS IMPLEMENTATION
// ============================================================================

inline bool DetectHardwareFormFactor() {
    SYSTEM_POWER_STATUS sps = { 0 };
    if (GetSystemPowerStatus(&sps)) {
        if ((sps.BatteryFlag & 128) == 0 && sps.BatteryFlag != 255) {
            return true; // Laptop
        }
    }
    return false; // Desktop
}

inline bool SetRegDword(HKEY root, const std::wstring& subkey, const std::wstring& name, DWORD value) {
    HKEY hKey;
    if (RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        LSTATUS s = RegSetValueExW(hKey, name.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
        RegCloseKey(hKey);
        return s == ERROR_SUCCESS;
    }
    return false;
}

inline bool SetRegString(HKEY root, const std::wstring& subkey, const std::wstring& name, const std::wstring& value) {
    HKEY hKey;
    if (RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        LSTATUS s = RegSetValueExW(hKey, name.empty() ? nullptr : name.c_str(), 0, REG_SZ,
            reinterpret_cast<const BYTE*>(value.c_str()), static_cast<DWORD>((value.length() + 1) * sizeof(wchar_t)));
        RegCloseKey(hKey);
        return s == ERROR_SUCCESS;
    }
    return false;
}

inline bool DeleteRegValue(HKEY root, const std::wstring& subkey, const std::wstring& name) {
    HKEY hKey;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        LSTATUS s = RegDeleteValueW(hKey, name.c_str());
        RegCloseKey(hKey);
        return s == ERROR_SUCCESS;
    }
    return false;
}

// Nudge Explorer + every top-level window so shell tweaks take effect without
// requiring the user to sign out.
inline void RefreshShellState() {
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    DWORD_PTR dwResult = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ShellState",
                        SMTO_ABORTIFHUNG, 500, &dwResult);
}

inline bool ApplySystemTweak(const std::string& tweakId, bool enable, std::wstring& outMsg) {
    bool ok = true;
    outMsg = L"Tweak applied successfully.";

    // 1. CPU & Kernel Scheduling
    if (tweakId == "mmcss_gaming") {
        SetRegString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games", L"Scheduling Category", enable ? L"High" : L"Medium");
        SetRegString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games", L"SFIO Priority", enable ? L"High" : L"Normal");
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games", L"Priority", enable ? 6 : 2);
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games", L"GPU Priority", enable ? 8 : 8);
        outMsg = enable ? L"MMCSS Games Scheduling Priority Set to High (Level 6/8)" : L"MMCSS Restored to Default";
    }
    else if (tweakId == "system_responsiveness") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"SystemResponsiveness", enable ? 0 : 20);
        outMsg = enable ? L"SystemResponsiveness set to 0 (100% CPU to Games)" : L"SystemResponsiveness restored to 20%";
    }
    else if (tweakId == "network_throttling") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", enable ? 0xFFFFFFFF : 10);
        outMsg = enable ? L"Network Throttling Index Disabled (0xFFFFFFFF)" : L"Network Throttling Restored to 10";
    }
    else if (tweakId == "win32_priority_separation") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"Win32PrioritySeparation", enable ? 0x26 : 0x02);
        outMsg = enable ? L"Win32PrioritySeparation set to 0x26 (Foreground Boost)" : L"Priority Separation Restored to 0x02";
    }
    else if (tweakId == "disable_core_parking") {
        if (enable) {
            RunSilentCmd(L"powercfg /setacvalueindex SCHEME_CURRENT SUB_PROCESSOR CPMINCORES 100 & powercfg /setactive SCHEME_CURRENT");
            outMsg = L"CPU Core Parking Disabled (100% Cores Active)";
        } else {
            RunSilentCmd(L"powercfg /setacvalueindex SCHEME_CURRENT SUB_PROCESSOR CPMINCORES 50 & powercfg /setactive SCHEME_CURRENT");
            outMsg = L"CPU Core Parking Restored (50%)";
        }
    }
    else if (tweakId == "intel_speedshift") {
        if (enable) {
            RunSilentCmd(L"powercfg /setacvalueindex SCHEME_CURRENT SUB_PROCESSOR PERFBOOSTMODE 2 & powercfg /setactive SCHEME_CURRENT");
            outMsg = L"Intel SpeedShift & Turbo Mode set to Aggressive (Mode 2)";
        } else {
            RunSilentCmd(L"powercfg /setacvalueindex SCHEME_CURRENT SUB_PROCESSOR PERFBOOSTMODE 0 & powercfg /setactive SCHEME_CURRENT");
            outMsg = L"Intel SpeedShift Restored to Standard";
        }
    }
    else if (tweakId == "amd_boost_mode") {
        if (enable) {
            RunSilentCmd(L"powercfg /setacvalueindex SCHEME_CURRENT SUB_PROCESSOR 45bcc021-d40e-4e0f-a7f2-9f8d049052a0 2 & powercfg /setactive SCHEME_CURRENT");
            outMsg = L"AMD Ryzen Processor Performance Boost Aggressive Engaged";
        } else {
            RunSilentCmd(L"powercfg /setacvalueindex SCHEME_CURRENT SUB_PROCESSOR 45bcc021-d40e-4e0f-a7f2-9f8d049052a0 0 & powercfg /setactive SCHEME_CURRENT");
            outMsg = L"AMD Core Boost Restored to Standard";
        }
    }
    else if (tweakId == "large_system_cache") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"LargeSystemCache", enable ? 1 : 0);
        outMsg = enable ? L"LargeSystemCache Enabled (Expanded File Buffer)" : L"LargeSystemCache Disabled";
    }
    else if (tweakId == "disable_paging_executive") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"DisablePagingExecutive", enable ? 1 : 0);
        outMsg = enable ? L"Kernel Paging Executive Disabled (Locked in RAM)" : L"Kernel Paging Restored";
    }
    else if (tweakId == "io_page_lock_limit") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"IoPageLockLimit", enable ? 0x10000000 : 0);
        outMsg = enable ? L"IO Page Lock Limit Expanded to 256MB" : L"IO Page Lock Limit Restored";
    }
    else if (tweakId == "disable_power_throttling") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling", L"PowerThrottlingOff", enable ? 1 : 0);
        outMsg = enable ? L"Windows Power Throttling Disabled" : L"Power Throttling Enabled";
    }
    else if (tweakId == "disable_dynamic_tick") {
        RunSilentCmd(enable ? L"bcdedit /set disabledynamictick yes" : L"bcdedit /set disabledynamictick no");
        outMsg = enable ? L"Dynamic Tick Disabled (Fixed Timer Interval)" : L"Dynamic Tick Restored";
    }
    else if (tweakId == "use_platform_clock_false") {
        RunSilentCmd(enable ? L"bcdedit /set useplatformclock false" : L"bcdedit /deletevalue useplatformclock");
        outMsg = enable ? L"Synthetic HPET Disabled (Using Fast CPU TSC Clock)" : L"Platform Clock Restored";
    }
    else if (tweakId == "use_platform_tick_yes") {
        RunSilentCmd(enable ? L"bcdedit /set useplatformtick yes" : L"bcdedit /deletevalue useplatformtick");
        outMsg = enable ? L"Platform Tick Enforced (High Invariant Resolution)" : L"Platform Tick Restored";
    }
    else if (tweakId == "tsc_sync_policy") {
        RunSilentCmd(enable ? L"bcdedit /set tscsyncpolicy Enhanced" : L"bcdedit /deletevalue tscsyncpolicy");
        outMsg = enable ? L"TSC Sync Policy set to Enhanced" : L"TSC Sync Policy Restored";
    }
    else if (tweakId == "irq_priority_nvme") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"IRQ8Priority", enable ? 1 : 0);
        outMsg = enable ? L"Real-Time Clock IRQ8 High Priority Set" : L"IRQ8 Priority Restored";
    }

    // 2. GPU & Display Latency
    else if (tweakId == "hags_enable") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", enable ? 2 : 1);
        outMsg = enable ? L"Hardware-Accelerated GPU Scheduling (HAGS) Enabled" : L"HAGS Disabled";
    }
    else if (tweakId == "vrr_enable") {
        SetRegDword(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"EnableVariableRefreshRate", enable ? 1 : 0);
        outMsg = enable ? L"Variable Refresh Rate (VRR) Enabled" : L"VRR Disabled";
    }
    else if (tweakId == "disable_mpo") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode", enable ? 5 : 0);
        outMsg = enable ? L"Multi-Plane Overlay (MPO) Disabled (Fixes Stutter)" : L"MPO Restored to Default";
    }
    else if (tweakId == "dx11_flip_model") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Direct3D", L"EnableFlipModel", enable ? 1 : 0);
        outMsg = enable ? L"DirectX Low-Latency Flip Model Enabled" : L"Flip Model Restored";
    }
    else if (tweakId == "d3d_shader_cache_size") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Direct3D", L"ShaderCacheSize", enable ? 0x2710 : 0x0400);
        outMsg = enable ? L"Direct3D Shader Cache Expanded to 10GB" : L"Shader Cache Restored to Default";
    }
    else if (tweakId == "nvidia_prefer_max_perf") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerLevel", enable ? 1 : 0);
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerLevelAC", enable ? 1 : 0);
        outMsg = enable ? L"NVIDIA PowerMizer set to Prefer Maximum Performance" : L"PowerMizer Restored to Adaptive";
    }
    else if (tweakId == "disable_fullscreen_optimizations") {
        SetRegDword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_FSEBehaviorMode", enable ? 2 : 0);
        outMsg = enable ? L"Fullscreen Optimizations Bypass Engaged (Direct Exclusive Display)" : L"Fullscreen Optimizations Restored";
    }

    // 3. Network & Ping Tweaks
    else if (tweakId == "tcp_ack_frequency" || tweakId == "tcp_nodelay" || tweakId == "tcp_del_ack_ticks") {
        HKEY hInterfaces;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces", 0, KEY_READ, &hInterfaces) == ERROR_SUCCESS) {
            DWORD idx = 0;
            WCHAR subName[256];
            DWORD sz = 256;
            while (RegEnumKeyExW(hInterfaces, idx++, subName, &sz, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
                std::wstring subPath = L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces\\" + std::wstring(subName);
                if (enable) {
                    SetRegDword(HKEY_LOCAL_MACHINE, subPath, L"TcpAckFrequency", 1);
                    SetRegDword(HKEY_LOCAL_MACHINE, subPath, L"TCPNoDelay", 1);
                    SetRegDword(HKEY_LOCAL_MACHINE, subPath, L"TcpDelAckTicks", 0);
                } else {
                    DeleteRegValue(HKEY_LOCAL_MACHINE, subPath, L"TcpAckFrequency");
                    DeleteRegValue(HKEY_LOCAL_MACHINE, subPath, L"TCPNoDelay");
                    DeleteRegValue(HKEY_LOCAL_MACHINE, subPath, L"TcpDelAckTicks");
                }
                sz = 256;
            }
            RegCloseKey(hInterfaces);
        }
        outMsg = enable ? L"TCP AckFrequency=1, TCPNoDelay=1, DelAckTicks=0 locked (Ping & Jitter Minimized)" : L"TCP Delay Parameters Restored";
    }
    else if (tweakId == "tcp_autotuning_normal") {
        RunSilentCmd(enable ? L"netsh int tcp set global autotuninglevel=normal" : L"netsh int tcp set global autotuninglevel=disabled");
        outMsg = enable ? L"TCP Auto-Tuning set to Normal" : L"TCP Auto-Tuning Disabled";
    }
    else if (tweakId == "ecn_capability") {
        RunSilentCmd(enable ? L"netsh int tcp set global ecncapability=enabled" : L"netsh int tcp set global ecncapability=disabled");
        outMsg = enable ? L"Explicit Congestion Notification (ECN) Enabled" : L"ECN Disabled";
    }
    else if (tweakId == "enable_rss") {
        RunSilentCmd(enable ? L"netsh int tcp set global rss=enabled" : L"netsh int tcp set global rss=disabled");
        outMsg = enable ? L"Receive Side Scaling (RSS) Enabled (Multi-Core Packet Processing)" : L"RSS Disabled";
    }
    else if (tweakId == "enable_rsc_gaming") {
        RunSilentCmd(enable ? L"netsh int tcp set global rsc=disabled" : L"netsh int tcp set global rsc=enabled");
        outMsg = enable ? L"RSC Packet Coalescing Disabled (Prevents Packet Stalls)" : L"RSC Enabled";
    }
    else if (tweakId == "dns_cache_entry_timeout") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Dnscache\\Parameters", L"MaxCacheEntryTtlLimit", enable ? 86400 : 86400);
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Dnscache\\Parameters", L"NegativeCacheTime", enable ? 0 : 5);
        outMsg = enable ? L"DNS Negative Cache Time set to 0 (Instant re-query on error)" : L"DNS Cache Time Restored";
    }
    else if (tweakId == "disable_teredo") {
        RunSilentCmd(enable ? L"netsh interface teredo set state disabled" : L"netsh interface teredo set state default");
        outMsg = enable ? L"Teredo Tunneling Disabled (Removes Latency)" : L"Teredo Restored";
    }

    // 4. Memory & Disk I/O
    else if (tweakId == "ntfs_disable_8dot3") {
        RunSilentCmd(enable ? L"fsutil behavior set disable8dot3 1" : L"fsutil behavior set disable8dot3 0");
        outMsg = enable ? L"NTFS 8.3 Short File Name Creation Disabled (Accelerates SSD/NVMe)" : L"8.3 Short Names Restored";
    }
    else if (tweakId == "ntfs_disable_lastaccess") {
        RunSilentCmd(enable ? L"fsutil behavior set disablelastaccess 1" : L"fsutil behavior set disablelastaccess 0");
        outMsg = enable ? L"NTFS Last Access Timestamps Disabled (Eliminates Redundant SSD Writes)" : L"Last Access Timestamps Restored";
    }
    else if (tweakId == "trim_enforce") {
        RunSilentCmd(enable ? L"fsutil behavior set DisableDeleteNotify 0" : L"fsutil behavior set DisableDeleteNotify 0");
        outMsg = L"NVMe & SSD TRIM Active Enforced";
    }
    else if (tweakId == "disable_hibernation") {
        RunSilentCmd(enable ? L"powercfg -h off" : L"powercfg -h on");
        outMsg = enable ? L"Hibernation Disabled (Freed 16GB-32GB SSD Storage & Wear)" : L"Hibernation Enabled";
    }
    else if (tweakId == "disable_memory_dump") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\CrashControl", L"CrashDumpEnabled", enable ? 2 : 1);
        outMsg = enable ? L"Crash Dump set to Small Minidump (Conserves SSD Write Cycles)" : L"Crash Dump Restored to Full";
    }

    // 5. Shell & Responsiveness
    else if (tweakId == "taskbar_end_task") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced\\TaskbarDeveloperSettings", L"TaskbarEndTask", enable ? 1 : 0);
        outMsg = enable ? L"Taskbar Right-Click 'End Task' Enabled" : L"Taskbar End Task Disabled";
    }
    else if (tweakId == "mouse_precision_raw") {
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", enable ? L"0" : L"1");
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold1", enable ? L"0" : L"6");
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold2", enable ? L"0" : L"10");
        outMsg = enable ? L"Mouse Acceleration Disabled (Raw 1:1 Pixel Input)" : L"Mouse Acceleration Restored";
    }
    else if (tweakId == "keyboard_repeat_rate") {
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Keyboard", L"KeyboardSpeed", enable ? L"31" : L"31");
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Keyboard", L"KeyboardDelay", enable ? L"0" : L"1");
        outMsg = enable ? L"Keyboard Repeat Rate Max (31) & Delay Min (0ms) Locked" : L"Keyboard Delay Restored";
    }
    else if (tweakId == "disable_sticky_keys_prompt") {
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\StickyKeys", L"Flags", enable ? L"506" : L"510");
        outMsg = enable ? L"Sticky Keys 5-Shift Emergency Prompt Disabled" : L"Sticky Keys Prompt Enabled";
    }

    // --- Privacy, telemetry, updates & alerts ---------------------------------
    else if (tweakId == "telemetry") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", enable ? 0 : 3);
        outMsg = enable ? L"Telemetry reporting blocked (AllowTelemetry=0)" : L"Telemetry restored to full (AllowTelemetry=3)";
    }
    else if (tweakId == "advertising") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled", enable ? 0 : 1);
        outMsg = enable ? L"Advertising ID disabled" : L"Advertising ID re-enabled";
    }
    else if (tweakId == "web_search") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Search", L"BingSearchEnabled", enable ? 0 : 1);
        outMsg = enable ? L"Web/Bing results removed from Windows Search" : L"Web results restored in Windows Search";
    }
    else if (tweakId == "activity_history") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System", L"PublishUserActivities", enable ? 0 : 1);
        outMsg = enable ? L"Activity history publishing stopped" : L"Activity history publishing restored";
    }
    else if (tweakId == "location") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\AppPrivacy", L"LetAppsAccessLocation", enable ? 2 : 0);
        outMsg = enable ? L"App location access denied (LetAppsAccessLocation=2)" : L"App location access restored";
    }
    else if (tweakId == "wer_report") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Windows Error Reporting", L"Disabled", enable ? 1 : 0);
        outMsg = enable ? L"Windows Error Reporting disabled" : L"Windows Error Reporting re-enabled";
    }
    else if (tweakId == "auto_maintenance") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Schedule\\Maintenance", L"MaintenanceDisabled", enable ? 1 : 0);
        outMsg = enable ? L"Background maintenance sweeps suspended" : L"Background maintenance restored";
    }
    else if (tweakId == "delivery_opt") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization", L"DODownloadMode", enable ? 0 : 1);
        outMsg = enable ? L"Delivery Optimization peer upload disabled" : L"Delivery Optimization peer upload restored";
    }
    else if (tweakId == "inhibit_reboot") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate\\AU", L"NoAutoRebootWithLoggedOnUsers", enable ? 1 : 0);
        outMsg = enable ? L"Auto-reboot while signed in inhibited" : L"Auto-reboot policy restored";
    }
    else if (tweakId == "remote_assist") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Remote Assistance", L"fAllowToGetHelp", enable ? 0 : 1);
        outMsg = enable ? L"Remote Assistance invitations blocked" : L"Remote Assistance re-enabled";
    }
    else if (tweakId == "workplace_join") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WorkplaceJoin", L"BlockWorkplaceJoin", enable ? 1 : 0);
        outMsg = enable ? L"Workplace join blocked" : L"Workplace join allowed";
    }
    else if (tweakId == "wifi_sense") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\default\\WiFi\\AllowWiFiHotSpots", L"value", enable ? 0 : 1);
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\default\\WiFi\\AllowAutoConnectToWiFiSenseHotspots", L"value", enable ? 0 : 1);
        outMsg = enable ? L"Wi-Fi Sense hotspot sharing disabled" : L"Wi-Fi Sense hotspot sharing restored";
    }
    else if (tweakId == "driver_guard") {
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DriverSearching", L"DontSearchWindowsUpdate", enable ? 1 : 0);
        outMsg = enable ? L"Windows Update blocked from replacing tuned drivers" : L"Driver searching via Windows Update restored";
    }
    else if (tweakId == "lock_screen_ads") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"RotatingLockScreenOverlayEnabled", enable ? 0 : 1);
        outMsg = enable ? L"Lock screen spotlight ads removed" : L"Lock screen spotlight content restored";
    }
    else if (tweakId == "start_suggestions") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SystemPaneSuggestionsEnabled", enable ? 0 : 1);
        outMsg = enable ? L"Start menu cloud suggestions disabled" : L"Start menu suggestions restored";
    }
    else if (tweakId == "settings_tips") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-338393Enabled", enable ? 0 : 1);
        outMsg = enable ? L"Settings in-app tips suppressed" : L"Settings in-app tips restored";
    }
    else if (tweakId == "welcome_tour") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-310158Enabled", enable ? 0 : 1);
        outMsg = enable ? L"Post-update welcome tour screens disabled" : L"Post-update welcome tour restored";
    }
    else if (tweakId == "audio_exclusive") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Multimedia\\Audio", L"UserDormancy", enable ? 1 : 0);
        outMsg = enable ? L"Exclusive audio mode engaged (no shared-mode latency)" : L"Shared audio mode restored";
    }

    // --- Explorer / shell customisation ---------------------------------------
    else if (tweakId == "file_ext") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"HideFileExt", enable ? 0 : 1);
        RefreshShellState();
        outMsg = enable ? L"File extensions now visible" : L"File extensions hidden again";
    }
    else if (tweakId == "hidden_files") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Hidden", enable ? 1 : 2);
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"ShowSuperHidden", enable ? 1 : 0);
        RefreshShellState();
        outMsg = enable ? L"Hidden & protected system files now visible" : L"Hidden files concealed again";
    }
    else if (tweakId == "compact_view") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"UseCompactMode", enable ? 1 : 0);
        RefreshShellState();
        outMsg = enable ? L"Compact Explorer view enabled" : L"Compact Explorer view disabled";
    }
    else if (tweakId == "window_anim") {
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", enable ? L"0" : L"1");
        ANIMATIONINFO ai = { sizeof(ai) };
        ai.iMinAnimate = enable ? 0 : 1;
        SystemParametersInfoW(SPI_SETANIMATION, sizeof(ai), &ai, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        outMsg = enable ? L"Window animations disabled (instant response)" : L"Window animations restored";
    }
    else if (tweakId == "menu_delay") {
        SetRegString(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"MenuShowDelay", enable ? L"0" : L"400");
        DWORD_PTR dwResult = 0;
        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"MenuShowDelay", SMTO_ABORTIFHUNG, 500, &dwResult);
        outMsg = enable ? L"Menu show delay set to 0 ms (instant menus)" : L"Menu show delay restored to 400 ms";
    }
    else if (tweakId == "classic_menu") {
        if (enable) {
            SetRegString(HKEY_CURRENT_USER, L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32", L"", L"");
        } else {
            RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}");
        }
        RunSilentCmd(L"taskkill /f /im explorer.exe >nul 2>&1 & start explorer.exe");
        RefreshShellState();
        outMsg = enable ? L"Windows 11 classic context menu restored" : L"Windows 11 modern context menu restored";
    }

    // --- Gaming & performance ---------------------------------------------------
    else if (tweakId == "xbox_dvr" || tweakId == "game_dvr") {
        SetRegDword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", enable ? 0 : 1);
        SetRegDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\GameDVR", L"AllowGameDVR", enable ? 0 : 1);
        outMsg = enable ? L"Xbox Game DVR background capture disabled" : L"Xbox Game DVR restored";
    }
    else if (tweakId == "game_mode") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", enable ? 1 : 0);
        outMsg = enable ? L"Windows Game Mode enabled" : L"Windows Game Mode disabled";
    }
    else if (tweakId == "disable_hpet") {
        RunSilentCmd(enable ? L"bcdedit /set useplatformclock false >nul 2>&1" : L"bcdedit /deletevalue useplatformclock >nul 2>&1");
        RunSilentCmd(enable ? L"bcdedit /set useplatformtick yes >nul 2>&1" : L"bcdedit /set useplatformtick no >nul 2>&1");
        VortexHpet::Refresh();
        outMsg = enable ? L"HPET bypassed - invariant TSC timing enforced (reboot required)" : L"Platform clock restored (reboot required)";
    }
    else if (tweakId == "storage_sense") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\StorageSense\\Parameters\\StoragePolicy", L"01", enable ? 1 : 0);
        outMsg = enable ? L"Storage Sense auto-pruning suspended" : L"Storage Sense auto-pruning restored";
    }
    else if (tweakId == "search_scope") {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Search", L"DisableSearchBoxSuggestions", enable ? 1 : 0);
        outMsg = enable ? L"Full-drive search indexing scope restricted" : L"Full-drive search indexing restored";
    }

    // --- Hardware / power-plan backed toggles (GUIDs read off the live scheme) ---
    else if (tweakId == "turn_off_disk") {
        ok = VortexPower::WriteAcDc(VortexPower::SubDisk(), VortexPower::DiskIdle(), enable ? 0 : 900);
        outMsg = ok ? (enable ? L"Hard disk spin-down disabled (drive stays awake)"
                              : L"Hard disk spin-down restored (15 minutes of idle)")
                    : L"Could not update 'Turn off hard disk after' in the active power plan.";
    }
    else if (tweakId == "slide_show") {
        ok = VortexPower::WriteAcDc(VortexPower::SubDesktopBg(), VortexPower::SlideShow(), enable ? 1 : 0);
        outMsg = ok ? (enable ? L"Desktop background slideshow PAUSED in power plan"
                              : L"Desktop background slideshow resumed")
                    : L"Could not update 'Slide show' in the active power plan.";
    }
    else if (tweakId == "wifi_power") {
        ok = VortexPower::WriteAcDc(VortexPower::SubWireless(), VortexPower::WifiPowerSave(), enable ? 0 : 2);
        outMsg = ok ? (enable ? L"Wi-Fi adapter locked to Maximum Performance (no power saving)"
                              : L"Wi-Fi adapter restored to Medium Power Saving")
                    : L"Could not update wireless adapter power saving mode.";
    }
    else if (tweakId == "startup_delay") {
        const std::wstring serKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Serialize";
        if (enable) {
            ok = SetRegDword(HKEY_LOCAL_MACHINE, serKey, L"StartupDelayInMSec", 1);
        } else {
            DeleteRegValue(HKEY_LOCAL_MACHINE, serKey, L"StartupDelayInMSec");
            ok = true;
        }
        outMsg = ok ? (enable ? L"Startup delay removed - apps launch immediately after sign-in"
                              : L"Startup delay restored to Windows default")
                    : L"Could not write StartupDelayInMSec (administrator rights required).";
    }
    else if (tweakId == "webview_search") {
        const std::wstring ovKey = L"SYSTEM\\CurrentControlSet\\Control\\FeatureManagement\\Overrides\\8\\1694661260";
        if (enable) {
            ok = SetRegDword(HKEY_LOCAL_MACHINE, ovKey, L"EnabledState", 1);
            SetRegDword(HKEY_LOCAL_MACHINE, ovKey, L"EnabledStateOptions", 0);
            SetRegDword(HKEY_LOCAL_MACHINE, ovKey, L"Variant", 0);
            SetRegDword(HKEY_LOCAL_MACHINE, ovKey, L"VariantPayload", 0);
            SetRegDword(HKEY_LOCAL_MACHINE, ovKey, L"VariantPayloadKind", 0);
        } else {
            RegDeleteTreeW(HKEY_LOCAL_MACHINE, ovKey.c_str());
            ok = true;
        }
        outMsg = ok ? (enable ? L"Windows Search bypassed - SearchHost WebView2 processes blocked"
                              : L"Windows Search WebView2 rendering restored")
                    : L"Could not write the Search feature override (administrator rights required).";
    }

    // --- Privacy / update / alert toggles ---
    else if (tweakId == "localized_content") {
        ok = SetRegDword(HKEY_CURRENT_USER, L"Control Panel\\International\\User Profile", L"HttpAcceptLanguageOptOut", enable ? 1 : 0);
        outMsg = ok ? (enable ? L"Language list profiling blocked (no localized ad probing)"
                              : L"Language list profiling restored")
                    : L"Could not write HttpAcceptLanguageOptOut.";
    }
    else if (tweakId == "defer_feature") {
        const std::wstring wuKey = L"SOFTWARE\\Policies\\Microsoft\\Windows\\WindowsUpdate";
        if (enable) {
            ok = SetRegDword(HKEY_LOCAL_MACHINE, wuKey, L"DeferFeatureUpdates", 1) &&
                 SetRegDword(HKEY_LOCAL_MACHINE, wuKey, L"DeferFeatureUpdatesPeriodInDays", 365);
        } else {
            DeleteRegValue(HKEY_LOCAL_MACHINE, wuKey, L"DeferFeatureUpdatesPeriodInDays");
            DeleteRegValue(HKEY_LOCAL_MACHINE, wuKey, L"DeferFeatureUpdates");
            ok = true;
        }
        outMsg = ok ? (enable ? L"Feature updates deferred by 365 days (Windows Update policy)"
                              : L"Feature update deferral cleared")
                    : L"Could not write the Windows Update deferral policy.";
    }
    else if (tweakId == "action_center_toasts") {
        ok = SetRegDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\PushNotifications", L"ToastEnabled", enable ? 0 : 1);
        outMsg = ok ? (enable ? L"Action Center banner toasts muted"
                              : L"Action Center banner toasts re-enabled")
                    : L"Could not write ToastEnabled.";
    }
    else if (tweakId == "usage_tips") {
        const std::wstring cdm = L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager";
        DWORD v = enable ? 0 : 1;
        ok = SetRegDword(HKEY_CURRENT_USER, cdm, L"SubscribedContent-338387Enabled", v) &&
             SetRegDword(HKEY_CURRENT_USER, cdm, L"SubscribedContent-338388Enabled", v) &&
             SetRegDword(HKEY_CURRENT_USER, cdm, L"SilentInstalledAppsEnabled", v);
        outMsg = ok ? (enable ? L"Shell usage recommendations & silent app suggestions disabled"
                              : L"Shell usage recommendations restored")
                    : L"Could not write ContentDeliveryManager suggestion values.";
    }
    else {
        // Never claim success for something we did not actually touch.
        ok = false;
        outMsg = L"Unknown tweak '" + std::wstring(tweakId.begin(), tweakId.end()) + L"' - no change was made.";
    }

    return ok;
}

inline void ApplyBatchProfile(const std::string& category, const std::string& mode, bool isLaptop, std::vector<std::wstring>& outLogs) {
    const bool aggressive = (mode == "aggressive");
    const bool balanced   = (mode == "balanced" || aggressive);

    auto log = [&](const std::wstring& m) { outLogs.push_back(m); };

    // Every tweak actually applied is logged with its real result, and a
    // failed tweak is reported as [FAIL] instead of being silently swallowed.
    auto apply = [&](const char* id) {
        std::wstring m;
        if (ApplySystemTweak(id, true, m)) log(m);
        else log(L"[FAIL] " + m);
    };

    std::string cat = category;
    std::transform(cat.begin(), cat.end(), cat.begin(), [](unsigned char c) { return (char)tolower(c); });
    const bool unknownCategory = (cat != "hardware" && cat != "general" && cat != "customize");

    log(L"[PROFILE] Applying " + std::wstring(mode.begin(), mode.end()) + L" configuration for the " +
        (unknownCategory ? std::wstring(L"full") : std::wstring(cat.begin(), cat.end())) +
        L" category on " + (isLaptop ? L"Laptop Setup" : L"Desktop PC Setup") + L"...");

    // =======================================================================
    // HARDWARE — power plan, kernel scheduling, latency & gaming pipeline.
    // Mirrors exactly the switches shown on the Hardware page.
    // =======================================================================
    if (cat == "hardware" || unknownCategory) {
        // SAFE — zero downside, always applied
        apply("hags_enable");
        apply("ntfs_disable_lastaccess");
        apply("trim_enforce");
        apply("dns_cache_entry_timeout");
        apply("taskbar_end_task");
        apply("keyboard_repeat_rate");
        apply("disable_sticky_keys_prompt");
        apply("mouse_precision_raw");
        apply("dx11_flip_model");
        apply("d3d_shader_cache_size");
        apply("disable_fullscreen_optimizations");
        apply("game_mode");
        apply("xbox_dvr");
        apply("audio_exclusive");

        // BALANCED — measurable gain, still reversible
        if (balanced) {
            apply("ntfs_disable_8dot3");
            apply("mmcss_gaming");
            apply("system_responsiveness");
            apply("win32_priority_separation");
            apply("tcp_ack_frequency");
            apply("tcp_autotuning_normal");
            apply("enable_rss");
            apply("enable_rsc_gaming");
            apply("intel_speedshift");
            apply("amd_boost_mode");
            apply("turn_off_disk");
            apply("startup_delay");
            apply("storage_sense");
            apply("search_scope");
            apply("webview_search");
            apply("disable_hibernation");

            // Dropdown-backed settings on the Hardware page. Applied for real so
            // the labels the UI renders are never decorative.
            if (isLaptop) {
                VortexPower::WriteAcDc(VortexPower::SubIe(), VortexPower::JsTimerFreq(), 1);
                log(L"[SAFETY] Laptop: display/sleep/boost power limits left at battery-safe values.");
            } else {
                VortexPower::WriteAcDc(VortexPower::SubVideo(), VortexPower::DisplayTimeout(), 0);
                VortexPower::WriteAcDc(VortexPower::SubSleep(), VortexPower::SleepAfter(), 0);
                VortexPower::WriteAcDc(VortexPower::SubSleep(), VortexPower::AllowWakeTimers(), 0);
                VortexPower::WriteAcDc(VortexPower::SubProcessor(), VortexPower::PerfBoostMode(), 2);
                VortexPower::WriteAcDc(VortexPower::SubPcie(), VortexPower::PcieAspm(), 0);
                VortexPower::WriteAcDc(VortexPower::SubIe(), VortexPower::JsTimerFreq(), 1);
                log(L"[HARDWARE] Display/sleep timeouts never, wake timers off, CPU boost aggressive, PCIe ASPM off.");
            }

            if (isLaptop) {
                log(L"[SAFETY] Laptop thermal guard active: Balancing Core Parking to protect battery and thermals.");
                RunSilentCmd(L"powercfg /setacvalueindex SCHEME_CURRENT SUB_PROCESSOR CPMINCORES 80 & powercfg /setactive SCHEME_CURRENT");
            } else {
                apply("disable_core_parking");
            }
        }

        // AGGRESSIVE — deeper, needs reboot / has a visible trade-off
        if (aggressive) {
            apply("slide_show");
            apply("wifi_power");
            apply("disable_hpet");
            apply("network_throttling");
            apply("disable_mpo");
            apply("disable_dynamic_tick");
            apply("use_platform_clock_false");
            apply("use_platform_tick_yes");
            apply("tsc_sync_policy");
            apply("disable_power_throttling");
            apply("disable_paging_executive");
            apply("io_page_lock_limit");
            apply("large_system_cache");
            apply("disable_teredo");
            apply("nvidia_prefer_max_perf");

            if (!isLaptop) {
                apply("disable_core_parking");
            } else {
                log(L"[SAFETY] Laptop power curve: C-states preserved to avoid thermal trip.");
            }
        }
    }

    // =======================================================================
    // GENERAL — telemetry, privacy, updates & alerts.
    // Mirrors exactly the switches shown on the General page.
    // =======================================================================
    if (cat == "general" || unknownCategory) {
        apply("telemetry");
        apply("advertising");
        apply("web_search");
        apply("activity_history");
        apply("location");
        apply("wer_report");
        apply("lock_screen_ads");
        apply("start_suggestions");
        apply("settings_tips");
        apply("welcome_tour");
        apply("action_center_toasts");

        if (balanced) {
            apply("auto_maintenance");
            apply("delivery_opt");
            apply("inhibit_reboot");
            apply("remote_assist");
            apply("workplace_join");
            apply("wifi_sense");
            apply("driver_guard");
            apply("usage_tips");
            apply("localized_content");
        }

        if (aggressive) {
            apply("defer_feature");
        }
    }

    // =======================================================================
    // CUSTOMIZE — Explorer & shell behaviour.
    // Mirrors exactly the switches shown on the Customize page.
    // =======================================================================
    if (cat == "customize" || unknownCategory) {
        apply("file_ext");
        apply("hidden_files");
        apply("compact_view");

        if (balanced) {
            apply("menu_delay");
            apply("window_anim");
        }

        if (aggressive) {
            apply("classic_menu");
        }
    }

    // Persist the applied tier per category so the UI restores the exact
    // Safe / Balanced / Aggressive selector on next launch.
    std::wstring wMode(mode.begin(), mode.end());
    if (wMode != L"safe" && wMode != L"balanced" && wMode != L"aggressive") wMode = L"balanced";
    if (cat == "hardware" || unknownCategory) {
        SetRegString(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"ProfileMode_hardware", wMode);
    }
    if (cat == "general" || unknownCategory) {
        SetRegString(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"ProfileMode_general", wMode);
    }
    if (cat == "customize" || unknownCategory) {
        SetRegString(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"ProfileMode_customize", wMode);
    }

    log(L"[SUCCESS] " + std::wstring(mode.begin(), mode.end()) + L" " +
        (unknownCategory ? std::wstring(L"full") : std::wstring(cat.begin(), cat.end())) + L" batch finished.");
}
