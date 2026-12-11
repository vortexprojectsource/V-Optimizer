#pragma once
#include <windows.h>
#include <winioctl.h>
#include <dxgi.h>
#include <string>
#include <sstream>
#include <iomanip>
#include <vector>
#include <algorithm>
#include <intrin.h>

struct ServiceAuditItem {
    std::string name;
    std::string display;
    bool isRunning;
};

struct InstalledGamesAudit {
    bool roblox = false;
    bool valorant = false;
    bool fivem = false;
    bool minecraft_java = false;
    bool minecraft_bedrock = false;
};

struct DriveAudit {
    int totalGb = 0;
    int freeGb = 0;
    int usedGb = 0;
    int usedPercent = 0;
    std::string model;
    std::string busType;
    std::string mediaType;
    bool trimEnabled = true;
};

inline bool IsRunningAsAdmin() {
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminGroup)) {
        CheckTokenMembership(nullptr, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }
    return isAdmin != FALSE;
}

struct SystemAuditResult {
    bool isAdmin = false;
    bool isLaptop = false;
    std::string formFactor = "Desktop";
    int batteryPercent = 100;
    bool acPluggedIn = true;
    std::string cpuInstructions = "x64, SSE4.2, AVX2, FMA3";
    std::string gpuVendor = "Unknown";
    int gpuVramMb = 0;
    std::string gpuSecondary;
    std::string windowsBuild;
    std::string userName;
    std::string cpuName;
    int coreCount = 4;
    int threadCount = 4;
    int cpuMhz = 2800;
    int cpuBaseMhz = 0;
    int ramTotalGb = 16;
    int ramAvailGb = 8;
    int ramUsagePercent = 50;
    double ramExactTotalGb = 0.0;
    double ramExactUsedGb = 0.0;
    int ramInstalledGb = 0;
    std::string ramType;
    int ramSpeedMhz = 0;
    int cpuUsagePercent = 18;
    std::string gpuName;
    std::string osName;
    std::string moboManufacturer;
    std::string moboProduct;
    std::string biosVersion;
    std::string sysManufacturer;
    std::string sysProductName;
    bool secureBootEnabled = false;
    std::string powerPlan;
    int displayWidth = 1920;
    int displayHeight = 1080;
    int refreshRate = 144;
    float timerMs = 0.500f;
    bool emuRunning = false;
    DWORD emuPid = 0;
    bool gameDvrDisabled = true;
    bool classicMenuEnabled = false;
    bool hiddenFilesShown = false;
    bool fileExtShown = false;
    bool compactView = false;
    bool telemetryDisabled = false;
    bool webSearchDisabled = false;
    bool advertisingDisabled = false;
    bool winDefendRunning = false;
    bool secHealthRunning = false;
    bool firewallRunning = false;
    bool realtimeProtectionEnabled = true;
    bool uacEnabled = true;
    bool remoteAssistDisabled = false;
    bool workplaceJoinBlocked = false;
    bool driverGuardEnabled = false;
    bool gameModeEnabled = true;
    std::vector<ServiceAuditItem> services;
    InstalledGamesAudit games;
    DriveAudit drive;

    std::wstring ToJson(const wchar_t* eventName = L"audit_result") const {
        std::wstringstream ss;
        ss << L"{\"event\":\"" << eventName << L"\",";
        
        auto esc = [](const std::string& s) -> std::wstring {
            if (s.empty()) return L"";
            int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.length(), nullptr, 0);
            std::wstring ws(len, 0);
            MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.length(), &ws[0], len);
            std::wstring res;
            for (wchar_t c : ws) {
                if (c == L'\"') res += L"\\\"";
                else if (c == L'\\') res += L"\\\\";
                else if (c == L'\r' || c == L'\n' || c == L'\t') res += L' ';
                else res += c;
            }
            return res;
        };

        ss << L"\"isAdmin\":" << (isAdmin ? L"true" : L"false") << L",";
        ss << L"\"isLaptop\":" << (isLaptop ? L"true" : L"false") << L",";
        ss << L"\"formFactor\":\"" << esc(formFactor) << L"\",";
        ss << L"\"batteryPercent\":" << batteryPercent << L",";
        ss << L"\"acPluggedIn\":" << (acPluggedIn ? L"true" : L"false") << L",";
        ss << L"\"cpuInstructions\":\"" << esc(cpuInstructions) << L"\",";
        ss << L"\"gpuVendor\":\"" << esc(gpuVendor) << L"\",";
        ss << L"\"gpuVramMb\":" << gpuVramMb << L",";
        ss << L"\"gpuSecondary\":\"" << esc(gpuSecondary) << L"\",";
        ss << L"\"windowsBuild\":\"" << esc(windowsBuild) << L"\",";
        ss << L"\"userName\":\"" << esc(userName) << L"\",";
        ss << L"\"cpu\":\"" << esc(cpuName) << L"\",";
        ss << L"\"cores\":" << coreCount << L",";
        ss << L"\"threads\":" << threadCount << L",";
        ss << L"\"cpuMhz\":" << cpuMhz << L",";
        ss << L"\"ramTotalGb\":" << ramTotalGb << L",";
        ss << L"\"ramAvailGb\":" << ramAvailGb << L",";
        ss << std::fixed << std::setprecision(1);
        ss << L"\"ramExactTotalGb\":" << ramExactTotalGb << L",";
        ss << L"\"ramExactUsedGb\":" << ramExactUsedGb << L",";
        ss << std::setprecision(3);
        ss << L"\"ramInstalledGb\":" << ramInstalledGb << L",";
        ss << L"\"ramType\":\"" << esc(ramType) << L"\",";
        ss << L"\"ramSpeedMhz\":" << ramSpeedMhz << L",";
        ss << L"\"ramUsagePercent\":" << ramUsagePercent << L",";
        ss << L"\"gpu\":\"" << esc(gpuName) << L"\",";
        ss << L"\"os\":\"" << esc(osName) << L"\",";
        ss << L"\"moboManufacturer\":\"" << esc(moboManufacturer) << L"\",";
        ss << L"\"moboProduct\":\"" << esc(moboProduct) << L"\",";
        ss << L"\"biosVersion\":\"" << esc(biosVersion) << L"\",";
        ss << L"\"sysManufacturer\":\"" << esc(sysManufacturer) << L"\",";
        ss << L"\"sysProductName\":\"" << esc(sysProductName) << L"\",";
        ss << L"\"secureBoot\":" << (secureBootEnabled ? L"true" : L"false") << L",";
        ss << L"\"powerPlan\":\"" << esc(powerPlan) << L"\",";
        ss << L"\"displayWidth\":" << displayWidth << L",";
        ss << L"\"displayHeight\":" << displayHeight << L",";
        ss << L"\"refreshRate\":" << refreshRate << L",";
        ss << L"\"timerMs\":" << timerMs << L",";
        ss << L"\"emuRunning\":" << (emuRunning ? L"true" : L"false") << L",";
        ss << L"\"emuPid\":" << emuPid << L",";
        ss << L"\"gameDvrDisabled\":" << (gameDvrDisabled ? L"true" : L"false") << L",";
        ss << L"\"classicMenuEnabled\":" << (classicMenuEnabled ? L"true" : L"false") << L",";
        ss << L"\"hiddenFilesShown\":" << (hiddenFilesShown ? L"true" : L"false") << L",";
        ss << L"\"fileExtShown\":" << (fileExtShown ? L"true" : L"false") << L",";
        ss << L"\"compactView\":" << (compactView ? L"true" : L"false") << L",";
        ss << L"\"telemetryDisabled\":" << (telemetryDisabled ? L"true" : L"false") << L",";
        ss << L"\"webSearchDisabled\":" << (webSearchDisabled ? L"true" : L"false") << L",";
        ss << L"\"advertisingDisabled\":" << (advertisingDisabled ? L"true" : L"false") << L",";
        ss << L"\"winDefendRunning\":" << (winDefendRunning ? L"true" : L"false") << L",";
        ss << L"\"secHealthRunning\":" << (secHealthRunning ? L"true" : L"false") << L",";
        ss << L"\"firewallRunning\":" << (firewallRunning ? L"true" : L"false") << L",";
        ss << L"\"realtimeProtectionEnabled\":" << (realtimeProtectionEnabled ? L"true" : L"false") << L",";
        ss << L"\"uacEnabled\":" << (uacEnabled ? L"true" : L"false") << L",";
        ss << L"\"remoteAssistDisabled\":" << (remoteAssistDisabled ? L"true" : L"false") << L",";
        ss << L"\"workplaceJoinBlocked\":" << (workplaceJoinBlocked ? L"true" : L"false") << L",";
        ss << L"\"driverGuardEnabled\":" << (driverGuardEnabled ? L"true" : L"false") << L",";
        ss << L"\"gameModeEnabled\":" << (gameModeEnabled ? L"true" : L"false") << L",";
        ss << L"\"drive\":{\"totalGb\":" << drive.totalGb << L",\"freeGb\":" << drive.freeGb
           << L",\"usedGb\":" << drive.usedGb << L",\"percent\":" << drive.usedPercent
           << L",\"model\":\"" << esc(drive.model) << L"\",\"busType\":\"" << esc(drive.busType)
           << L"\",\"mediaType\":\"" << esc(drive.mediaType) << L"\",\"trim\":" << (drive.trimEnabled ? L"true" : L"false") << L"},";
        ss << L"\"games\":{\"roblox\":" << (games.roblox ? L"true" : L"false")
           << L",\"valorant\":" << (games.valorant ? L"true" : L"false")
           << L",\"fivem\":" << (games.fivem ? L"true" : L"false")
           << L",\"minecraft_java\":" << (games.minecraft_java ? L"true" : L"false")
           << L",\"minecraft_bedrock\":" << (games.minecraft_bedrock ? L"true" : L"false") << L"},";
        ss << L"\"services\":[";

        for (size_t i = 0; i < services.size(); ++i) {
            if (i > 0) ss << L",";
            ss << L"{\"name\":\"" << esc(services[i].name) << L"\",\"display\":\"" << esc(services[i].display)
               << L"\",\"running\":" << (services[i].isRunning ? L"true" : L"false") << L"}";
        }
        ss << L"]}";
        return ss.str();
    }
};

// Scan the three Uninstall registry hives for a display name. This is the
// authoritative "is it really installed" check — folder heuristics miss games
// installed to other drives or under a different directory.
inline bool IsUninstallEntryInstalled(const std::wstring& needle) {
    struct Root { HKEY h; const wchar_t* sub; };
    const Root roots[] = {
        { HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall" },
        { HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall" },
        { HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall" }
    };

    std::wstring want = needle;
    std::transform(want.begin(), want.end(), want.begin(),
                   [](wchar_t c) { return (wchar_t)towlower(c); });

    for (const auto& r : roots) {
        HKEY hRoot = nullptr;
        if (RegOpenKeyExW(r.h, r.sub, 0, KEY_READ, &hRoot) != ERROR_SUCCESS) continue;

        wchar_t subName[256];
        DWORD subLen = 256;
        DWORD idx = 0;
        while (RegEnumKeyExW(hRoot, idx++, subName, &subLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
            HKEY hSub = nullptr;
            if (RegOpenKeyExW(hRoot, subName, 0, KEY_READ, &hSub) == ERROR_SUCCESS) {
                wchar_t display[512] = { 0 };
                DWORD sz = sizeof(display);
                DWORD type = 0;
                if (RegQueryValueExW(hSub, L"DisplayName", nullptr, &type, (LPBYTE)display, &sz) == ERROR_SUCCESS &&
                    (type == REG_SZ || type == REG_EXPAND_SZ)) {
                    std::wstring dn(display);
                    std::transform(dn.begin(), dn.end(), dn.begin(),
                                   [](wchar_t c) { return (wchar_t)towlower(c); });
                    if (dn.find(want) != std::wstring::npos) {
                        RegCloseKey(hSub);
                        RegCloseKey(hRoot);
                        return true;
                    }
                }
                RegCloseKey(hSub);
            }
            subLen = 256;
        }
        RegCloseKey(hRoot);
    }
    return false;
}

inline bool PathExists(const std::wstring& p) {
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

inline bool AnyPackageInstalled(const wchar_t* pattern) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    FindClose(h);
    return true;
}

inline InstalledGamesAudit DetectInstalledGames() {
    InstalledGamesAudit g;

    WCHAR localApp[MAX_PATH] = { 0 };
    WCHAR appData[MAX_PATH] = { 0 };
    GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH);
    GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);

    // Roblox — store/desktop client plus the Microsoft Store package
    g.roblox = PathExists(std::wstring(localApp) + L"\\Roblox") ||
               AnyPackageInstalled((std::wstring(localApp) + L"\\Packages\\RobloxCorporation.Roblox*").c_str()) ||
               IsUninstallEntryInstalled(L"roblox");

    // VALORANT — default path, Riot metadata, or any other drive via registry
    g.valorant = PathExists(L"C:\\Riot Games\\VALORANT") ||
                 PathExists(L"C:\\ProgramData\\Riot Games\\Metadata\\valorant.live") ||
                 IsUninstallEntryInstalled(L"valorant");

    // FiveM — %LOCALAPPDATA%\FiveM, CitizenFX, or a drive-level install
    g.fivem = PathExists(std::wstring(localApp) + L"\\FiveM") ||
              PathExists(std::wstring(localApp) + L"\\CitizenFX") ||
              IsUninstallEntryInstalled(L"fivem");

    // Minecraft: Java Edition — the launcher alone does not count
    g.minecraft_java = PathExists(std::wstring(appData) + L"\\.minecraft") ||
                       IsUninstallEntryInstalled(L"minecraft: java edition");

    // Minecraft for Windows (Bedrock) — any of the package family names
    g.minecraft_bedrock =
        AnyPackageInstalled((std::wstring(localApp) + L"\\Packages\\Microsoft.MinecraftUWP*").c_str()) ||
        AnyPackageInstalled((std::wstring(localApp) + L"\\Packages\\Microsoft.MinecraftWindowsBeta*").c_str()) ||
        IsUninstallEntryInstalled(L"minecraft windows 10") ||
        IsUninstallEntryInstalled(L"minecraft bedrock");

    return g;
}

inline std::wstring GamesToJson() {
    InstalledGamesAudit g = DetectInstalledGames();
    std::wstringstream ss;
    ss << L"{\"event\":\"games_result\",\"games\":{"
       << L"\"roblox\":" << (g.roblox ? L"true" : L"false")
       << L",\"valorant\":" << (g.valorant ? L"true" : L"false")
       << L",\"fivem\":" << (g.fivem ? L"true" : L"false")
       << L",\"minecraft_java\":" << (g.minecraft_java ? L"true" : L"false")
       << L",\"minecraft_bedrock\":" << (g.minecraft_bedrock ? L"true" : L"false")
       << L"}}";
    return ss.str();
}

// ---------------------------------------------------------------------------
// Real installed-application scan. The App Vault used to render a static
// snapshot (installed_apps.js) filtered only by a localStorage list, so apps
// removed through the tool — or outside it — kept reappearing on every launch.
// This enumerates the live Uninstall hives plus the live AppX package set so
// the list can be reconciled against what is actually on the machine.
// ---------------------------------------------------------------------------
inline std::wstring AuditEsc(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t c : s) {
        if (c == L'\"') out += L"\\\"";
        else if (c == L'\\') out += L"\\\\";
        else if (c == L'\n') out += L"\\n";
        else if (c == L'\r') out += L"\\r";
        else if (c == L'\t') out += L"\\t";
        else if (c < 32) { /* drop */ }
        else out += c;
    }
    return out;
}

struct Win32AppEntry {
    std::wstring name;
    std::wstring publisher;
    std::wstring version;
    std::wstring uninstall;
};

inline void CollectWin32Apps(std::vector<Win32AppEntry>& out) {
    struct Root { HKEY h; const wchar_t* sub; };
    const Root roots[] = {
        { HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall" },
        { HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall" },
        { HKEY_CURRENT_USER,  L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall" }
    };

    auto readSz = [](HKEY h, const wchar_t* name, std::wstring& out) -> bool {
        wchar_t buf[1024] = { 0 };
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExW(h, name, nullptr, &type, (LPBYTE)buf, &sz) != ERROR_SUCCESS) return false;
        if (type != REG_SZ && type != REG_EXPAND_SZ) return false;
        out = buf;
        return !out.empty();
    };

    for (const auto& r : roots) {
        HKEY hRoot = nullptr;
        if (RegOpenKeyExW(r.h, r.sub, 0, KEY_READ, &hRoot) != ERROR_SUCCESS) continue;

        wchar_t subName[256];
        DWORD subLen = 256;
        DWORD idx = 0;
        while (RegEnumKeyExW(hRoot, idx++, subName, &subLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
            HKEY hSub = nullptr;
            if (RegOpenKeyExW(hRoot, subName, 0, KEY_READ, &hSub) == ERROR_SUCCESS) {
                Win32AppEntry e;
                bool hasName = readSz(hSub, L"DisplayName", e.name);
                readSz(hSub, L"Publisher", e.publisher);
                readSz(hSub, L"DisplayVersion", e.version);
                readSz(hSub, L"UninstallString", e.uninstall);
                if (e.uninstall.empty()) readSz(hSub, L"QuietUninstallString", e.uninstall);

                // Only surface entries a user could actually uninstall — this
                // keeps runtime libraries and component patches out of the vault.
                DWORD systemComponent = 0;
                DWORD sz = sizeof(systemComponent);
                RegQueryValueExW(hSub, L"SystemComponent", nullptr, nullptr, (LPBYTE)&systemComponent, &sz);

                if (hasName && systemComponent == 0 && !e.uninstall.empty()) {
                    out.push_back(e);
                }
                RegCloseKey(hSub);
            }
            subLen = 256;
        }
        RegCloseKey(hRoot);
    }
}

// AppX packages come from PowerShell; the result is written to a temp file so
// the pipe-quoting and output-encoding problems of a redirected pipe are moot.
inline std::vector<std::wstring> QueryAppxPackageKeys() {
    std::vector<std::wstring> keys;
    wchar_t tmpDir[MAX_PATH] = { 0 };
    if (!GetTempPathW(MAX_PATH, tmpDir)) return keys;
    std::wstring out = std::wstring(tmpDir) + L"vortex_appx_list.txt";
    DeleteFileW(out.c_str());

    std::wstring cmd =
        L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "
        L"\"Get-AppxPackage | ForEach-Object { $_.Name + '|' + $_.PublisherId } | "
        L"Sort-Object -Unique | Set-Content -Encoding UTF8 -Path '" + out + L"'\"";

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    std::wstring mutableCmd = cmd;
    if (CreateProcessW(nullptr, &mutableCmd[0], nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 30000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }

    HANDLE h = CreateFileW(out.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return keys;

    DWORD size = GetFileSize(h, nullptr);
    if (size != INVALID_FILE_SIZE && size > 0 && size < 8 * 1024 * 1024) {
        std::string raw(size, '\0');
        DWORD got = 0;
        if (ReadFile(h, &raw[0], size, &got, nullptr)) {
            raw.resize(got);
            // Strip a UTF-8 BOM if PowerShell wrote one.
            if (raw.size() >= 3 && (unsigned char)raw[0] == 0xEF &&
                (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
                raw.erase(0, 3);
            }
            size_t pos = 0;
            while (pos < raw.size()) {
                size_t eol = raw.find_first_of("\r\n", pos);
                std::string line = raw.substr(pos, (eol == std::string::npos ? raw.size() : eol) - pos);
                if (!line.empty() && line.find('|') != std::string::npos) {
                    keys.emplace_back(line.begin(), line.end());
                }
                if (eol == std::string::npos) break;
                pos = raw.find_first_not_of("\r\n", eol);
                if (pos == std::string::npos) break;
            }
        }
    }
    CloseHandle(h);
    DeleteFileW(out.c_str());
    return keys;
}

inline std::wstring ScanInstalledAppsJson() {
    std::vector<Win32AppEntry> win32;
    CollectWin32Apps(win32);
    std::vector<std::wstring> appx = QueryAppxPackageKeys();

    std::wstringstream ss;
    ss << L"{\"event\":\"installed_apps_result\",\"win32\":[";
    for (size_t i = 0; i < win32.size(); ++i) {
        if (i) ss << L",";
        ss << L"{\"n\":\"" << AuditEsc(win32[i].name)
           << L"\",\"p\":\"" << AuditEsc(win32[i].publisher)
           << L"\",\"v\":\"" << AuditEsc(win32[i].version)
           << L"\",\"u\":\"" << AuditEsc(win32[i].uninstall) << L"\"}";
    }
    ss << L"],\"appx\":[";
    for (size_t i = 0; i < appx.size(); ++i) {
        if (i) ss << L",";
        ss << L"\"" << AuditEsc(appx[i]) << L"\"";
    }
    ss << L"]}";
    return ss.str();
}

inline std::string TrimAuditAscii(const std::string& s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

inline float QueryCurrentTimerMs() {
    float timerMs = 0.500f;
    typedef LONG(NTAPI* pfnNtQueryTimerResolution)(PULONG MinimumResolution, PULONG MaximumResolution, PULONG CurrentResolution);
    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (hNtdll) {
        pfnNtQueryTimerResolution qtr = (pfnNtQueryTimerResolution)GetProcAddress(hNtdll, "NtQueryTimerResolution");
        if (qtr) {
            ULONG minR = 0, maxR = 0, curR = 0;
            if (qtr(&minR, &maxR, &curR) == 0 && curR > 0) {
                timerMs = curR / 10000.0f;
            }
        }
    }
    return timerMs;
}

inline void QueryCpuTopology(int& outPhysicalCores, int& outLogicalThreads) {
    DWORD len = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
    int phys = 0, logical = 0;
    if (len > 0) {
        std::vector<BYTE> buf(len);
        if (GetLogicalProcessorInformationEx(RelationProcessorCore,
                reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data()), &len)) {
            DWORD off = 0;
            while (off < len) {
                auto* info = reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.data() + off);
                if (info->Size == 0) break;
                if (info->Relationship == RelationProcessorCore) {
                    phys++;
                    for (WORD g = 0; g < info->Processor.GroupCount; ++g) {
                        KAFFINITY mask = info->Processor.GroupMask[g].Mask;
                        while (mask) {
                            logical += (mask & 1) ? 1 : 0;
                            mask >>= 1;
                        }
                    }
                }
                off += info->Size;
            }
        }
    }
    if (phys <= 0 || logical <= 0) {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        phys = static_cast<int>(si.dwNumberOfProcessors);
        logical = static_cast<int>(si.dwNumberOfProcessors);
    }
    outPhysicalCores = phys;
    outLogicalThreads = logical;
}

inline void QuerySmbiosMemory(int& outInstalledGb, std::string& outType, int& outSpeedMhz) {
    outInstalledGb = 0;
    outType.clear();
    outSpeedMhz = 0;

    DWORD smLen = GetSystemFirmwareTable('RSMB', 0, nullptr, 0);
    if (smLen <= 8) return;
    std::vector<BYTE> buf(smLen);
    if (GetSystemFirmwareTable('RSMB', 0, buf.data(), smLen) != smLen) return;

    const BYTE* raw = buf.data();
    DWORD tableLen = *reinterpret_cast<const DWORD*>(raw + 4);
    const BYTE* p = raw + 8;
    const BYTE* end = (8 + tableLen <= smLen) ? (raw + 8 + tableLen) : (raw + smLen);

    DWORD totalMb = 0;
    while (p + 4 <= end) {
        BYTE recType = p[0];
        BYTE recLen = p[1];
        if (recLen < 4 || p + recLen > end) break;

        if (recType == 17 && recLen >= 0x17) {
            WORD sizeField = *reinterpret_cast<const WORD*>(p + 0x0C);
            if (sizeField != 0 && sizeField != 0xFFFF) {
                DWORD dimmMb = 0;
                if (sizeField == 0x7FFF && recLen >= 0x20) {
                    dimmMb = (*reinterpret_cast<const DWORD*>(p + 0x1C)) & 0x7FFFFFFFU;
                } else if (sizeField & 0x8000) {
                    dimmMb = (sizeField & 0x7FFF) / 1024U;
                } else {
                    dimmMb = sizeField;
                }
                totalMb += dimmMb;

                BYTE memType = p[0x12];
                if (outType.empty()) {
                    switch (memType) {
                        case 0x12: outType = "DDR"; break;
                        case 0x13: outType = "DDR2"; break;
                        case 0x18: outType = "DDR3"; break;
                        case 0x1A: outType = "DDR4"; break;
                        case 0x1E: outType = "LPDDR4"; break;
                        case 0x22: outType = "DDR5"; break;
                        case 0x23: outType = "LPDDR5"; break;
                        default: break;
                    }
                }
                WORD speed = *reinterpret_cast<const WORD*>(p + 0x15);
                WORD confSpeed = (recLen >= 0x22) ? *reinterpret_cast<const WORD*>(p + 0x20) : 0;
                int chosenSpeed = (confSpeed > 0 && confSpeed != 0xFFFF) ? confSpeed
                                  : ((speed > 0 && speed != 0xFFFF) ? speed : 0);
                if (chosenSpeed > outSpeedMhz) outSpeedMhz = chosenSpeed;
            }
        }

        const BYTE* next = p + recLen;
        while (next + 1 < end && !(next[0] == 0 && next[1] == 0)) next++;
        next += 2;
        p = next;
        if (recType == 127) break;
    }

    if (totalMb > 0) {
        outInstalledGb = static_cast<int>((totalMb + 512) / 1024);
    }
}

inline void QueryDxgiGpu(std::string& outPrimaryName, std::string& outPrimaryVendor,
                         int& outPrimaryVramMb, std::string& outSecondaryName) {
    outPrimaryName.clear();
    outPrimaryVendor.clear();
    outPrimaryVramMb = 0;
    outSecondaryName.clear();

    HMODULE hDxgi = LoadLibraryW(L"dxgi.dll");
    if (hDxgi) {
        typedef HRESULT(WINAPI* pfnCreateDXGIFactory1)(REFIID, void**);
        auto fnCreate = reinterpret_cast<pfnCreateDXGIFactory1>(GetProcAddress(hDxgi, "CreateDXGIFactory1"));
        if (fnCreate) {
            IDXGIFactory1* pFac = nullptr;
            if (SUCCEEDED(fnCreate(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&pFac))) && pFac) {
                struct GpuCand {
                    std::string name;
                    std::string vendor;
                    int vramMb;
                    long long score;
                };
                std::vector<GpuCand> cands;
                IDXGIAdapter1* pAd = nullptr;
                for (UINT i = 0; pFac->EnumAdapters1(i, &pAd) != DXGI_ERROR_NOT_FOUND; ++i) {
                    DXGI_ADAPTER_DESC1 desc = {};
                    if (SUCCEEDED(pAd->GetDesc1(&desc))) {
                        bool isSoft = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 || desc.VendorId == 0x1414;
                        if (!isSoft) {
                            char gbuf[256] = { 0 };
                            WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, gbuf, sizeof(gbuf), nullptr, nullptr);
                            std::string name = TrimAuditAscii(gbuf);
                            int vramMb = static_cast<int>(desc.DedicatedVideoMemory / (1024ULL * 1024ULL));
                            std::string vend = "Discrete GPU";
                            long long bonus = 0;
                            if (desc.VendorId == 0x10DE) { vend = "NVIDIA"; bonus = 100000; }
                            else if (desc.VendorId == 0x1002) { vend = "AMD"; bonus = 80000; }
                            else if (desc.VendorId == 0x8086) { vend = "Intel"; bonus = (vramMb >= 1024) ? 50000 : 1000; }
                            cands.push_back({ name, vend, vramMb, bonus + vramMb });
                        }
                    }
                    pAd->Release();
                }
                pFac->Release();

                if (!cands.empty()) {
                    std::stable_sort(cands.begin(), cands.end(), [](const GpuCand& a, const GpuCand& b) {
                        return a.score > b.score;
                    });
                    outPrimaryName = cands[0].name;
                    outPrimaryVendor = cands[0].vendor;
                    outPrimaryVramMb = cands[0].vramMb;
                    for (size_t i = 1; i < cands.size(); ++i) {
                        if (cands[i].name != outPrimaryName && !cands[i].name.empty()) {
                            outSecondaryName = cands[i].name;
                            break;
                        }
                    }
                }
            }
        }
        FreeLibrary(hDxgi);
    }

    if (outPrimaryName.empty()) {
        DISPLAY_DEVICEW dd = { sizeof(dd) };
        for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dd, 0); ++i) {
            if (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) {
                char gbuf[256] = { 0 };
                WideCharToMultiByte(CP_UTF8, 0, dd.DeviceString, -1, gbuf, sizeof(gbuf), nullptr, nullptr);
                outPrimaryName = TrimAuditAscii(gbuf);
                break;
            }
        }
        if (outPrimaryName.empty()) outPrimaryName = "DirectX 12 GPU";
        std::string lowerGpu = outPrimaryName;
        for (char& c : lowerGpu) c = (char)tolower((unsigned char)c);
        if (lowerGpu.find("nvidia") != std::string::npos || lowerGpu.find("geforce") != std::string::npos || lowerGpu.find("rtx") != std::string::npos || lowerGpu.find("gtx") != std::string::npos) {
            outPrimaryVendor = "NVIDIA";
        } else if (lowerGpu.find("amd") != std::string::npos || lowerGpu.find("radeon") != std::string::npos) {
            outPrimaryVendor = "AMD";
        } else if (lowerGpu.find("intel") != std::string::npos || lowerGpu.find("arc") != std::string::npos || lowerGpu.find("iris") != std::string::npos || lowerGpu.find("uhd") != std::string::npos) {
            outPrimaryVendor = "Intel";
        } else {
            outPrimaryVendor = "GPU";
        }
    }
}

inline void QuerySystemDriveDetails(DriveAudit& d) {
    ULARGE_INTEGER freeBytes = {}, totalBytes = {}, totalFree = {};
    if (GetDiskFreeSpaceExW(L"C:\\", &freeBytes, &totalBytes, &totalFree)) {
        d.totalGb = static_cast<int>(totalBytes.QuadPart / (1024ULL * 1024ULL * 1024ULL));
        d.freeGb = static_cast<int>(freeBytes.QuadPart / (1024ULL * 1024ULL * 1024ULL));
        d.usedGb = (d.totalGb > d.freeGb) ? (d.totalGb - d.freeGb) : 0;
        d.usedPercent = (d.totalGb > 0) ? static_cast<int>((d.usedGb * 100) / d.totalGb) : 0;
    }

    d.model.clear();
    d.busType = "Storage";
    d.mediaType = "Drive";
    d.trimEnabled = true;

    HKEY hFs = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\FileSystem", 0, KEY_READ, &hFs) == ERROR_SUCCESS) {
        DWORD disableTrim = 0;
        DWORD sz = sizeof(disableTrim);
        if (RegQueryValueExW(hFs, L"DisableDeleteNotification", nullptr, nullptr, (LPBYTE)&disableTrim, &sz) == ERROR_SUCCESS) {
            d.trimEnabled = (disableTrim == 0);
        }
        RegCloseKey(hFs);
    }

    HANDLE hVol = CreateFileW(L"\\\\.\\C:", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hVol != INVALID_HANDLE_VALUE) {
        BYTE extBuf[512] = { 0 };
        DWORD ret = 0;
        if (DeviceIoControl(hVol, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0, extBuf, sizeof(extBuf), &ret, nullptr)) {
            auto* ext = reinterpret_cast<VOLUME_DISK_EXTENTS*>(extBuf);
            if (ext->NumberOfDiskExtents > 0) {
                wchar_t pdPath[64] = { 0 };
                swprintf_s(pdPath, L"\\\\.\\PhysicalDrive%u", ext->Extents[0].DiskNumber);
                HANDLE hPd = CreateFileW(pdPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
                if (hPd != INVALID_HANDLE_VALUE) {
                    STORAGE_PROPERTY_QUERY q = { StorageDeviceProperty, PropertyStandardQuery };
                    BYTE descBuf[2048] = { 0 };
                    if (DeviceIoControl(hPd, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), descBuf, sizeof(descBuf), &ret, nullptr)) {
                        auto* sd = reinterpret_cast<STORAGE_DEVICE_DESCRIPTOR*>(descBuf);
                        std::string vend = (sd->VendorIdOffset && sd->VendorIdOffset < ret)
                            ? TrimAuditAscii(reinterpret_cast<const char*>(descBuf + sd->VendorIdOffset)) : "";
                        std::string prod = (sd->ProductIdOffset && sd->ProductIdOffset < ret)
                            ? TrimAuditAscii(reinterpret_cast<const char*>(descBuf + sd->ProductIdOffset)) : "";
                        if (!vend.empty() && !prod.empty()) {
                            std::string lp = prod, lv = vend;
                            for (char& c : lp) c = (char)tolower((unsigned char)c);
                            for (char& c : lv) c = (char)tolower((unsigned char)c);
                            d.model = (lp.find(lv) == 0) ? prod : (vend + " " + prod);
                        } else {
                            d.model = !prod.empty() ? prod : vend;
                        }
                        switch (sd->BusType) {
                            case BusTypeNvme: d.busType = "NVMe"; d.mediaType = "SSD"; break;
                            case BusTypeSata: d.busType = "SATA"; break;
                            case BusTypeUsb:  d.busType = "USB"; break;
                            case BusTypeRAID: d.busType = "RAID"; break;
                            case BusTypeSas:  d.busType = "SAS"; break;
                            case BusTypeScsi: d.busType = "SCSI"; break;
                            default: break;
                        }
                    }

                    STORAGE_PROPERTY_QUERY sq = { StorageDeviceSeekPenaltyProperty, PropertyStandardQuery };
                    DEVICE_SEEK_PENALTY_DESCRIPTOR sp = {};
                    if (DeviceIoControl(hPd, IOCTL_STORAGE_QUERY_PROPERTY, &sq, sizeof(sq), &sp, sizeof(sp), &ret, nullptr)) {
                        d.mediaType = sp.IncursSeekPenalty ? "HDD" : "SSD";
                    }
                    CloseHandle(hPd);
                }
            }
        }
        CloseHandle(hVol);
    }

    if (d.model.empty()) d.model = "System Drive (C:)";
}

inline std::string QueryActivePowerPlanLabel() {
    HKEY hSchemes = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power\\User\\PowerSchemes", 0, KEY_READ, &hSchemes) == ERROR_SUCCESS) {
        WCHAR guidBuf[128] = { 0 };
        DWORD sz = sizeof(guidBuf);
        if (RegQueryValueExW(hSchemes, L"ActivePowerScheme", nullptr, nullptr, (LPBYTE)guidBuf, &sz) == ERROR_SUCCESS) {
            std::wstring guid(guidBuf);
            for (auto& c : guid) c = (wchar_t)towlower(c);

            HKEY hSub = nullptr;
            if (RegOpenKeyExW(hSchemes, guidBuf, 0, KEY_READ, &hSub) == ERROR_SUCCESS) {
                WCHAR fnBuf[512] = { 0 };
                DWORD fnSz = sizeof(fnBuf);
                if (RegQueryValueExW(hSub, L"FriendlyName", nullptr, nullptr, (LPBYTE)fnBuf, &fnSz) == ERROR_SUCCESS) {
                    char utf8[512] = { 0 };
                    WideCharToMultiByte(CP_UTF8, 0, fnBuf, -1, utf8, sizeof(utf8), nullptr, nullptr);
                    std::string fn(utf8);
                    size_t comma = fn.rfind(',');
                    if (comma != std::string::npos && fn[0] == '@') fn = fn.substr(comma + 1);
                    fn = TrimAuditAscii(fn);
                    std::string low = fn;
                    for (char& c : low) c = (char)tolower((unsigned char)c);
                    RegCloseKey(hSub);
                    RegCloseKey(hSchemes);
                    if (low.find("ultimate") != std::string::npos) return "Ultimate";
                    if (low.find("high performance") != std::string::npos) return "High Perf";
                    if (low.find("balanced") != std::string::npos) return "Balanced";
                    if (low.find("power saver") != std::string::npos) return "Saver";
                    if (!fn.empty()) return fn;
                } else {
                    RegCloseKey(hSub);
                }
            }

            RegCloseKey(hSchemes);
            if (guid == L"e9a42b02-d5df-448d-aa00-03f14749eb61") return "Ultimate";
            if (guid == L"8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c") return "High Perf";
            if (guid == L"381b4222-f694-41f0-9685-ff5bb260df2e") return "Balanced";
            if (guid == L"a1841308-3541-4fab-bc81-f71556f20b4a") return "Saver";
        } else {
            RegCloseKey(hSchemes);
        }
    }
    return "Balanced";
}

inline SystemAuditResult PerformSystemAudit(DWORD emuPid) {
    SystemAuditResult res;
    res.isAdmin = IsRunningAsAdmin();
    res.emuPid = emuPid;
    res.emuRunning = (emuPid != 0);
    res.timerMs = QueryCurrentTimerMs();

    // Detect Form Factor: Laptop vs Desktop (PC)
    SYSTEM_POWER_STATUS sps = { 0 };
    if (GetSystemPowerStatus(&sps)) {
        res.acPluggedIn = (sps.ACLineStatus == 1);
        res.batteryPercent = (sps.BatteryLifePercent <= 100) ? static_cast<int>(sps.BatteryLifePercent) : 100;
        // BatteryFlag 128 = No system battery, 255 = Unknown
        if ((sps.BatteryFlag & 128) == 0 && sps.BatteryFlag != 255) {
            res.isLaptop = true;
            res.formFactor = "Laptop";
        } else {
            res.isLaptop = false;
            res.formFactor = "Desktop";
        }
    }

    // 1. CPU Name, Physical Cores, Logical Threads & Clock
    QueryCpuTopology(res.coreCount, res.threadCount);

    // Query CPU Instruction Sets (AVX2, FMA3, SSE4.2)
    int cpuInfo[4] = { 0 };
    __cpuid(cpuInfo, 1);
    std::string instrs = "x64";
    if (cpuInfo[2] & (1 << 19)) instrs += ", SSE4.1";
    if (cpuInfo[2] & (1 << 20)) instrs += ", SSE4.2";
    if (cpuInfo[2] & (1 << 12)) instrs += ", FMA3";
    if (cpuInfo[2] & (1 << 28)) instrs += ", AVX";
    __cpuidex(cpuInfo, 7, 0);
    if (cpuInfo[1] & (1 << 5)) instrs += ", AVX2";
    if (cpuInfo[1] & (1 << 16)) instrs += ", AVX-512";
    res.cpuInstructions = instrs;

    HKEY hCpu;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hCpu) == ERROR_SUCCESS) {
        DWORD mhz = 0;
        DWORD szMhz = sizeof(mhz);
        if (RegQueryValueExW(hCpu, L"~MHz", nullptr, nullptr, (LPBYTE)&mhz, &szMhz) == ERROR_SUCCESS) {
            res.cpuMhz = static_cast<int>(mhz);
        }
        WCHAR buf[256] = { 0 };
        DWORD sz = sizeof(buf);
        if (RegQueryValueExW(hCpu, L"ProcessorNameString", nullptr, nullptr, (LPBYTE)buf, &sz) == ERROR_SUCCESS) {
            char cbuf[256] = { 0 };
            WideCharToMultiByte(CP_UTF8, 0, buf, -1, cbuf, sizeof(cbuf), nullptr, nullptr);
            res.cpuName = TrimAuditAscii(cbuf);
        }
        RegCloseKey(hCpu);
    }
    if (res.cpuName.empty()) res.cpuName = "x64 Processor";

    // 2. Motherboard, System Model & BIOS Registry
    HKEY hBios;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", 0, KEY_READ, &hBios) == ERROR_SUCCESS) {
        auto queryReg = [&](const wchar_t* valName) -> std::string {
            WCHAR b[256] = { 0 };
            DWORD bSz = sizeof(b);
            if (RegQueryValueExW(hBios, valName, nullptr, nullptr, (LPBYTE)b, &bSz) == ERROR_SUCCESS) {
                char cb[256] = { 0 };
                WideCharToMultiByte(CP_UTF8, 0, b, -1, cb, sizeof(cb), nullptr, nullptr);
                return TrimAuditAscii(cb);
            }
            return "";
        };
        res.moboManufacturer = queryReg(L"BaseBoardManufacturer");
        res.moboProduct = queryReg(L"BaseBoardProduct");
        res.biosVersion = queryReg(L"BIOSVersion");
        res.sysManufacturer = queryReg(L"SystemManufacturer");
        res.sysProductName = queryReg(L"SystemProductName");
        RegCloseKey(hBios);
    }
    if (res.biosVersion.empty()) res.biosVersion = "UEFI";

    DWORD sbVal = 0, sbSz = sizeof(sbVal);
    HKEY hSb = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State", 0, KEY_READ, &hSb) == ERROR_SUCCESS) {
        if (RegQueryValueExW(hSb, L"UEFISecureBootEnabled", nullptr, nullptr, (LPBYTE)&sbVal, &sbSz) == ERROR_SUCCESS) {
            res.secureBootEnabled = (sbVal == 1);
        }
        RegCloseKey(hSb);
    }
    res.powerPlan = QueryActivePowerPlanLabel();

    // 3. Display Settings & Resolution
    DEVMODEW dm = { sizeof(dm) };
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm)) {
        res.displayWidth = static_cast<int>(dm.dmPelsWidth);
        res.displayHeight = static_cast<int>(dm.dmPelsHeight);
        res.refreshRate = static_cast<int>(dm.dmDisplayFrequency);
    }

    // 4. RAM (Live OS Capacity + SMBIOS Type/Speed)
    QuerySmbiosMemory(res.ramInstalledGb, res.ramType, res.ramSpeedMhz);
    MEMORYSTATUSEX mem = { sizeof(mem) };
    if (GlobalMemoryStatusEx(&mem)) {
        res.ramExactTotalGb = static_cast<double>(mem.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0);
        double exactAvailGb = static_cast<double>(mem.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0);
        res.ramExactUsedGb = (res.ramExactTotalGb > exactAvailGb) ? (res.ramExactTotalGb - exactAvailGb) : 0.0;
        res.ramTotalGb = static_cast<int>((mem.ullTotalPhys + (1024ULL * 1024ULL * 512ULL)) / (1024ULL * 1024ULL * 1024ULL));
        res.ramAvailGb = static_cast<int>(mem.ullAvailPhys / (1024ULL * 1024ULL * 1024ULL));
        res.ramUsagePercent = static_cast<int>(mem.dwMemoryLoad);
    }

    // 5. GPU Display Adapters via DXGI (prefers discrete GPU, falls back to primary adapter)
    QueryDxgiGpu(res.gpuName, res.gpuVendor, res.gpuVramMb, res.gpuSecondary);

    // 4. OS Version
    HKEY hOs;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ, &hOs) == ERROR_SUCCESS) {
        WCHAR pName[128] = { 0 };
        WCHAR bNum[64] = { 0 };
        DWORD sz = sizeof(pName);
        RegQueryValueExW(hOs, L"ProductName", nullptr, nullptr, (LPBYTE)pName, &sz);
        sz = sizeof(bNum);
        RegQueryValueExW(hOs, L"CurrentBuild", nullptr, nullptr, (LPBYTE)bNum, &sz);
        char cName[128] = { 0 };
        char cBuild[64] = { 0 };
        WideCharToMultiByte(CP_UTF8, 0, pName, -1, cName, sizeof(cName), nullptr, nullptr);
        WideCharToMultiByte(CP_UTF8, 0, bNum, -1, cBuild, sizeof(cBuild), nullptr, nullptr);
        res.osName = std::string(cName) + " (Build " + cBuild + ")";
        RegCloseKey(hOs);
    }
    if (res.osName.empty()) res.osName = "Windows 11 / 10 64-bit";

    WCHAR uBuf[256] = { 0 };
    DWORD uLen = 256;
    if (!GetUserNameW(uBuf, &uLen)) {
        GetEnvironmentVariableW(L"USERNAME", uBuf, 256);
    }
    char cUser[256] = { 0 };
    WideCharToMultiByte(CP_UTF8, 0, uBuf, -1, cUser, sizeof(cUser), nullptr, nullptr);
    res.userName = cUser;

    // 5. GameDVR Registry status
    HKEY hGame;
    res.gameDvrDisabled = true;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"System\\GameConfigStore", 0, KEY_READ, &hGame) == ERROR_SUCCESS) {
        DWORD dvrVal = 1;
        DWORD sz = sizeof(dvrVal);
        if (RegQueryValueExW(hGame, L"GameDVR_Enabled", nullptr, nullptr, (LPBYTE)&dvrVal, &sz) == ERROR_SUCCESS) {
            res.gameDvrDisabled = (dvrVal == 0);
        }
        RegCloseKey(hGame);
    }

    // 6. Query Windows SCM Services (Including Security, Defender & Latency Services)
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    std::vector<std::pair<std::wstring, std::pair<std::string, std::string>>> checkList = {
        { L"WinDefend", { "WinDefend", "Microsoft Defender Antivirus Service" } },
        { L"SecurityHealthService", { "SecurityHealthService", "Windows Security Health Service" } },
        { L"MpsSvc", { "MpsSvc", "Windows Defender Firewall" } },
        { L"wscsvc", { "wscsvc", "Windows Security Center Service" } },
        { L"DiagTrack", { "DiagTrack", "Connected User Experiences & Telemetry" } },
        { L"SysMain", { "SysMain", "SysMain / SuperFetch Background Memory" } },
        { L"WSearch", { "WSearch", "Windows Search Indexer" } },
        { L"XblAuthManager", { "XblAuthManager", "Xbox Live Auth Manager" } },
        { L"WerSvc", { "WerSvc", "Windows Error Reporting Service" } },
        { L"DPS", { "DPS", "Diagnostic Policy Service" } },
        { L"Spooler", { "Spooler", "Print Spooler Background Engine" } },
        { L"MapsBroker", { "MapsBroker", "Downloaded Maps Manager" } }
    };

    for (const auto& item : checkList) {
        bool isRunning = false;
        if (scm) {
            SC_HANDLE svc = OpenServiceW(scm, item.first.c_str(), SERVICE_QUERY_STATUS);
            if (svc) {
                SERVICE_STATUS ss;
                if (QueryServiceStatus(svc, &ss)) {
                    isRunning = (ss.dwCurrentState == SERVICE_RUNNING);
                }
                CloseServiceHandle(svc);
            }
        }
        res.services.push_back({ item.second.first, item.second.second, isRunning });
    }
    if (scm) CloseServiceHandle(scm);

    for (const auto& s : res.services) {
        if (s.name == "WinDefend") res.winDefendRunning = s.isRunning;
        if (s.name == "SecurityHealthService") res.secHealthRunning = s.isRunning;
        if (s.name == "MpsSvc") res.firewallRunning = s.isRunning;
    }

    // 6b. Query Real-Time Shell & Tweak States
    auto readDwordAudit = [](HKEY root, const wchar_t* sub, const wchar_t* val, DWORD def) -> DWORD {
        HKEY h;
        DWORD r = def;
        if (RegOpenKeyExW(root, sub, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            DWORD sz = sizeof(r);
            RegQueryValueExW(h, val, nullptr, nullptr, (LPBYTE)&r, &sz);
            RegCloseKey(h);
        }
        return r;
    };
    auto keyExistsAudit = [](HKEY root, const wchar_t* sub) -> bool {
        HKEY h;
        if (RegOpenKeyExW(root, sub, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            RegCloseKey(h);
            return true;
        }
        return false;
    };

    res.classicMenuEnabled = keyExistsAudit(HKEY_CURRENT_USER, L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32");
    res.fileExtShown = (readDwordAudit(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"HideFileExt", 1) == 0);
    res.hiddenFilesShown = (readDwordAudit(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Hidden", 2) == 1);
    res.compactView = (readDwordAudit(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"UseCompactMode", 0) == 1);
    res.telemetryDisabled = (readDwordAudit(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", 1) == 0);
    res.advertisingDisabled = (readDwordAudit(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled", 1) == 0);
    res.webSearchDisabled = (readDwordAudit(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Search", L"BingSearchEnabled", 1) == 0);

    DWORD rtDword = readDwordAudit(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows Defender\\Real-Time Protection", L"DisableRealtimeMonitoring", 0);
    res.realtimeProtectionEnabled = (rtDword == 0 && res.winDefendRunning);
    res.uacEnabled = (readDwordAudit(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", L"EnableLUA", 1) == 1);
    res.remoteAssistDisabled = (readDwordAudit(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Remote Assistance", L"fAllowToGetHelp", 1) == 0);
    res.workplaceJoinBlocked = (readDwordAudit(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\WorkplaceJoin", L"BlockWorkplaceJoin", 0) == 1);
    res.driverGuardEnabled = (readDwordAudit(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DriverSearching", L"DontSearchWindowsUpdate", 0) == 1);
    res.gameModeEnabled = (readDwordAudit(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AllowAutoGameMode", 1) == 1);

    // 7. Drive Storage C: & Physical Disk Model
    QuerySystemDriveDetails(res.drive);

    // 8. Installed Games Detection
    res.games = DetectInstalledGames();

    return res;
}

inline std::wstring GetQuickTelemetryJson() {
    static ULONGLONG prevIdleTime = 0;
    static ULONGLONG prevKernelTime = 0;
    static ULONGLONG prevUserTime = 0;

    FILETIME idleTime, kernelTime, userTime;
    int cpuUsage = 14;
    if (GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        ULARGE_INTEGER uIdle, uKernel, uUser;
        uIdle.LowPart = idleTime.dwLowDateTime; uIdle.HighPart = idleTime.dwHighDateTime;
        uKernel.LowPart = kernelTime.dwLowDateTime; uKernel.HighPart = kernelTime.dwHighDateTime;
        uUser.LowPart = userTime.dwLowDateTime; uUser.HighPart = userTime.dwHighDateTime;

        if (prevIdleTime != 0) {
            ULONGLONG idleDiff = uIdle.QuadPart - prevIdleTime;
            ULONGLONG kernelDiff = uKernel.QuadPart - prevKernelTime;
            ULONGLONG userDiff = uUser.QuadPart - prevUserTime;
            ULONGLONG totalDiff = kernelDiff + userDiff;
            if (totalDiff > 0) {
                cpuUsage = static_cast<int>(((totalDiff - idleDiff) * 100) / totalDiff);
                if (cpuUsage < 0) cpuUsage = 0;
                if (cpuUsage > 100) cpuUsage = 100;
            }
        }
        prevIdleTime = uIdle.QuadPart;
        prevKernelTime = uKernel.QuadPart;
        prevUserTime = uUser.QuadPart;
    }

    MEMORYSTATUSEX mem = { sizeof(mem) };
    float ramUsedGb = 0.0f;
    float ramTotalGb = 0.0f;
    int ramPercent = 0;
    if (GlobalMemoryStatusEx(&mem)) {
        ramTotalGb = static_cast<float>(mem.ullTotalPhys) / (1024.0f * 1024.0f * 1024.0f);
        float ramAvailGb = static_cast<float>(mem.ullAvailPhys) / (1024.0f * 1024.0f * 1024.0f);
        ramUsedGb = ramTotalGb - ramAvailGb;
        ramPercent = static_cast<int>(mem.dwMemoryLoad);
    }

    float timerMs = QueryCurrentTimerMs();

    std::wstringstream ss;
    WCHAR uBuf[256] = { 0 };
    DWORD uLen = 256;
    if (!GetUserNameW(uBuf, &uLen)) {
        GetEnvironmentVariableW(L"USERNAME", uBuf, 256);
    }
    ss << L"{\"event\":\"telemetry_update\",";
    ss << L"\"userName\":\"" << uBuf << L"\",";
    ss << L"\"cpu\":" << cpuUsage << L",";
    ss << L"\"ramPercent\":" << ramPercent << L",";
    ss << std::fixed << std::setprecision(1);
    ss << L"\"ramUsedGb\":" << ramUsedGb << L",";
    ss << L"\"ramTotalGb\":" << ramTotalGb << L",";
    ss << std::setprecision(3);
    ss << L"\"timerMs\":" << timerMs << L"}";
    return ss.str();
}

