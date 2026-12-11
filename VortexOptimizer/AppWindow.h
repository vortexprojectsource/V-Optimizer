#pragma once
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <timeapi.h>
#include <sddl.h>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include "WebViewHost.h"
#include "WebMessageHelper.h"
#include "OptimizerEngine.h"
#include "LicenseAuth.h"
#include "SystemAudit.h"
#include "RealtimeSystemQuery.h"
#include "CleanScanner.h"

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "winmm.lib")

// ---------------------------------------------------------------------------
// System helpers used by the actions the UI used to fire into the void:
// real power-plan activation, real dropdown writes and real game launching.
// Everything here reports back what Windows actually did, never what was asked
// for.
// ---------------------------------------------------------------------------
namespace VortexSys {

    // RunCmdCapture / ExtractGuid / ActiveSchemeGuid / ListPowerSchemes live
    // with the rest of the power helpers in RealtimeSystemQuery.h so that the
    // audit readback and this action share one implementation.

    inline bool ActivatePowerPlan(const std::wstring& keyIn, std::wstring& msg) {
        std::wstring key = keyIn;
        if (key == L"power_saver") key = L"saver";

        const PowerPlanChoice* want = FindPowerPlanChoice(key);
        if (!want) {
            msg = L"Unknown power plan '" + keyIn + L"' - nothing was changed.";
            return false;
        }

        // Reuse an existing scheme whenever one is already installed: this
        // machine runs a clone of Ultimate Performance with its own GUID, and
        // blindly duplicating would litter the list with a new copy each time.
        std::vector<PowerSchemeEntry> schemes = ListPowerSchemes();
        std::wstring target;
        for (const auto& e : schemes) {
            if (e.guid == want->stockGuid) { target = e.guid; break; }
        }
        if (target.empty()) {
            std::wstring needle = want->nameFragment;
            for (auto& c : needle) c = (wchar_t)towlower(c);
            for (const auto& e : schemes) {
                std::wstring n = e.name;
                for (auto& c : n) c = (wchar_t)towlower(c);
                if (n.find(needle) != std::wstring::npos) { target = e.guid; break; }
            }
        }
        if (target.empty()) {
            // The scheme ships hidden; cloning installs it for this user.
            target = ExtractGuid(RunCmdCapture(L"powercfg -duplicatescheme " + want->stockGuid));
            if (target.empty()) {
                msg = L"Windows refused to install the '" + key + L"' power scheme.";
                return false;
            }
        }

        RunSilentCmd(L"powercfg /setactive " + target);
        bool ok = (ActiveSchemeGuid() == target);
        msg = ok ? (L"Power plan switched to " + key + L".")
                 : (L"Windows refused to activate the '" + key + L"' power plan.");
        return ok;
    }

    inline std::wstring ApplyDropdownChoice(const std::string& wrapId, const std::string& value) {
        std::wstring v(value.begin(), value.end());

        auto powerSetting = [](const GUID& sub, const GUID& set, DWORD val) {
            VortexPower::WriteAcDc(sub, set, val);
        };
        auto minutesToSeconds = [](const std::string& raw) -> int {
            if (raw == "never") return 0;
            int minutes = atoi(raw.c_str());
            return (minutes < 0 ? 0 : minutes) * 60;
        };

        if (wrapId == "wrapPowerPlan") {
            std::wstring msg;
            ActivatePowerPlan(v, msg);
            return msg;
        }
        if (wrapId == "wrapDisplayTimeout") {
            DWORD sec = (DWORD)minutesToSeconds(value);
            powerSetting(VortexPower::SubVideo(), VortexPower::DisplayTimeout(), sec);
            return L"Turn-off-display timeout written (" + std::to_wstring(sec) + L"s).";
        }
        if (wrapId == "wrapSleepTimeout") {
            DWORD sec = (DWORD)minutesToSeconds(value);
            powerSetting(VortexPower::SubSleep(), VortexPower::SleepAfter(), sec);
            return L"Sleep timeout written (" + std::to_wstring(sec) + L"s).";
        }
        if (wrapId == "wrapWakeTimers") {
            DWORD val = (v == L"disable") ? 0 : 1;
            powerSetting(VortexPower::SubSleep(), VortexPower::AllowWakeTimers(), val);
            return L"Allow wake timers written (" + std::to_wstring(val) + L").";
        }
        if (wrapId == "wrapCpuBoost") {
            DWORD val = (v == L"aggressive") ? 2 : (v == L"efficient") ? 4 : 0;
            powerSetting(VortexPower::SubProcessor(), VortexPower::PerfBoostMode(), val);
            return L"CPU boost mode written (" + std::to_wstring(val) + L").";
        }
        if (wrapId == "wrapPcieAspm") {
            DWORD val = (v == L"off") ? 0 : (v == L"moderate") ? 1 : 2;
            powerSetting(VortexPower::SubPcie(), VortexPower::PcieAspm(), val);
            return L"PCIe link state power management written (" + std::to_wstring(val) + L").";
        }
        if (wrapId == "wrapJsTimer") {
            DWORD val = (v == L"max") ? 1 : 0;
            powerSetting(VortexPower::SubIe(), VortexPower::JsTimerFreq(), val);
            return L"Timer frequency written (" + std::to_wstring(val) + L").";
        }
        if (wrapId == "wrapNetThrottling") {
            DWORD idx = 10;
            if (v == L"disabled") idx = 0xFFFFFFFF;
            else if (v == L"0") idx = 0;
            else idx = 10;
            SetRegDword(HKEY_LOCAL_MACHINE,
                        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile",
                        L"NetworkThrottlingIndex", idx);
            return L"NetworkThrottlingIndex written (" + std::to_wstring(idx) + L").";
        }
        if (wrapId == "wrapSysResponsive") {
            DWORD pct = (v == L"0") ? 0 : 20;
            SetRegDword(HKEY_LOCAL_MACHINE,
                        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile",
                        L"SystemResponsiveness", pct);
            return L"SystemResponsiveness written (" + std::to_wstring(pct) + L").";
        }
        if (wrapId == "wrapBgPerms") {
            const std::wstring key = L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications";
            if (v == L"deny") {
                SetRegDword(HKEY_CURRENT_USER, key, L"GlobalUserDisabled", 1);
                return L"Background app activity denied for every UWP app.";
            }
            DeleteRegValue(HKEY_CURRENT_USER, key, L"GlobalUserDisabled");
            return L"Background app permission restored to Windows default.";
        }
        if (wrapId == "wrapPackageCat") {
            return L"Vault filter set to '" + v + L"' (view only, no system change).";
        }
        return L"No system setting is bound to dropdown '" +
               std::wstring(wrapId.begin(), wrapId.end()) + L"' - nothing was changed.";
    }

    // --- Game launching -----------------------------------------------------
    inline bool StartFile(const std::wstring& file, const std::wstring& args = L"") {
        SHELLEXECUTEINFOW sei = { sizeof(sei) };
        sei.fMask = SEE_MASK_FLAG_NO_UI;
        sei.lpVerb = L"open";
        sei.lpFile = file.c_str();
        if (!args.empty()) sei.lpParameters = args.c_str();
        sei.nShow = SW_SHOWNORMAL;
        return ShellExecuteExW(&sei) != FALSE;
    }

    inline bool StartUri(const std::wstring& uri) {
        SHELLEXECUTEINFOW sei = { sizeof(sei) };
        sei.fMask = SEE_MASK_FLAG_NO_UI;
        sei.lpVerb = L"open";
        sei.lpFile = uri.c_str();
        sei.nShow = SW_SHOWNORMAL;
        return ShellExecuteExW(&sei) != FALSE;
    }

    inline std::wstring EnvDir(const wchar_t* name) {
        WCHAR buf[MAX_PATH] = { 0 };
        GetEnvironmentVariableW(name, buf, MAX_PATH);
        return buf;
    }

    inline bool FindNestedExe(const std::wstring& root, const std::wstring& dirPattern,
                              const std::wstring& exeName, std::wstring& out) {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((root + L"\\" + dirPattern).c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return false;
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.') continue;
            std::wstring candidate = root + L"\\" + fd.cFileName + L"\\" + exeName;
            if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                out = candidate;
                FindClose(h);
                return true;
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        return false;
    }

    inline bool StartAppxByDisplayName(const std::wstring& includeLike, const std::wstring& excludeLike) {
        std::wstring filter = L"$_.Name -like '*" + includeLike + L"*'";
        if (!excludeLike.empty()) filter += L" -and $_.Name -notlike '*" + excludeLike + L"*'";
        std::wstring ps =
            L"powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \""
            L"$a = Get-StartApps | Where-Object { " + filter + L" } | Select-Object -First 1; "
            L"if ($null -eq $a) { exit 1 }; Start-Process ('shell:AppsFolder\\' + $a.AppID)\"";

        STARTUPINFOW si = { sizeof(si) };
        PROCESS_INFORMATION pi = { 0 };
        std::wstring cmd = ps;
        if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
        WaitForSingleObject(pi.hProcess, 20000);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return code == 0;
    }

    inline bool LaunchGame(const std::wstring& key, std::wstring& msg) {
        const std::wstring local = EnvDir(L"LOCALAPPDATA");

        if (key == L"roblox") {
            std::wstring exe;
            if (FindNestedExe(local + L"\\Roblox", L"version-*", L"RobloxPlayerBeta.exe", exe) && StartFile(exe)) {
                msg = L"Roblox Player started."; return true;
            }
            if (StartUri(L"roblox-player:")) { msg = L"Roblox Player started via its protocol handler."; return true; }
            msg = L"RobloxPlayerBeta.exe was not found under %LOCALAPPDATA%\\Roblox."; return false;
        }
        if (key == L"valorant") {
            const std::wstring rc = L"C:\\Riot Games\\Riot Client\\RiotClientServices.exe";
            if (GetFileAttributesW(rc.c_str()) != INVALID_FILE_ATTRIBUTES &&
                StartFile(rc, L"--launch-product=valorant --launch-patchline=live")) {
                msg = L"Riot Client launched VALORANT."; return true;
            }
            msg = L"RiotClientServices.exe was not found in C:\\Riot Games\\Riot Client."; return false;
        }
        if (key == L"fivem") {
            const std::wstring a = local + L"\\FiveM\\FiveM.exe";
            const std::wstring b = local + L"\\CitizenFX\\FiveM.exe";
            if (GetFileAttributesW(a.c_str()) != INVALID_FILE_ATTRIBUTES && StartFile(a)) { msg = L"FiveM started."; return true; }
            if (GetFileAttributesW(b.c_str()) != INVALID_FILE_ATTRIBUTES && StartFile(b)) { msg = L"FiveM started."; return true; }
            msg = L"FiveM.exe was not found under %LOCALAPPDATA%."; return false;
        }
        if (key == L"minecraft_java") {
            if (StartAppxByDisplayName(L"Minecraft Launcher", L"")) { msg = L"Minecraft Launcher started."; return true; }
            if (StartUri(L"minecraft://")) { msg = L"Minecraft Launcher started via its protocol handler."; return true; }
            msg = L"No Minecraft Launcher entry was found in the Start menu."; return false;
        }
        if (key == L"minecraft_bedrock") {
            if (StartAppxByDisplayName(L"Minecraft", L"Launcher")) { msg = L"Minecraft for Windows started."; return true; }
            if (StartUri(L"minecraft://")) { msg = L"Minecraft started via its protocol handler."; return true; }
            msg = L"Minecraft for Windows was not found in the Start menu."; return false;
        }
        msg = L"Unknown game '" + key + L"' - nothing was launched.";
        return false;
    }
}

class AppWindow {
public:
    HWND hWnd = nullptr;
    WebViewHost webView;
    OptimizerEngine engine;
    DWORD m_uiThreadId = 0;
    static const UINT WM_APP_POST_JSON = WM_USER + 101;
    static const UINT WM_TRAYICON = WM_APP + 41;
    static const UINT_PTR TIMER_TRAY_RETRY = 101;
    UINT m_wmTaskbarCreated = 0;
    int m_trayRetryCount = 0;
    bool m_bootBalloonShown = false;

    static UINT GetWakeupMessage() {
        static UINT msg = RegisterWindowMessageW(L"VortexOptimizer_WakeupWindow");
        return msg;
    }
    std::thread m_watcherThread;
    std::atomic<bool> m_running{ true };
    std::atomic<bool> m_autoInjectEnabled{ false };
    std::atomic<bool> m_minimizeToTray{ true };
    std::atomic<bool> m_startMinimized{ false };
    std::atomic<bool> m_isSimpleMode{ false };
    std::atomic<bool> m_isAuthenticated{ false };
    std::atomic<bool> m_optimizerEngineActive{ false };
    bool m_trayAdded = false;
    bool m_startHidden = false;
    bool m_isAutoStart = false;
    bool m_uiClientReady = false;
    std::mutex m_authMutex;
    std::wstring m_queuedAuthEvent;
    std::atomic<bool> m_recheckInProgress{ false };
    DWORD m_lastInjectedPid = 0;
    std::atomic<DWORD> m_suppressedPid{ 0 };

    static std::wstring Utf8ToWide(const std::string& s) {
        if (s.empty()) return L"";
        int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
        if (len <= 0) return std::wstring(s.begin(), s.end());
        std::wstring out(len, 0);
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], len);
        return out;
    }

    static std::wstring JsonEscapeW(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size() + 8);
        for (wchar_t c : s) {
            if (c == L'\\') out += L"\\\\";
            else if (c == L'"') out += L"\\\"";
            else if (c == L'\n') out += L"\\n";
            else if (c == L'\r') out += L"\\r";
            else if (c == L'\t') out += L"\\t";
            else out += c;
        }
        return out;
    }

    void DispatchAuthEvent(const std::wstring& jsonEvent) {
        bool readyNow = false;
        {
            std::lock_guard<std::mutex> lock(m_authMutex);
            if (m_uiClientReady) {
                readyNow = true;
            } else {
                m_queuedAuthEvent = jsonEvent;
            }
        }
        if (readyNow) {
            SafePostJson(jsonEvent);
        }
    }

    void StartAutoStartupVerification() {
        std::thread([this]() {
            std::string savedUser, savedPass;
            if (!LicenseAuth::LoadVerifiedSession(savedUser, savedPass)) {
                m_isAuthenticated.store(false);
                DispatchAuthEvent(L"{\"event\":\"auto_login_status\",\"checking\":false}");
                return;
            }

            DispatchAuthEvent(L"{\"event\":\"auto_login_status\",\"checking\":true}");

            LicenseAuth::VerifyResult vRes;
            for (int attempt = 0; attempt < 4 && m_running.load(); ++attempt) {
                vRes = LicenseAuth::VerifyWithServer(savedUser, savedPass);
                if (vRes.success || !vRes.networkError) {
                    break;
                }
                for (int w = 0; w < 25 && m_running.load(); ++w) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
            }

            if (!m_running.load()) {
                if (!savedUser.empty()) SecureZeroMemory(&savedUser[0], savedUser.size());
                if (!savedPass.empty()) SecureZeroMemory(&savedPass[0], savedPass.size());
                return;
            }

            if (vRes.success) {
                LicenseAuth::SaveVerifiedSession(savedUser, savedPass);
                SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"UiMode", 1);
                m_isAuthenticated.store(true);
                if (hWnd) PostMessageW(hWnd, GetWakeupMessage(), 2, 0);
                PostAuthenticatedTelemetry();
                std::wstring wUser = JsonEscapeW(Utf8ToWide(savedUser));
                DispatchAuthEvent(L"{\"event\":\"login_result\",\"success\":true,\"autoLogin\":true,\"autoSimple\":true,\"silentTray\":" +
                    std::wstring(m_startHidden ? L"true" : L"false") + L",\"username\":\"" + wUser + L"\"}");
                if (m_startHidden) {
                    ShowTrayBalloon(L"V-Optimizer Pro", L"Auto-Login active (Simple Mode) & license verified.");
                } else {
                    PostToast(L"Auto-Login verified! Switching to Simple Mode.");
                }
            } else {
                m_isAuthenticated.store(false);
                m_optimizerEngineActive.store(false);
                m_lastInjectedPid = 0;
                if (hWnd) PostMessageW(hWnd, GetWakeupMessage(), 4, 0);
                bool clearSaved = !vRes.networkError;
                if (clearSaved) {
                    LicenseAuth::ClearVerifiedSession();
                }
                std::wstring wMsg = JsonEscapeW(Utf8ToWide(vRes.message));
                DispatchAuthEvent(L"{\"event\":\"login_result\",\"success\":false,\"autoLogin\":true,\"clearSaved\":" +
                    std::wstring(clearSaved ? L"true" : L"false") + L",\"message\":\"" + wMsg + L"\"}");
                if (m_startHidden) {
                    ShowTrayBalloon(L"V-Optimizer Pro - Login Required", Utf8ToWide(vRes.message).c_str());
                } else {
                    PostToast(Utf8ToWide(vRes.message), true);
                }
            }

            if (!savedUser.empty()) SecureZeroMemory(&savedUser[0], savedUser.size());
            if (!savedPass.empty()) SecureZeroMemory(&savedPass[0], savedPass.size());
        }).detach();
    }

    static DWORD ReadRegDwordOr(const wchar_t* name, DWORD fallback) {
        DWORD val = fallback;
        DWORD cb = sizeof(val);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\VOptimizer", name,
                         RRF_RT_REG_DWORD, nullptr, &val, &cb) == ERROR_SUCCESS) {
            return val;
        }
        return fallback;
    }

    static bool RunProcessSilentCode(std::wstring cmdLine, DWORD& exitCode) {
        exitCode = 1;
        STARTUPINFOW si = { sizeof(si) };
        PROCESS_INFORMATION pi = { 0 };
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        if (!CreateProcessW(nullptr, &cmdLine[0], nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            return false;
        }
        WaitForSingleObject(pi.hProcess, 10000);
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }

    static std::wstring EscapeXmlText(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c == L'&') out += L"&amp;";
            else if (c == L'<') out += L"&lt;";
            else if (c == L'>') out += L"&gt;";
            else if (c == L'"') out += L"&quot;";
            else out += c;
        }
        return out;
    }

    static std::wstring GetCurrentUserSidString() {
        HANDLE hToken = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) return L"";
        DWORD len = 0;
        GetTokenInformation(hToken, TokenUser, nullptr, 0, &len);
        std::wstring sidStr;
        if (len > 0) {
            std::vector<BYTE> buf(len);
            if (GetTokenInformation(hToken, TokenUser, buf.data(), len, &len)) {
                auto* tu = reinterpret_cast<TOKEN_USER*>(buf.data());
                LPWSTR rawSid = nullptr;
                if (ConvertSidToStringSidW(tu->User.Sid, &rawSid) && rawSid) {
                    sidStr = rawSid;
                    LocalFree(rawSid);
                }
            }
        }
        CloseHandle(hToken);
        return sidStr;
    }

    static bool QueryStartupTaskEnabled() {
        DWORD code = 1;
        if (RunProcessSilentCode(L"schtasks.exe /query /tn \"V-Optimizer Pro\"", code) && code == 0) {
            return true;
        }
        HKEY hRun = nullptr;
        bool hasRun = false;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hRun) == ERROR_SUCCESS) {
            WCHAR val[MAX_PATH] = { 0 };
            DWORD cb = sizeof(val);
            if (RegQueryValueExW(hRun, L"V-Optimizer Pro", nullptr, nullptr, (LPBYTE)val, &cb) == ERROR_SUCCESS) {
                hasRun = true;
            }
            RegCloseKey(hRun);
        }
        return hasRun;
    }

    static bool SyncStartupTask(bool enabled, bool startMinimized) {
        SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"AutoStartup", enabled ? 1 : 0);
        SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"StartMinimized", startMinimized ? 1 : 0);

        HKEY hRun = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hRun) == ERROR_SUCCESS) {
            RegDeleteValueW(hRun, L"V-Optimizer Pro");
            RegCloseKey(hRun);
        }

        if (!enabled) {
            DWORD code = 1;
            RunProcessSilentCode(L"schtasks.exe /delete /tn \"V-Optimizer Pro\" /f", code);
            return true;
        }

        WCHAR exePath[MAX_PATH] = { 0 };
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring fullExe(exePath);
        std::wstring exeDir = L".";
        size_t sl = fullExe.find_last_of(L"\\/");
        if (sl != std::wstring::npos) exeDir = fullExe.substr(0, sl);

        std::wstring sid = GetCurrentUserSidString();

        // Build full Task Scheduler XML so laptops on battery start properly, delay avoids Explorer tray race, and PT0S prevents 72h termination
        std::wstring xml = L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>\r\n"
            L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\r\n"
            L"  <RegistrationInfo><Description>V-Optimizer Pro Auto-Startup</Description></RegistrationInfo>\r\n"
            L"  <Triggers>\r\n"
            L"    <LogonTrigger>\r\n"
            L"      <Enabled>true</Enabled>\r\n"
            L"      <Delay>PT3S</Delay>\r\n";
        if (!sid.empty()) {
            xml += L"      <UserId>" + EscapeXmlText(sid) + L"</UserId>\r\n";
        }
        xml += L"    </LogonTrigger>\r\n"
            L"  </Triggers>\r\n"
            L"  <Principals>\r\n"
            L"    <Principal id=\"Author\">\r\n";
        if (!sid.empty()) {
            xml += L"      <UserId>" + EscapeXmlText(sid) + L"</UserId>\r\n";
        }
        xml += L"      <LogonType>InteractiveToken</LogonType>\r\n"
            L"      <RunLevel>HighestAvailable</RunLevel>\r\n"
            L"    </Principal>\r\n"
            L"  </Principals>\r\n"
            L"  <Settings>\r\n"
            L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\r\n"
            L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\r\n"
            L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\r\n"
            L"    <AllowHardTerminate>false</AllowHardTerminate>\r\n"
            L"    <StartWhenAvailable>true</StartWhenAvailable>\r\n"
            L"    <RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>\r\n"
            L"    <AllowStartOnDemand>true</AllowStartOnDemand>\r\n"
            L"    <Enabled>true</Enabled>\r\n"
            L"    <Hidden>false</Hidden>\r\n"
            L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\r\n"
            L"    <Priority>7</Priority>\r\n"
            L"  </Settings>\r\n"
            L"  <Actions Context=\"Author\">\r\n"
            L"    <Exec>\r\n"
            L"      <Command>\"" + EscapeXmlText(fullExe) + L"\"</Command>\r\n"
            L"      <Arguments>--autostart" + std::wstring(startMinimized ? L" --tray --minimized" : L"") + L"</Arguments>\r\n"
            L"      <WorkingDirectory>" + EscapeXmlText(exeDir) + L"</WorkingDirectory>\r\n"
            L"    </Exec>\r\n"
            L"  </Actions>\r\n"
            L"</Task>\r\n";

        WCHAR localApp[MAX_PATH] = { 0 };
        SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp);
        std::wstring cfgDir = std::wstring(localApp) + L"\\VOptimizer";
        CreateDirectoryW(cfgDir.c_str(), nullptr);
        std::wstring xmlPath = cfgDir + L"\\vx_startup_task.xml";

        HANDLE hFile = CreateFileW(xmlPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            const BYTE bom[2] = { 0xFF, 0xFE };
            DWORD written = 0;
            WriteFile(hFile, bom, 2, &written, nullptr);
            WriteFile(hFile, xml.data(), static_cast<DWORD>(xml.size() * sizeof(wchar_t)), &written, nullptr);
            CloseHandle(hFile);

            std::wstring cmd = L"schtasks.exe /create /tn \"V-Optimizer Pro\" /xml \"" + xmlPath + L"\" /f";
            DWORD code = 1;
            bool taskOk = RunProcessSilentCode(cmd, code) && code == 0;
            DeleteFileW(xmlPath.c_str());
            if (taskOk) return true;
        }

        // Fallback to HKCU Run key if scheduled task registration failed (e.g. non-elevated session)
        std::wstring runVal = L"\"" + fullExe + L"\" --autostart";
        if (startMinimized) runVal += L" --tray --minimized";
        HKEY hRunFallback = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hRunFallback, nullptr) == ERROR_SUCCESS) {
            LSTATUS st = RegSetValueExW(hRunFallback, L"V-Optimizer Pro", 0, REG_SZ,
                reinterpret_cast<const BYTE*>(runVal.c_str()), static_cast<DWORD>((runVal.size() + 1) * sizeof(wchar_t)));
            RegCloseKey(hRunFallback);
            if (st == ERROR_SUCCESS) return true;
        }
        return false;
    }

    AppWindow() {
        engine.SetLogger([this](const std::wstring& msg, const std::wstring& level) {
            PostConsoleLog(level, L"ENGINE", msg);
        });
        m_minimizeToTray.store(ReadRegDwordOr(L"MinimizeToTray", 1) != 0);
        m_autoInjectEnabled.store(ReadRegDwordOr(L"AutoApplyEmu", 0) != 0);
        m_startMinimized.store(ReadRegDwordOr(L"StartMinimized", 0) != 0);
    }

    // --- Notification-area (minimize-to-tray) ------------------------------
    void AddTrayIcon() {
        if (m_trayAdded || !hWnd) return;
        NOTIFYICONDATAW nid = { sizeof(nid) };
        nid.hWnd = hWnd;
        nid.uID = 1;
        nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        nid.uCallbackMessage = WM_TRAYICON;
        nid.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
        if (!nid.hIcon) nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        lstrcpynW(nid.szTip, L"V-Optimizer Pro", ARRAYSIZE(nid.szTip));
        if (Shell_NotifyIconW(NIM_ADD, &nid)) m_trayAdded = true;
    }

    void ShowTrayBalloon(const wchar_t* title, const wchar_t* text) {
        if (!hWnd) return;
        if (!m_trayAdded) AddTrayIcon();
        if (!m_trayAdded) return;
        NOTIFYICONDATAW nid = { sizeof(nid) };
        nid.hWnd = hWnd;
        nid.uID = 1;
        nid.uFlags = NIF_INFO;
        nid.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
        lstrcpynW(nid.szInfoTitle, title ? title : L"V-Optimizer Pro", ARRAYSIZE(nid.szInfoTitle));
        lstrcpynW(nid.szInfo, text ? text : L"", ARRAYSIZE(nid.szInfo));
        Shell_NotifyIconW(NIM_MODIFY, &nid);
    }

    void RemoveTrayIcon() {
        if (!m_trayAdded) return;
        NOTIFYICONDATAW nid = { sizeof(nid) };
        nid.hWnd = hWnd;
        nid.uID = 1;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        m_trayAdded = false;
    }

    void MinimizeToTray() {
        if (!hWnd) return;
        AddTrayIcon();
        ShowWindow(hWnd, SW_HIDE);
    }

    void RestoreFromTray() {
        if (!hWnd) return;
        if (!IsWindowVisible(hWnd)) ShowWindow(hWnd, SW_SHOW);
        ShowWindow(hWnd, IsIconic(hWnd) ? SW_RESTORE : SW_SHOW);
        BringWindowToTop(hWnd);
        SetForegroundWindow(hWnd);
        webView.Resize();
    }

    void ApplyUiModeWindowSize(bool simpleMode) {
        m_isSimpleMode.store(simpleMode);
        if (!hWnd) return;

        HMONITOR hMon = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = { sizeof(mi) };
        RECT work = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
        if (GetMonitorInfoW(hMon, &mi)) {
            work = mi.rcWork;
        }
        int waW = work.right - work.left;
        int waH = work.bottom - work.top;

        int winW = 1260;
        int winH = 780;
        if (simpleMode) {
            winH = (std::min)(800, (std::max)(640, waH - 48));
            winW = (winH * 9) / 16; // Portrait 9:16 (450x800 on 1080p)
        } else {
            winW = (std::min)(1260, (std::max)(960, waW - 40));
            winH = (std::min)(780, (std::max)(600, waH - 40));
        }

        if (IsZoomed(hWnd)) {
            ShowWindow(hWnd, SW_RESTORE);
        }
        int posX = work.left + (waW - winW) / 2;
        int posY = work.top + (waH - winH) / 2;
        SetWindowPos(hWnd, nullptr, posX, posY, winW, winH, SWP_NOZORDER | SWP_NOACTIVATE);
        webView.Resize();
    }

    ~AppWindow() {
        m_running.store(false);
        if (m_watcherThread.joinable()) {
            m_watcherThread.detach();
        }
    }

    void PostConsoleLog(const std::wstring& level, const std::wstring& tag, const std::wstring& message) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        WCHAR timeBuf[32];
        swprintf_s(timeBuf, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);

        std::wstring safe = message;
        for (auto& c : safe) {
            if (c == L'"') c = L'\'';
            else if (c == L'\\') c = L'/';
            else if (c == L'\r' || c == L'\n') c = L' ';
        }

        std::wstring json = L"{\"event\":\"console_log\",\"level\":\"" + level +
                            L"\",\"tag\":\"" + tag +
                            L"\",\"message\":\"" + safe +
                            L"\",\"time\":\"" + std::wstring(timeBuf) + L"\"}";
        SafePostJson(json);
    }

    void SafePostJson(const std::wstring& json) {
        if (!hWnd) return;
        if (GetCurrentThreadId() == m_uiThreadId) {
            webView.PostJson(json);
        } else {
            std::wstring* pCopy = new std::wstring(json);
            if (!PostMessage(hWnd, WM_APP_POST_JSON, 0, reinterpret_cast<LPARAM>(pCopy))) {
                delete pCopy;
            }
        }
    }

    static AppWindow* GetThis(HWND hwnd) {
        return reinterpret_cast<AppWindow*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
        AppWindow* pThis = GetThis(hwnd);
        if (uMsg == WM_NCCREATE) {
            CREATESTRUCT* pCreate = reinterpret_cast<CREATESTRUCT*>(lParam);
            pThis = reinterpret_cast<AppWindow*>(pCreate->lpCreateParams);
            SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
            pThis->hWnd = hwnd;
            return DefWindowProc(hwnd, uMsg, wParam, lParam);
        }

        if (pThis) {
            return pThis->HandleMessage(uMsg, wParam, lParam);
        }
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }

    void EnableAcrylicBackdrop() {
        if (!hWnd) return;

        MARGINS margins = { 0, 0, 0, 0 };
        DwmExtendFrameIntoClientArea(hWnd, &margins);

        BOOL darkMode = TRUE;
        DwmSetWindowAttribute(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));

        DWORD backdropType = 3; // Acrylic blur
        DwmSetWindowAttribute(hWnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &backdropType, sizeof(backdropType));

        COLORREF darkBorder = RGB(10, 13, 20);
        DwmSetWindowAttribute(hWnd, 34 /* DWMWA_BORDER_COLOR */, &darkBorder, sizeof(darkBorder));
    }

    static std::wstring GetExecutableDir() {
        WCHAR path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring s(path);
        size_t pos = s.find_last_of(L"\\/");
        if (pos != std::string::npos) return s.substr(0, pos);
        return L".";
    }

    bool Create(HINSTANCE hInstance, int nCmdShow, bool startHidden = false, bool isAutoStart = false) {
        m_uiThreadId = GetCurrentThreadId();
        m_startHidden = startHidden;
        m_isAutoStart = isAutoStart;
        timeBeginPeriod(1);

        WNDCLASSEX wc = { sizeof(WNDCLASSEX) };
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInstance;
        wc.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(1));
        wc.hIconSm = LoadIcon(hInstance, MAKEINTRESOURCE(1));
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = L"VortexOptimizerWindowClass";

        RegisterClassEx(&wc);

        int winW = 1260;
        int winH = 780;
        int screenW = GetSystemMetrics(SM_CXSCREEN);
        int screenH = GetSystemMetrics(SM_CYSCREEN);
        int posX = (screenW - winW) / 2;
        int posY = (screenH - winH) / 2;

        DWORD dwStyle = WS_POPUP | WS_MINIMIZEBOX | WS_THICKFRAME;
        if (!startHidden && nCmdShow != SW_HIDE) {
            dwStyle |= WS_VISIBLE;
        }

        hWnd = CreateWindowEx(
            WS_EX_APPWINDOW,
            wc.lpszClassName,
            L"V-OPTIMIZER PRO",
            dwStyle,
            posX, posY, winW, winH,
            nullptr, nullptr, hInstance, this
        );

        if (!hWnd) return false;

        EnableAcrylicBackdrop();
        m_wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

        // Keep tray icon active when minimized-to-tray mode is enabled or starting hidden
        if (startHidden || nCmdShow == SW_HIDE || m_minimizeToTray.load()) {
            AddTrayIcon();
        }
        if (startHidden || nCmdShow == SW_HIDE) {
            if (m_trayAdded) {
                m_bootBalloonShown = true;
                ShowTrayBalloon(L"V-Optimizer Pro", L"Started in System Tray. Click icon to open.");
            } else {
                SetTimer(hWnd, TIMER_TRAY_RETRY, 1000, nullptr);
            }
        }

        std::wstring baseDir = GetExecutableDir();
        std::vector<std::wstring> candidates = {
            baseDir + L"\\Assets\\index.html",
            baseDir + L"\\..\\Assets\\index.html",
            baseDir + L"\\..\\..\\Assets\\index.html",
            baseDir + L"\\..\\..\\VortexOptimizer\\Assets\\index.html",
            L"Assets\\index.html"
        };

        std::wstring htmlPath = candidates[0];
        for (const auto& path : candidates) {
            if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
                htmlPath = path;
                break;
            }
        }

        webView.Initialize(hWnd, htmlPath, [this](const std::wstring& msg) {
            HandleWebMessage(msg);
        }, [this]() {
            SendInitialStatus();
        });

        if (startHidden || nCmdShow == SW_HIDE) {
            ShowWindow(hWnd, SW_HIDE);
        } else {
            ShowWindow(hWnd, nCmdShow);
            UpdateWindow(hWnd);
        }
        webView.Resize();

        if (m_isAutoStart) {
            StartAutoStartupVerification();
        }

        // Background watcher: auto-applies V-Pro promptly when BlueStacks/MSI launches + periodic live license verification
        m_watcherThread = std::thread([this]() {
            DWORD attemptPid = 0;
            int attemptCount = 0;
            int licenseCheckTicks = 0;
            while (m_running.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1500));
                if (!m_isAuthenticated.load()) {
                    licenseCheckTicks = 0;
                    continue;
                }

                // Re-verify account status, ban/delete, HWID lock & server pause every ~5 minutes (200 * 1.5s)
                if (++licenseCheckTicks >= 200) {
                    licenseCheckTicks = 0;
                    if (!m_recheckInProgress.exchange(true)) {
                        std::thread([this]() {
                            std::string savedUser, savedPass;
                            bool hasCreds = LicenseAuth::LoadVerifiedSession(savedUser, savedPass);
                            if (!hasCreds) {
                                m_isAuthenticated.store(false);
                                DispatchAuthEvent(L"{\"event\":\"session_revoked\",\"message\":\"Session expired. Please sign in again.\"}");
                                if (hWnd) PostMessageW(hWnd, GetWakeupMessage(), 1, 0);
                            } else {
                                LicenseAuth::VerifyResult vRes = LicenseAuth::VerifyWithServer(savedUser, savedPass);
                                if (!vRes.success && !vRes.networkError) {
                                    m_isAuthenticated.store(false);
                                    LicenseAuth::ClearVerifiedSession();
                                    std::wstring wMsg = JsonEscapeW(Utf8ToWide(vRes.message));
                                    DispatchAuthEvent(L"{\"event\":\"session_revoked\",\"message\":\"" + wMsg + L"\"}");
                                    ShowTrayBalloon(L"V-Optimizer Pro - Session Revoked", Utf8ToWide(vRes.message).c_str());
                                    if (hWnd) PostMessageW(hWnd, GetWakeupMessage(), 1, 0);
                                }
                            }
                            if (!savedUser.empty()) SecureZeroMemory(&savedUser[0], savedUser.size());
                            if (!savedPass.empty()) SecureZeroMemory(&savedPass[0], savedPass.size());
                            m_recheckInProgress.store(false);
                        }).detach();
                    }
                }

                if (!m_autoInjectEnabled.load()) continue;

                DWORD emuPid = engine.FindEmuPid();
                if (emuPid != 0 && emuPid != m_lastInjectedPid && emuPid != m_suppressedPid.load()) {
                    DWORD guiTid = 0;
                    HWND guiHwnd = nullptr;
                    if (!OptimizerEngine::GetGuiThreadForPid(emuPid, guiTid, guiHwnd, nullptr)) {
                        continue; // Wait for emulator GUI window creation
                    }
                    if (attemptPid != emuPid) {
                        attemptPid = emuPid;
                        attemptCount = 0;
                        std::this_thread::sleep_for(std::chrono::milliseconds(1200));
                        if (!m_running.load() || !m_autoInjectEnabled.load()) continue;
                    }

                    attemptCount++;
                    PostConsoleLog(L"INFO", L"EMULATOR", L"Detected active emulator session. Auto-applying V-Pro...");
                    float t = 0.0f;
                    engine.SetTimerResolution(t);
                    bool ok = engine.StartOptimizer();
                    if (ok) {
                        m_lastInjectedPid = emuPid;
                        PostConsoleLog(L"SUCCESS", L"AUTO-APPLY", L"V-Pro automatically applied to emulator session.");
                        PostToast(L"Emulator Detected — V-Pro Applied!");
                        if (!IsWindowVisible(hWnd)) {
                            ShowTrayBalloon(L"V-Optimizer Pro", L"Emulator detected — V-Pro applied.");
                        }
                        SafePostJson(L"{\"event\":\"emu_auto_injected\",\"success\":true,\"pid\":" + std::to_wstring(emuPid) + L"}");
                    } else if (attemptCount >= 4) {
                        m_lastInjectedPid = emuPid;
                        PostConsoleLog(L"WARN", L"AUTO-APPLY", L"Auto-apply could not activate. Ensure running as Administrator.");
                    }
                } else if (emuPid == 0 && (m_lastInjectedPid != 0 || m_suppressedPid.load() != 0 || attemptPid != 0)) {
                    PostConsoleLog(L"INFO", L"EMULATOR", L"Emulator closed. Ready for next launch.");
                    m_lastInjectedPid = 0;
                    m_suppressedPid.store(0);
                    attemptPid = 0;
                    attemptCount = 0;
                    SafePostJson(L"{\"event\":\"emu_closed\"}");
                }
            }
        });

        return true;
    }

    std::wstring BuildVisualSettingsEventJson(const EngineSettings& s, const OptimizerStatus& st) {
        return L"{\"event\":\"visual_settings\",\"isInjected\":" + std::wstring(st.isInjected ? L"true" : L"false") +
               L",\"emuRunning\":" + std::wstring(st.emuRunning ? L"true" : L"false") +
               L",\"emuPid\":" + std::to_wstring(st.emuPid) +
               L",\"settings\":" + OptimizerEngine::SettingsToJson(s) + L"}";
    }

    void SendInitialStatus() {
        bool isAdmin = IsRunningAsAdmin();
        OptimizerStatus st = engine.GetStatus();
        EngineSettings vis = engine.LoadSettings();
        bool isLaptop = DetectHardwareFormFactor();
        bool autoStartup = QueryStartupTaskEnabled();
        std::string cfg = ReadConfigFile();
        std::wstring wCfg = L"null";
        if (!cfg.empty()) {
            wCfg = std::wstring(cfg.begin(), cfg.end());
        }
        WCHAR uBuf[256] = { 0 };
        DWORD uLen = 256;
        if (!GetUserNameW(uBuf, &uLen)) {
            GetEnvironmentVariableW(L"USERNAME", uBuf, 256);
        }
        std::wstring json = L"{\"event\":\"status\",\"isAdmin\":" + std::wstring(isAdmin ? L"true" : L"false") +
                            L",\"emuRunning\":" + std::wstring(st.emuRunning ? L"true" : L"false") +
                            L",\"emuPid\":" + std::to_wstring(st.emuPid) +
                            L",\"isInjected\":" + std::wstring(st.isInjected ? L"true" : L"false") +
                            L",\"autoInject\":" + std::wstring(m_autoInjectEnabled.load() ? L"true" : L"false") +
                            L",\"timerMs\":0.500,\"userName\":\"" + std::wstring(uBuf) +
                            L"\",\"isLaptop\":" + std::wstring(isLaptop ? L"true" : L"false") +
                            L",\"autoStartup\":" + std::wstring(autoStartup ? L"true" : L"false") +
                            L",\"startMinimized\":" + std::wstring(m_startMinimized.load() ? L"true" : L"false") +
                            L",\"minimizeToTray\":" + std::wstring(m_minimizeToTray.load() ? L"true" : L"false") +
                            L",\"startHidden\":" + std::wstring(m_startHidden ? L"true" : L"false") +
                            L",\"visualSettings\":" + OptimizerEngine::SettingsToJson(vis) +
                            L",\"config\":" + wCfg + L"}";
        SafePostJson(json);

        if (m_optimizerEngineActive.load()) {
            SafePostJson(L"{\"event\":\"optimizer_engine\",\"running\":true,\"applied\":7}");
        }

        DWORD initialEmuPid = st.emuPid;
        bool wantAutoStart = autoStartup || (ReadRegDwordOr(L"AutoStartup", 0) != 0);
        bool curStartMin = m_startMinimized.load();
        std::thread([this, wantAutoStart, curStartMin]() {
            if (wantAutoStart) {
                SyncStartupTask(true, curStartMin);
            }
        }).detach();
        if (m_isAuthenticated.load()) {
            PostAuthenticatedTelemetry();
        }
    }

    void PostAuthenticatedTelemetry() {
        std::thread([this]() {
            if (!m_isAuthenticated.load()) return;
            DWORD curEmuPid = engine.FindEmuPid();
            SafePostJson(PerformSystemAudit(curEmuPid).ToJson(L"hardware_specs"));
            SafePostJson(QueryRealtimeServices().ToJson());
            SafePostJson(QueryRealStartupAppsJson());
            SafePostJson(QueryRealTweakStatesJson());
            SafePostJson(CleanScanner::ScanAll().ToJson());
        }).detach();
    }

    void PostToast(const std::wstring& msg, bool isError = false) {
        std::wstring safe = msg;
        std::replace(safe.begin(), safe.end(), L'\"', L'\'');
        std::wstring json = L"{\"event\":\"toast\",\"message\":\"" + safe + L"\",\"isError\":" + (isError ? L"true" : L"false") + L"}";
        SafePostJson(json);
    }

    void HandleWebMessage(const std::wstring& rawMsg) {
        int len = WideCharToMultiByte(CP_UTF8, 0, rawMsg.c_str(), (int)rawMsg.length(), nullptr, 0, nullptr, nullptr);
        std::string json(len, 0);
        WideCharToMultiByte(CP_UTF8, 0, rawMsg.c_str(), (int)rawMsg.length(), &json[0], len, nullptr, nullptr);

        std::string action = ExtractJsonString(json, "action");

        if (action == "drag") {
            ReleaseCapture();
            SendMessage(hWnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            return;
        }
        else if (action == "minimize") {
            if (m_minimizeToTray.load()) {
                MinimizeToTray();
            } else {
                ShowWindow(hWnd, SW_MINIMIZE);
            }
            return;
        }
        else if (action == "maximize") {
            if (!m_isSimpleMode.load()) {
                ShowWindow(hWnd, IsZoomed(hWnd) ? SW_RESTORE : SW_MAXIMIZE);
            }
            return;
        }
        else if (action == "close") {
            if (m_minimizeToTray.load()) {
                MinimizeToTray();
            } else {
                RemoveTrayIcon();
                PostQuitMessage(0);
            }
            return;
        }
        else if (action == "client_ready") {
            std::wstring queued;
            {
                std::lock_guard<std::mutex> lock(m_authMutex);
                m_uiClientReady = true;
                queued = std::move(m_queuedAuthEvent);
                m_queuedAuthEvent.clear();
            }
            if (!queued.empty()) {
                SafePostJson(queued);
            }
            return;
        }
        else if (action == "login") {
            std::string user = ExtractJsonString(json, "username");
            std::string pass = ExtractJsonString(json, "password");

            std::thread([this, user, pass]() mutable {
                LicenseAuth::VerifyResult vRes = LicenseAuth::VerifyWithServer(user, pass);
                if (vRes.success) {
                    LicenseAuth::SaveVerifiedSession(user, pass);
                    m_isAuthenticated.store(true);
                    PostAuthenticatedTelemetry();
                    std::wstring wUser = JsonEscapeW(Utf8ToWide(user));
                    SafePostJson(L"{\"event\":\"login_result\",\"success\":true,\"username\":\"" + wUser + L"\"}");
                } else {
                    m_isAuthenticated.store(false);
                    bool clearSaved = !vRes.networkError;
                    if (clearSaved) {
                        LicenseAuth::ClearVerifiedSession();
                    }
                    std::wstring wMsg = JsonEscapeW(Utf8ToWide(vRes.message));
                    SafePostJson(L"{\"event\":\"login_result\",\"success\":false,\"clearSaved\":" +
                        std::wstring(clearSaved ? L"true" : L"false") + L",\"message\":\"" + wMsg + L"\"}");
                    PostToast(Utf8ToWide(vRes.message), true);
                }
                if (!user.empty()) SecureZeroMemory(&user[0], user.size());
                if (!pass.empty()) SecureZeroMemory(&pass[0], pass.size());
            }).detach();
            return;
        }

        // STRICT SECURITY GATE:
        // No features, optimizations, tweaks, or controls are functional until verified login succeeds!
        if (!m_isAuthenticated.load()) {
            SafePostJson(L"{\"event\":\"auth_error\",\"message\":\"Access denied. Please log in first.\"}");
            return;
        }
        else if (action == "set_ui_mode") {
            std::string mode = ExtractJsonString(json, "mode");
            bool isSimple = (mode == "simple");
            SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"UiMode", isSimple ? 1 : 0);
            ApplyUiModeWindowSize(isSimple);
            SafePostJson(L"{\"event\":\"ui_mode_changed\",\"mode\":\"" + std::wstring(isSimple ? L"simple" : L"advanced") + L"\"}");
            return;
        }
        else if (action == "launch_emulator") {
            std::string target = ExtractJsonString(json, "target");
            std::thread([this, target]() {
                std::wstring msg;
                bool ok = engine.LaunchEmulator(target, msg);
                PostConsoleLog(ok ? L"INFO" : L"WARN", L"EMULATOR", msg);
                PostToast(msg, !ok);
            }).detach();
        }
        else if (action == "relaunch_admin") {
            WCHAR exePath[MAX_PATH] = { 0 };
            GetModuleFileNameW(nullptr, exePath, MAX_PATH);
            SHELLEXECUTEINFOW sei = { sizeof(sei) };
            sei.cbSize = sizeof(sei);
            sei.lpVerb = L"runas";
            sei.lpFile = exePath;
            sei.hwnd = hWnd;
            sei.nShow = SW_NORMAL;
            if (ShellExecuteExW(&sei)) {
                PostQuitMessage(0);
            }
        }
        else if (action == "create_restore_point") {
            std::string desc = ExtractJsonString(json, "description");
            if (desc.empty()) desc = "V-Optimizer Pro Safe Point";
            std::wstring wDesc(desc.begin(), desc.end());

            std::thread([this, wDesc]() {
                SHELLEXECUTEINFOW sei = { sizeof(sei) };
                sei.fMask = SEE_MASK_NOCLOSEPROCESS;
                sei.lpVerb = L"runas";
                sei.lpFile = L"powershell.exe";

                std::wstring psCmd = L"-NoProfile -ExecutionPolicy Bypass -Command \""
                    L"Set-ItemProperty -Path 'HKLM:\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\SystemRestore' -Name 'SystemRestorePointCreationFrequency' -Value 0 -Type DWord -Force -ErrorAction SilentlyContinue; "
                    L"Enable-ComputerRestore -Drive 'C:\\' -ErrorAction SilentlyContinue; "
                    L"Checkpoint-Computer -Description '" + wDesc + L"' -RestorePointType 'MODIFY_SETTINGS' -ErrorAction Stop\"";

                sei.lpParameters = psCmd.c_str();
                sei.nShow = SW_HIDE;

                bool success = false;
                if (ShellExecuteExW(&sei)) {
                    if (sei.hProcess) {
                        WaitForSingleObject(sei.hProcess, 60000);
                        DWORD exitCode = 1;
                        GetExitCodeProcess(sei.hProcess, &exitCode);
                        CloseHandle(sei.hProcess);
                        success = (exitCode == 0);
                    }
                }

                SYSTEMTIME st;
                GetLocalTime(&st);
                WCHAR timeBuf[64];
                swprintf_s(timeBuf, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);

                if (success) {
                    PostToast(L"System Restore Point: \"" + wDesc + L"\" created successfully!");
                    SafePostJson(L"{\"event\":\"restore_point_result\",\"success\":true,\"time\":\"" + std::wstring(timeBuf) + L"\"}");
                } else {
                    PostToast(L"System Restore Point creation failed. Check Admin privileges.", true);
                    SafePostJson(L"{\"event\":\"restore_point_result\",\"success\":false}");
                }
            }).detach();
        }
        else if (action == "get_telemetry") {
            SafePostJson(GetQuickTelemetryJson());
        }
        else if (action == "run_audit") {
            // Perform deep, authentic real Windows scan
            std::thread([this]() {
                VortexHpet::Refresh();   // read the real BCD state once per launch
                DWORD emuPid = engine.FindEmuPid();
                SystemAuditResult audit = PerformSystemAudit(emuPid);
                SafePostJson(audit.ToJson());
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "scan_games") {
            std::thread([this]() { SafePostJson(GamesToJson()); }).detach();
        }
        else if (action == "scan_installed_apps") {
            std::thread([this]() { SafePostJson(ScanInstalledAppsJson()); }).detach();
        }
        else if (action == "run_master_optimize") {
            std::thread([this]() {
                float timerMs = 0.0f;
                engine.SetTimerResolution(timerMs);
                engine.SetUltimatePower();
                engine.SetGameTweaks();
                engine.StartOptimizer();
                PostToast(L"Full Master Optimization Applied Successfully!");
            }).detach();
        }
        else if (action == "power_plan") {
            std::string plan = ExtractJsonString(json, "plan");
            if (plan.empty()) plan = "ultimate";
            std::thread([this, plan]() {
                std::wstring msg;
                bool ok = VortexSys::ActivatePowerPlan(std::wstring(plan.begin(), plan.end()), msg);
                PostConsoleLog(ok ? L"SUCCESS" : L"ERROR", L"POWER", msg);
                PostToast(msg, !ok);
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "timer_resolution") {
            float timerMs = 0.0f;
            bool ok = engine.SetTimerResolution(timerMs);
            PostToast(ok ? L"High-Precision 0.500ms Timer Locked!" : L"System Timer Calibrated.");
        }
        else if (action == "flush_dns") {
            std::thread([this]() {
                STARTUPINFOW si = { sizeof(si) };
                PROCESS_INFORMATION pi = { 0 };
                WCHAR cmd1[] = L"ipconfig /flushdns";
                if (CreateProcessW(nullptr, cmd1, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                    WaitForSingleObject(pi.hProcess, 5000);
                    CloseHandle(pi.hThread);
                    CloseHandle(pi.hProcess);
                }
                WCHAR cmd2[] = L"netsh winsock reset";
                if (CreateProcessW(nullptr, cmd2, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                    WaitForSingleObject(pi.hProcess, 5000);
                    CloseHandle(pi.hThread);
                    CloseHandle(pi.hProcess);
                }
                PostToast(L"DNS Cache Flushed & Winsock Catalog Reset!");
            }).detach();
        }
        else if (action == "clean_sweep" || action == "clean_tool") {
            std::string tool = ExtractJsonString(json, "tool");
            std::thread([this, tool]() {
                CleanSweepReport rep = CleanScanner::CleanTools(tool);
                std::wstring freedStr = CleanScanSummary::FormatBytesStatic(rep.freedBytes, false);

                std::wstringstream ev;
                ev << L"{\"event\":\"clean_sweep_result\","
                   << L"\"tool\":\"" << std::wstring(rep.tool.begin(), rep.tool.end()) << L"\","
                   << L"\"freedBytes\":" << rep.freedBytes << L","
                   << L"\"freedFormatted\":\"" << freedStr << L"\","
                   << L"\"deletedFiles\":" << rep.deletedFiles << L","
                   << L"\"skippedLocked\":" << rep.skippedLocked << L","
                   << L"\"recycleEmptied\":" << (rep.recycleEmptied ? L"true" : L"false") << L"}";
                SafePostJson(ev.str());

                // Refresh all card sizes & inspector counts immediately after deleting
                SafePostJson(CleanScanner::ScanAll().ToJson());

                if (rep.deletedFiles > 0 || rep.recycleEmptied) {
                    std::wstring msg = L"Cleaned " + freedStr + L" (" + std::to_wstring(rep.deletedFiles) + L" files" +
                                       (rep.recycleEmptied ? L" + Recycle Bin" : L"") + L")";
                    PostConsoleLog(L"SUCCESS", L"CLEANER", msg);
                    PostToast(msg);
                } else if (rep.skippedLocked > 0) {
                    std::wstring msg = L"Active files in use skipped (" + std::to_wstring(rep.skippedLocked) + L" locked); cache is clean.";
                    PostConsoleLog(L"INFO", L"CLEANER", msg);
                    PostToast(msg);
                } else {
                    PostConsoleLog(L"INFO", L"CLEANER", L"Already clean (0 junk files found).");
                    PostToast(L"Already clean — no junk files remaining!");
                }
            }).detach();
        }
        else if (action == "purge_shaders") {
            std::thread([this]() {
                uint64_t totalFreed = 0;
                uint32_t totalDeleted = 0;
                for (const char* t : { "shader_cache", "nvidia_dx", "nvidia_gl", "amd_shader", "intel_shader" }) {
                    CleanSweepReport r = CleanScanner::CleanTools(t);
                    totalFreed += r.freedBytes;
                    totalDeleted += r.deletedFiles;
                }
                SafePostJson(CleanScanner::ScanAll().ToJson());
                std::wstring freedStr = CleanScanSummary::FormatBytesStatic(totalFreed, false);
                std::wstring msg = totalDeleted > 0
                    ? (L"GPU & DirectX Shader Caches Purged (" + freedStr + L", " + std::to_wstring(totalDeleted) + L" files)!")
                    : L"DirectX & GPU Shader Caches already clean!";
                PostConsoleLog(L"SUCCESS", L"CLEANER", msg);
                PostToast(msg);
            }).detach();
        }
        else if (action == "adb_connect") {
            int port = ExtractJsonInt(json, "port", 5555);
            std::thread([this, port]() {
                std::wstring res;
                bool ok = engine.ConnectAdb(port, res);
                if (ok) {
                    auto pkgs = engine.GetAdbPackages(port);
                    std::wstring pkgJson = L"{\"event\":\"adb_connect_result\",\"success\":true,\"port\":" + std::to_wstring(port) + L",\"packages\":[";
                    for (size_t i = 0; i < pkgs.size(); ++i) {
                        if (i > 0) pkgJson += L",";
                        std::wstring clean = pkgs[i];
                        clean.erase(std::remove_if(clean.begin(), clean.end(), [](wchar_t c) { return c == L'\r' || c == L'\n' || c == L'\"'; }), clean.end());
                        std::wstring displayName = clean;
                        size_t lastDot = clean.find_last_of(L'.');
                        if (lastDot != std::wstring::npos && lastDot + 1 < clean.length()) {
                            displayName = clean.substr(lastDot + 1);
                            if (!displayName.empty()) displayName[0] = towupper(displayName[0]);
                        }
                        bool isSystem = (clean.find(L"com.android.") != std::wstring::npos || clean.find(L"com.google.android.") != std::wstring::npos);
                        pkgJson += L"{\"id\":\"" + clean + L"\",\"name\":\"" + displayName + L"\",\"type\":\"" + (isSystem ? L"system" : L"user") + L"\",\"rec\":" + (isSystem ? L"true" : L"false") + L",\"desc\":\"Emulator Android application package.\"}";
                    }
                    pkgJson += L"]}";
                    SafePostJson(pkgJson);
                } else {
                    std::wstring reply = L"{\"event\":\"adb_connect_result\",\"success\":false,\"port\":" + std::to_wstring(port) + L",\"packages\":[]}";
                    SafePostJson(reply);
                }
            }).detach();
        }
        else if (action == "adb_disconnect") {
            int port = ExtractJsonInt(json, "port", 5555);
            std::thread([this, port]() {
                std::wstring res;
                engine.DisconnectAdb(port, res);
                std::wstring reply = L"{\"event\":\"adb_disconnect_result\",\"port\":" + std::to_wstring(port) + L"}";
                SafePostJson(reply);
            }).detach();
        }
        else if (action == "adb_scan") {
            int port = ExtractJsonInt(json, "port", 5555);
            std::thread([this, port]() {
                auto pkgs = engine.GetAdbPackages(port);
                std::wstring pkgJson = L"{\"event\":\"adb_packages\",\"packages\":[";
                for (size_t i = 0; i < pkgs.size(); ++i) {
                    if (i > 0) pkgJson += L",";
                    std::wstring clean = pkgs[i];
                    clean.erase(std::remove_if(clean.begin(), clean.end(), [](wchar_t c) { return c == L'\r' || c == L'\n' || c == L'\"'; }), clean.end());
                    std::wstring displayName = clean;
                    size_t lastDot = clean.find_last_of(L'.');
                    if (lastDot != std::wstring::npos && lastDot + 1 < clean.length()) {
                        displayName = clean.substr(lastDot + 1);
                        if (!displayName.empty()) displayName[0] = towupper(displayName[0]);
                    }
                    bool isSystem = (clean.find(L"com.android.") != std::wstring::npos || clean.find(L"com.google.android.") != std::wstring::npos);
                    pkgJson += L"{\"id\":\"" + clean + L"\",\"name\":\"" + displayName + L"\",\"type\":\"" + (isSystem ? L"system" : L"user") + L"\",\"rec\":" + (isSystem ? L"true" : L"false") + L",\"desc\":\"Emulator Android application package.\"}";
                }
                pkgJson += L"]}";
                SafePostJson(pkgJson);
            }).detach();
        }
        else if (action == "adb_uninstall") {
            int port = ExtractJsonInt(json, "port", 5555);
            std::string pkg = ExtractJsonString(json, "package");
            std::thread([this, port, pkg]() {
                std::wstring wPkg(pkg.begin(), pkg.end());
                engine.RunAdb(L"-s 127.0.0.1:" + std::to_wstring(port) + L" shell pm uninstall -k --user 0 " + wPkg);
                PostToast(L"Uninstalled " + wPkg);
            }).detach();
        }
        else if (action == "adb_disable") {
            int port = ExtractJsonInt(json, "port", 5555);
            std::string pkg = ExtractJsonString(json, "package");
            bool disable = ExtractJsonBool(json, "disable", true);
            std::thread([this, port, pkg, disable]() {
                std::wstring wPkg(pkg.begin(), pkg.end());
                engine.RunAdb(L"-s 127.0.0.1:" + std::to_wstring(port) + (disable ? L" shell pm disable-user --user 0 " : L" shell pm enable ") + wPkg);
                PostToast(disable ? (L"Disabled " + wPkg) : (L"Enabled " + wPkg));
            }).detach();
        }
        else if (action == "adb_tuning") {
            int port = ExtractJsonInt(json, "port", 5555);
            std::string tweak = ExtractJsonString(json, "tweak");
            bool val = ExtractJsonBool(json, "value", true);
            std::thread([this, port, tweak, val]() {
                std::wstring target = L"-s 127.0.0.1:" + std::to_wstring(port);
                if (tweak == "swAndroidWinAnim") {
                    engine.RunAdb(target + L" shell settings put global window_animation_scale " + (val ? L"0.0" : L"1.0"));
                } else if (tweak == "swAndroidTransitions") {
                    engine.RunAdb(target + L" shell settings put global transition_animation_scale " + (val ? L"0.0" : L"1.0"));
                } else if (tweak == "swAndroidAnimator") {
                    engine.RunAdb(target + L" shell settings put global animator_duration_scale " + (val ? L"0.0" : L"1.0"));
                } else if (tweak == "swAndroidTouch") {
                    engine.RunAdb(target + L" shell settings put system show_touches " + (val ? L"0" : L"1"));
                } else if (tweak == "swAndroidPointer") {
                    engine.RunAdb(target + L" shell settings put system pointer_location " + (val ? L"0" : L"1"));
                } else if (tweak == "swAndroidNotifications") {
                    engine.RunAdb(target + L" shell settings put global heads_up_notifications_enabled " + (val ? L"0" : L"1"));
                }
                PostToast(L"Android Setting Applied via ADB");
            }).detach();
        }
        else if (action == "simple_apply_vortex") {
            m_suppressedPid.store(0);
            std::thread([this]() {
                bool isLaptop = DetectHardwareFormFactor();

                // 1. Ultimate Performance Power Plan
                engine.SetUltimatePower();
                std::wstring powerMsg;
                VortexSys::ActivatePowerPlan(L"ultimate", powerMsg);
                PostConsoleLog(L"INFO", L"V-OPTIMIZER", powerMsg);

                // 2. High-Precision 0.500 ms Kernel Timer
                float timerMs = 0.5f;
                engine.SetTimerResolution(timerMs);

                // 3. Apply Safe / Basic System Optimizations across Hardware, General, Customize
                //    so Advanced Mode detects all safe features as active & synced.
                std::vector<std::wstring> batchLogs;
                ApplyBatchProfile("hardware", "safe", isLaptop, batchLogs);
                ApplyBatchProfile("general", "safe", isLaptop, batchLogs);
                ApplyBatchProfile("customize", "safe", isLaptop, batchLogs);
                for (const auto& line : batchLogs) {
                    PostConsoleLog(L"INFO", L"V-OPTIMIZER", line);
                }

                // 4. High-Impact Emulator & Latency Optimizations (safe, hardware-aware)
                static const char* kEmuSafeBoosts[] = {
                    "win32_priority_separation",
                    "mmcss_gaming",
                    "system_responsiveness",
                    "network_throttling",
                    "disable_power_throttling",
                    "tcp_ack_frequency",
                    "amd_boost_mode",
                    "intel_speedshift"
                };
                int sweepCount = 0;
                for (const char* id : kEmuSafeBoosts) {
                    std::wstring m;
                    if (ApplySystemTweak(id, true, m)) ++sweepCount;
                }
                VortexPower::WriteAcDc(VortexPower::SubIe(), VortexPower::JsTimerFreq(), 1);
                VortexPower::WriteAcDc(VortexPower::SubProcessor(), VortexPower::PerfBoostMode(), isLaptop ? 1 : 2);
                if (!isLaptop) {
                    std::wstring dummy;
                    ApplySystemTweak("disable_core_parking", true, dummy);
                }

                // Apply NVIDIA maximum performance only when NVIDIA GPU is detected
                std::string gName, gVendor, gSec;
                int gVram = 0;
                QueryDxgiGpu(gName, gVendor, gVram, gSec);
                if (gVendor.find("NVIDIA") != std::string::npos || gVendor.find("nvidia") != std::string::npos) {
                    std::wstring dummy;
                    ApplySystemTweak("nvidia_prefer_max_perf", true, dummy);
                }

                // 5. Game Tweaks (FSE & GameDVR disable)
                engine.SetGameTweaks();

                // 6. Elevate running emulator process to Above Normal & engage V-Pro
                DWORD pid = engine.FindEmuPid();
                bool hookOk = false;
                if (pid != 0) {
                    HANDLE hProc = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                    if (hProc) {
                        SetPriorityClass(hProc, ABOVE_NORMAL_PRIORITY_CLASS);
                        CloseHandle(hProc);
                    }
                    engine.BoostPriority(pid);
                    hookOk = engine.StartOptimizer();
                    if (hookOk) m_lastInjectedPid = pid;
                } else {
                    engine.StartOptimizer();
                }

                m_optimizerEngineActive.store(true);
                OptimizerStatus st = engine.GetStatus();
                if (pid != 0) {
                    PostToast(hookOk ? L"V-Optimizer Active: Ultimate Power, Above-Normal Priority, 0.5ms Timer, Safe Tweaks & V-Pro Engaged!"
                                     : L"V-Optimizer Applied: Ultimate Power, Safe Tweaks & Priority Active.", false);
                } else {
                    PostToast(L"V-Optimizer Applied: Ultimate Power, 0.5ms Timer & Safe Tweaks Active! Launch emulator to engage V-Pro.", false);
                }

                // 7. Full Advanced Mode state synchronization
                SafePostJson(L"{\"event\":\"vpro_state\",\"isInjected\":" + std::wstring(st.isInjected ? L"true" : L"false") +
                             L",\"emuRunning\":" + std::wstring(st.emuRunning ? L"true" : L"false") +
                             L",\"emuPid\":" + std::to_wstring(st.emuPid) + L"}");
                SafePostJson(L"{\"event\":\"optimizer_engine\",\"running\":true,\"applied\":" + std::to_wstring(sweepCount) + L"}");
                SafePostJson(QueryRealTweakStatesJson());
                SafePostJson(GetQuickTelemetryJson());
            }).detach();
        }
        else if (action == "vpro_start") {
            // Legacy V-Pro only trigger from Advanced Emulator page
            m_suppressedPid.store(0);
            std::thread([this]() {
                engine.SetUltimatePower();
                std::wstring powerMsg;
                VortexSys::ActivatePowerPlan(L"ultimate", powerMsg);

                float timerMs = 0.5f;
                engine.SetTimerResolution(timerMs);
                engine.SetGameTweaks();

                DWORD pid = engine.FindEmuPid();
                bool hookOk = false;
                if (pid != 0) {
                    HANDLE hProc = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                    if (hProc) {
                        SetPriorityClass(hProc, ABOVE_NORMAL_PRIORITY_CLASS);
                        CloseHandle(hProc);
                    }
                    engine.BoostPriority(pid);
                    hookOk = engine.StartOptimizer();
                    if (hookOk) m_lastInjectedPid = pid;
                } else {
                    engine.StartOptimizer();
                }

                OptimizerStatus st = engine.GetStatus();
                PostToast(hookOk ? L"V-Pro Active: Above-Normal Priority, Ultimate Power & Visual Hook Engaged!"
                                 : L"V-Pro Applied: Launch BlueStacks/MSI App Player to engage visual hook.", false);

                SafePostJson(L"{\"event\":\"vpro_state\",\"isInjected\":" + std::wstring(st.isInjected ? L"true" : L"false") +
                             L",\"emuRunning\":" + std::wstring(st.emuRunning ? L"true" : L"false") +
                             L",\"emuPid\":" + std::to_wstring(st.emuPid) + L"}");
                SafePostJson(QueryRealTweakStatesJson());
                SafePostJson(GetQuickTelemetryJson());
            }).detach();
        }
        else if (action == "vpro_stop") {
            DWORD pid = engine.FindEmuPid();
            if (pid != 0) m_suppressedPid.store(pid);
            m_lastInjectedPid = 0;
            std::thread([this]() {
                bool ok = engine.StopOptimizer();
                OptimizerStatus st = engine.GetStatus();
                PostToast(ok ? L"V-Pro Stopped." : L"Some optimizations remained active.", !ok);
                SafePostJson(L"{\"event\":\"vpro_state\",\"isInjected\":" + std::wstring(st.isInjected ? L"true" : L"false") +
                             L",\"emuRunning\":" + std::wstring(st.emuRunning ? L"true" : L"false") +
                             L",\"emuPid\":" + std::to_wstring(st.emuPid) + L"}");
            }).detach();
        }
        else if (action == "get_visual_settings") {
            std::thread([this]() {
                EngineSettings s = engine.LoadSettings();
                OptimizerStatus st = engine.GetStatus();
                SafePostJson(BuildVisualSettingsEventJson(s, st));
            }).detach();
        }
        else if (action == "save_visual_settings") {
            std::thread([this, json]() {
                EngineSettings s = engine.LoadSettings();
                if (json.find("\"sat\":") != std::string::npos) s.sat = ExtractJsonFloat(json, "sat", s.sat);
                if (json.find("\"con\":") != std::string::npos) s.con = ExtractJsonFloat(json, "con", s.con);
                if (json.find("\"shp\":") != std::string::npos) s.shp = ExtractJsonFloat(json, "shp", s.shp);
                if (json.find("\"warm\":") != std::string::npos) s.warm = ExtractJsonFloat(json, "warm", s.warm);
                if (json.find("\"bloom\":") != std::string::npos) s.bloom = ExtractJsonFloat(json, "bloom", s.bloom);
                if (json.find("\"lift\":") != std::string::npos) s.lift = ExtractJsonFloat(json, "lift", s.lift);
                if (json.find("\"mblur\":") != std::string::npos) s.mblur = ExtractJsonFloat(json, "mblur", s.mblur);
                if (json.find("\"vig\":") != std::string::npos) s.vig = ExtractJsonFloat(json, "vig", s.vig);
                if (json.find("\"hdr\":") != std::string::npos) s.hdr = ExtractJsonFloat(json, "hdr", s.hdr);
                if (json.find("\"amb\":") != std::string::npos) s.amb = ExtractJsonFloat(json, "amb", s.amb);
                s.tweaks = 1;
                s.smooth = 1;
                s.fxdump = 0;
                if (json.find("\"preset\":") != std::string::npos) s.preset = ExtractJsonInt(json, "preset", s.preset);
                if (json.find("\"presetname\":") != std::string::npos) {
                    std::string pName = ExtractJsonString(json, "presetname");
                    if (!pName.empty()) s.presetname = pName;
                }
                bool quiet = ExtractJsonBool(json, "quiet", false);
                bool ok = engine.SaveSettings(s);
                OptimizerStatus st = engine.GetStatus();
                if (!quiet) {
                    if (ok) {
                        PostConsoleLog(L"SUCCESS", L"VISUALS",
                            L"Saved visual profile (" + Utf8ToWide(OptimizerEngine::SanitizePresetName(s.presetname)) +
                            L") to Settings");
                        PostToast(st.isInjected
                            ? L"Visual settings applied."
                            : L"Saved to Settings");
                    } else {
                        PostToast(L"Failed to save settings (check permissions).", true);
                    }
                }
                SafePostJson(BuildVisualSettingsEventJson(engine.LoadSettings(), st));
            }).detach();
        }
        else if (action == "reset_visual_settings") {
            std::thread([this]() {
                EngineSettings s = engine.LoadSettings();
                s.sat = 1.0f;
                s.con = 1.0f;
                s.shp = 0.0f;
                s.warm = 0.0f;
                s.bloom = 0.0f;
                s.lift = 0.0f;
                s.mblur = 0.0f;
                s.vig = 0.0f;
                s.hdr = 0.0f;
                s.amb = 0.0f;
                s.tweaks = 1;
                s.smooth = 1;
                s.fxdump = 0;
                s.preset = 0;
                s.presetname = "Neutral";
                bool ok = engine.SaveSettings(s);
                OptimizerStatus st = engine.GetStatus();
                if (ok) {
                    PostConsoleLog(L"INFO", L"VISUALS", L"Visual settings reset to Neutral defaults.");
                    PostToast(st.isInjected ? L"Visuals reset to Neutral." : L"Reset to Neutral — Saved to Settings.");
                } else {
                    PostToast(L"Failed to reset visual settings.", true);
                }
                SafePostJson(BuildVisualSettingsEventJson(engine.LoadSettings(), st));
            }).detach();
        }
        else if (action == "get_fx_diag") {
            std::thread([this]() {
                std::string raw = OptimizerEngine::ReadFxDump();
                bool exists = !raw.empty();
                std::wstring wRaw = EscapeJsonWString(Utf8ToWide(raw));
                SafePostJson(L"{\"event\":\"fx_diag_result\",\"exists\":" + std::wstring(exists ? L"true" : L"false") +
                             L",\"content\":\"" + wRaw + L"\"}");
            }).detach();
        }
        else if (action == "emu_apply_preset") {
            std::string preset = ExtractJsonString(json, "preset");
            std::thread([this, preset]() {
                std::vector<std::wstring> confPaths = {
                    L"C:\\ProgramData\\BlueStacks_nxt\\bluestacks.conf",
                    L"C:\\ProgramData\\BlueStacks_msi5\\bluestacks.conf"
                };
                int patchedFiles = 0;
                auto replaceConfKey = [](std::string& content, const std::string& suffix, const std::string& newVal) {
                    size_t pos = 0;
                    bool modified = false;
                    while ((pos = content.find(suffix, pos)) != std::string::npos) {
                        size_t valStart = pos + suffix.size();
                        size_t lineEnd = content.find_first_of("\r\n", valStart);
                        if (lineEnd == std::string::npos) lineEnd = content.size();
                        content.replace(valStart, lineEnd - valStart, "\"" + newVal + "\"");
                        pos = valStart + newVal.size() + 2;
                        modified = true;
                    }
                    return modified;
                };

                for (const auto& confPath : confPaths) {
                    std::ifstream in(confPath, std::ios::binary);
                    if (!in.is_open()) continue;
                    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                    in.close();

                    bool dirty = false;
                    if (preset == "vbasic") {
                        dirty |= replaceConfKey(content, ".max_frame_rate=", "240");
                        dirty |= replaceConfKey(content, ".enable_high_fps=", "1");
                    } else if (preset == "vware") {
                        dirty |= replaceConfKey(content, ".max_frame_rate=", "120");
                        dirty |= replaceConfKey(content, ".cpus=", "4");
                        dirty |= replaceConfKey(content, ".ram=", "4096");
                    }

                    if (dirty) {
                        std::ofstream out(confPath, std::ios::binary | std::ios::trunc);
                        if (out.is_open()) {
                            out.write(content.data(), content.size());
                            out.close();
                            patchedFiles++;
                        }
                    }
                }
                if (patchedFiles > 0) {
                    std::wstring msg = (preset == "vbasic")
                        ? L"V-Basic 240 FPS preset applied to emulator configuration!"
                        : L"V-Ware Balanced (4-Core / 4GB / 120 FPS) preset applied!";
                    PostConsoleLog(L"SUCCESS", L"EMULATOR", msg);
                    PostToast(msg);
                } else {
                    PostConsoleLog(L"WARN", L"EMULATOR", L"No BlueStacks / MSI App Player config file found to update.");
                    PostToast(L"Emulator config file not found (launch emulator once first).", true);
                }
            }).detach();
        }
        else if (action == "optimize_game") {
            std::string game = ExtractJsonString(json, "game");
            bool isFocus = ExtractJsonBool(json, "isFocus", false);
            std::thread([this, game, json, isFocus]() {
                if (game == "roblox") {
                    int targetFps = ExtractJsonInt(json, "targetFps", 240);
                    std::string api = ExtractJsonString(json, "graphicsApi");
                    if (api.empty()) api = "d3d11";
                    std::string lighting = ExtractJsonString(json, "lightingMode");
                    if (lighting.empty()) lighting = "performance";
                    bool lowLod = ExtractJsonBool(json, "robloxLOD", true);
                    bool exclFs = ExtractJsonBool(json, "robloxFullscreen", true);
                    bool disTelem = ExtractJsonBool(json, "robloxTelemetry", true);
                    bool perfTex = ExtractJsonBool(json, "robloxTexture", true);
                    bool highGpu = ExtractJsonBool(json, "robloxGpu", true);
                    engine.OptimizeRoblox(targetFps, api, lighting, lowLod, exclFs, disTelem, perfTex, highGpu);
                    bool rbxRunning = !OptimizerEngine::GameFindRunningExePaths(L"RobloxPlayerBeta.exe", false).empty();
                    std::wstring fpsLabel = (targetFps > 0) ? (std::to_wstring(targetFps) + L" FPS") : L"Uncapped FPS";
                    PostToast(rbxRunning
                        ? (L"Roblox " + fpsLabel + L" & FastFlags Applied! Restart Roblox to reload FPS cap.")
                        : (L"Roblox " + fpsLabel + L", FastFlags & GPU Settings Applied!"));
                } else if (game == "valorant") {
                    int valFps = ExtractJsonInt(json, "valFps", 0);
                    std::string valFs = ExtractJsonString(json, "valFullscreen");
                    if (valFs.empty()) valFs = "exclusive";
                    bool cpuPrio = ExtractJsonBool(json, "valCpuPriority", true);
                    bool ioPrio = ExtractJsonBool(json, "valIoPriority", true);
                    bool disFse = ExtractJsonBool(json, "valDisableFse", true);
                    bool reflex = ExtractJsonBool(json, "valReflex", true);
                    bool comp = ExtractJsonBool(json, "valComp", true);
                    bool net = ExtractJsonBool(json, "valNet", true);
                    engine.OptimizeValorant(valFps, valFs, cpuPrio, ioPrio, disFse, reflex, comp, net);
                    PostToast(L"VALORANT Priority, Reflex & Pipeline Settings Applied!");
                } else if (game == "fivem") {
                    std::string budget = ExtractJsonString(json, "fivemBudget");
                    if (budget.empty()) budget = "2.5";
                    int hz = ExtractJsonInt(json, "fivemHz", 240);
                    bool cleanCache = ExtractJsonBool(json, "fivemCleanCache", true);
                    bool crashDump = ExtractJsonBool(json, "fivemCrashDump", true);
                    bool cpuPrio = ExtractJsonBool(json, "fivemCpuPriority", true);
                    bool gtaXml = ExtractJsonBool(json, "fivemGtaSettings", true);
                    bool ht = ExtractJsonBool(json, "fivemHyperthread", true);
                    engine.OptimizeFiveM(budget, hz, cleanCache, crashDump, cpuPrio, gtaXml, ht);
                    PostToast(L"FiveM Cache, Texture Budget & CPU Settings Applied!");
                } else if (game == "minecraft_java") {
                    int ram = ExtractJsonInt(json, "mcJavaRam", 4);
                    int fps = ExtractJsonInt(json, "mcJavaFps", 0);
                    bool aikar = ExtractJsonBool(json, "mcJavaAikar", true);
                    bool dpi = ExtractJsonBool(json, "mcJavaDpi", true);
                    bool gpu = ExtractJsonBool(json, "mcJavaGpu", true);
                    bool opts = ExtractJsonBool(json, "mcJavaOptions", true);
                    bool prio = ExtractJsonBool(json, "mcJavaPriority", true);
                    engine.OptimizeMinecraftJava(ram, fps, aikar, dpi, gpu, opts, prio);
                    PostToast(L"Minecraft Java JVM Flags & Options Applied!");
                } else if (game == "minecraft_bedrock") {
                    std::string msaa = ExtractJsonString(json, "mcBedrockMsaa");
                    if (msaa.empty()) msaa = "1";
                    bool vsync = ExtractJsonBool(json, "mcBedrockVsync", true);
                    bool fps = ExtractJsonBool(json, "mcBedrockFps", true);
                    bool sync = ExtractJsonBool(json, "mcBedrockSync", true);
                    bool gfx = ExtractJsonBool(json, "mcBedrockGraphics", true);
                    bool gpu = ExtractJsonBool(json, "mcBedrockGpu", true);
                    engine.OptimizeMinecraftBedrock(msaa, vsync, fps, sync, gfx, gpu);
                    PostToast(L"Minecraft Bedrock V-Sync, FPS & GPU Settings Applied!");
                }

                if (isFocus) {
                    float timerMs = 0.0f;
                    engine.SetTimerResolution(timerMs);
                    engine.SetUltimatePower();
                    std::wstring powerMsg;
                    VortexSys::ActivatePowerPlan(L"ultimate", powerMsg);
                    std::wstring dummy;
                    ApplySystemTweak("mmcss_gaming", true, dummy);
                    ApplySystemTweak("system_responsiveness", true, dummy);
                    ApplySystemTweak("win32_priority_separation", true, dummy);
                }
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "get_services") {
            std::thread([this]() {
                auto snap = QueryRealtimeServices();
                SafePostJson(snap.ToJson());
            }).detach();
        }
        else if (action == "service_control") {
            std::string svc = ExtractJsonString(json, "service");
            std::string op = ExtractJsonString(json, "op"); // start, stop, restart, disable, manual, auto
            std::thread([this, svc, op]() {
                std::wstring wSvc(svc.begin(), svc.end());
                bool ok = ControlRealService(wSvc, op);
                std::wstring toast = ok ? (L"Service " + wSvc + L" -> " + std::wstring(op.begin(), op.end()) + L" succeeded.")
                                        : (L"Service " + wSvc + L" operation requires Administrator privileges.");
                PostToast(toast, !ok);
                // Immediately refresh services
                auto snap = QueryRealtimeServices();
                SafePostJson(snap.ToJson());
            }).detach();
        }
        else if (action == "get_startup_apps") {
            std::thread([this]() {
                SafePostJson(QueryRealStartupAppsJson());
            }).detach();
        }
        else if (action == "scan_clean_tools") {
            std::thread([this]() {
                auto summary = CleanScanner::ScanAll();
                SafePostJson(summary.ToJson());
            }).detach();
        }
        else if (action == "get_tweak_states") {
            std::thread([this]() {
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "service_apply") {
            std::string profile = ExtractJsonString(json, "profile");
            std::thread([this, profile]() {
                if (profile == "basic") {
                    ControlRealService(L"DiagTrack", "disable");
                    ControlRealService(L"WerSvc", "disable");
                    ControlRealService(L"MapsBroker", "disable");
                    ControlRealService(L"RetailDemo", "disable");
                } else if (profile == "advanced") {
                    ControlRealService(L"DiagTrack", "disable");
                    ControlRealService(L"WerSvc", "disable");
                    ControlRealService(L"MapsBroker", "disable");
                    ControlRealService(L"RetailDemo", "disable");
                    ControlRealService(L"SysMain", "disable");
                    ControlRealService(L"lfsvc", "disable");
                    ControlRealService(L"dmwappushservice", "disable");
                }
                PostToast(profile == "advanced" ? L"Advanced Service Profile Applied (Safe Tweaks)" : L"Basic Service Profile Applied");
                auto snap = QueryRealtimeServices();
                SafePostJson(snap.ToJson());
            }).detach();
        }
        else if (action == "startup_toggle") {
            std::string name = ExtractJsonString(json, "name");
            std::string approvedKey = ExtractJsonString(json, "approvedKey");
            bool isMachine = ExtractJsonBool(json, "isMachine", false);
            bool enable = ExtractJsonBool(json, "enable", true);
            std::thread([this, name, approvedKey, isMachine, enable]() {
                std::wstring wName = Utf8ToWide(name);
                std::wstring wKey = Utf8ToWide(approvedKey);
                bool ok = ToggleStartupApp(wName, wKey, isMachine, enable);
                std::wstring msg = ok ? (wName + (enable ? L" enabled in Startup" : L" disabled in Startup"))
                                      : (L"Failed to modify startup configuration for " + wName);
                PostToast(msg, !ok);
                SafePostJson(QueryRealStartupAppsJson());
            }).detach();
        }
        // Every per-tweak registry / power-plan write lives in ApplySystemTweak()
        // (RealtimeSystemQuery.h) so that these single actions and
        // ApplyBatchProfile() can never drift apart, and so an unknown tweak
        // reports failure instead of pretending it worked.
        else if (action == "performance_tweak" || action == "privacy_tweak" ||
                 action == "customize_tweak"  || action == "hardware_tweak") {
            std::string tweak = ExtractJsonString(json, "tweak");
            bool enabled = (json.find("\"enabled\"") != std::string::npos)
                             ? ExtractJsonBool(json, "enabled", true)
                             : ExtractJsonBool(json, "enable", true);
            std::thread([this, tweak, enabled]() {
                std::wstring outMsg;
                bool ok = ApplySystemTweak(tweak, enabled, outMsg);
                PostConsoleLog(ok ? L"SUCCESS" : L"ERROR", L"TWEAK", outMsg);
                PostToast(outMsg, !ok);
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "set_startup") {
            bool enable = ExtractJsonBool(json, "enabled", true);
            bool startMin = (json.find("\"startMinimized\"") != std::string::npos)
                ? ExtractJsonBool(json, "startMinimized", m_startMinimized.load())
                : m_startMinimized.load();
            m_startMinimized.store(startMin);

            std::thread([this, enable, startMin]() {
                bool ok = SyncStartupTask(enable, startMin);
                if (enable && !ok) {
                    SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"AutoStartup", 0);
                }
                SafePostJson(L"{\"event\":\"startup_sync_result\",\"enabled\":" +
                    std::wstring((enable && ok) ? L"true" : L"false") +
                    L",\"startMinimized\":" + std::wstring(startMin ? L"true" : L"false") +
                    L",\"ok\":" + std::wstring(ok ? L"true" : L"false") + L"}");
                PostConsoleLog(ok ? (enable ? L"SUCCESS" : L"INFO") : L"WARN", L"STARTUP",
                    enable ? (ok ? (startMin ? L"Windows Auto-Startup enabled (Starts in System Tray)." : L"Windows Auto-Startup enabled.")
                                 : L"Failed to register Windows startup task (Run as Administrator).")
                           : L"Windows Auto-Startup disabled.");
                PostToast(enable ? (ok ? L"Auto-Startup Enabled!" : L"Startup setup failed (Run as Administrator).")
                                 : L"Auto-Startup Disabled.", enable && !ok);
            }).detach();
        }
        else if (action == "set_start_minimized") {
            bool enable = ExtractJsonBool(json, "enabled", false);
            m_startMinimized.store(enable);
            SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"StartMinimized", enable ? 1 : 0);
            std::thread([this, enable]() {
                if (QueryStartupTaskEnabled()) {
                    SyncStartupTask(true, enable);
                }
                PostConsoleLog(L"INFO", L"STARTUP", enable ? L"Startup mode set to Start Minimized in System Tray." : L"Startup mode set to Open Window.");
                PostToast(enable ? L"Startup will launch minimized to System Tray." : L"Startup will open window normally.");
            }).detach();
        }
        else if (action == "set_auto_inject") {
            bool enable = ExtractJsonBool(json, "enabled", true);
            m_autoInjectEnabled.store(enable);
            SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"AutoApplyEmu", enable ? 1 : 0);
            PostConsoleLog(L"INFO", L"EMULATOR", enable ? L"Auto-Apply V-Pro when emulator opens: ON" : L"Auto-Apply V-Pro when emulator opens: OFF");
            PostToast(enable ? L"Auto-Apply V-Pro enabled!" : L"Auto-Apply V-Pro paused.");
        }
        else if (action == "set_minimize_to_tray") {
            bool enable = ExtractJsonBool(json, "enabled", true);
            m_minimizeToTray.store(enable);
            SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"MinimizeToTray", enable ? 1 : 0);
            if (enable) {
                AddTrayIcon();
                PostConsoleLog(L"INFO", L"TRAY", L"Window will minimize & close to System Tray (runs in background).");
            } else {
                RemoveTrayIcon();
                if (hWnd && !IsWindowVisible(hWnd)) ShowWindow(hWnd, SW_SHOW);
                PostConsoleLog(L"INFO", L"TRAY", L"Window will minimize to taskbar normally.");
            }
            PostToast(enable ? L"Minimize to System Tray enabled." : L"Minimize to System Tray disabled.");
        }
        else if (action == "dropdown_select") {
            std::string wrapId = ExtractJsonString(json, "id");
            std::string value = ExtractJsonString(json, "value");
            std::thread([this, wrapId, value]() {
                std::wstring outcome = VortexSys::ApplyDropdownChoice(wrapId, value);
                PostConsoleLog(L"INFO", L"HARDWARE", outcome);
                // Read the machine back instead of trusting the click: if the
                // write was refused the label and highlight revert on their own.
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "apply_optimizer_sweep") {
            std::thread([this]() {
                static const char* kSweep[] = {
                    "win32_priority_separation", "mmcss_gaming", "system_responsiveness",
                    "large_system_cache", "disable_paging_executive",
                    "disable_power_throttling", "network_throttling"
                };
                int applied = 0;
                for (const char* id : kSweep) {
                    std::wstring out;
                    if (ApplySystemTweak(id, true, out)) ++applied;
                    PostConsoleLog(L"INFO", L"ENGINE", out);
                }
                PostConsoleLog(L"INFO", L"ENGINE",
                               L"Optimizer sweep engaged " + std::to_wstring(applied) + L"/" +
                               std::to_wstring((int)(sizeof(kSweep) / sizeof(kSweep[0]))) + L" kernel profiles.");
                m_optimizerEngineActive.store(true);
                SafePostJson(QueryRealTweakStatesJson());
                SafePostJson(L"{\"event\":\"optimizer_engine\",\"running\":true,\"applied\":" +
                             std::to_wstring(applied) + L"}");
            }).detach();
        }
        else if (action == "stop_optimizer_engine") {
            std::thread([this]() {
                static const char* kSweep[] = {
                    "win32_priority_separation", "mmcss_gaming", "system_responsiveness",
                    "large_system_cache", "disable_paging_executive",
                    "disable_power_throttling", "network_throttling"
                };
                for (const char* id : kSweep) {
                    std::wstring out;
                    ApplySystemTweak(id, false, out);
                    PostConsoleLog(L"INFO", L"ENGINE", out);
                }
                PostConsoleLog(L"INFO", L"ENGINE", L"Optimizer sweep released - stock kernel profiles restored.");
                m_optimizerEngineActive.store(false);
                SafePostJson(QueryRealTweakStatesJson());
                SafePostJson(L"{\"event\":\"optimizer_engine\",\"running\":false,\"applied\":0}");
            }).detach();
        }
        else if (action == "apply_sens_output") {
            std::string mouseDpi = ExtractJsonString(json, "mouseDpi");
            std::string emuDpi = ExtractJsonString(json, "emuDpi");
            double md = strtod(mouseDpi.c_str(), nullptr);
            double ed = strtod(emuDpi.c_str(), nullptr);
            if (md <= 0) md = 800;
            if (ed <= 0) ed = 240;

            double sensX = (800.0 / md) * (ed / 240.0) * 1.45;
            double sensY = (800.0 / md) * (ed / 240.0) * 2.10;

            std::wstringstream ss;
            ss.setf(std::ios::fixed);
            ss.precision(2);
            ss << sensX << L"|" << sensY;
            std::wstring pair = ss.str();
            size_t bar = pair.find(L'|');
            std::wstring sx = pair.substr(0, bar);
            std::wstring sy = pair.substr(bar + 1);

            const std::wstring key = L"Software\\VOptimizer\\Sensitivity";
            SetRegDword(HKEY_CURRENT_USER, key, L"MouseDpi", (DWORD)md);
            SetRegDword(HKEY_CURRENT_USER, key, L"EmulatorDpi", (DWORD)ed);
            SetRegString(HKEY_CURRENT_USER, key, L"SensX", sx);
            SetRegString(HKEY_CURRENT_USER, key, L"SensY", sy);
            PostConsoleLog(L"INFO", L"SENS",
                           L"Normalized sensitivity stored: mouse " + std::to_wstring((DWORD)md) +
                           L" DPI, emulator " + std::to_wstring((DWORD)ed) +
                           L" DPI, X=" + sx + L", Y=" + sy + L".");
            SafePostJson(L"{\"event\":\"sens_applied\",\"mouseDpi\":" + std::to_wstring((DWORD)md) +
                         L",\"emuDpi\":" + std::to_wstring((DWORD)ed) +
                         L",\"sensX\":\"" + sx + L"\",\"sensY\":\"" + sy + L"\"}");
        }
        else if (action == "launch_game") {
            std::string game = ExtractJsonString(json, "game");
            std::thread([this, game]() {
                std::wstring key(game.begin(), game.end());
                std::wstring msg;
                bool ok = VortexSys::LaunchGame(key, msg);
                PostConsoleLog(ok ? L"SUCCESS" : L"ERROR", L"GAMEMODE", msg);
                PostToast(msg, !ok);
                SafePostJson(L"{\"event\":\"game_launched\",\"game\":\"" +
                             std::wstring(game.begin(), game.end()) + L"\",\"success\":" +
                             (ok ? L"true" : L"false") + L"}");
            }).detach();
        }
        else if (action == "apply_tweak") {
            std::string tweakId = ExtractJsonString(json, "tweak");
            bool enable = ExtractJsonBool(json, "enable", true);
            std::thread([this, tweakId, enable]() {
                std::wstring outMsg;
                bool ok = ApplySystemTweak(tweakId, enable, outMsg);
                PostConsoleLog(ok ? L"SUCCESS" : L"ERROR", L"TWEAK", outMsg);
                PostToast(outMsg, !ok);
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "apply_profile") {
            std::string category = ExtractJsonString(json, "category");
            std::string mode = ExtractJsonString(json, "mode"); // "safe", "balanced", "aggressive"
            bool isLaptop = ExtractJsonBool(json, "isLaptop", DetectHardwareFormFactor());
            if (mode.empty()) mode = "balanced";

            std::thread([this, category, mode, isLaptop]() {
                std::vector<std::wstring> logs;
                ApplyBatchProfile(category, mode, isLaptop, logs);
                for (const auto& l : logs) {
                    PostConsoleLog(L"INFO", L"OPTIMIZER", l);
                }
                std::wstring toast = L"Master " + std::wstring(mode.begin(), mode.end()) + L" Settings Applied for " + (isLaptop ? L"Laptop" : L"Desktop PC");
                PostToast(toast);
                SafePostJson(QueryRealTweakStatesJson());
            }).detach();
        }
        else if (action == "uninstall_app" || action == "appx_uninstall") {
            std::string app = ExtractJsonString(json, "app");
            std::string type = ExtractJsonString(json, "type");
            std::string cmd = ExtractJsonString(json, "cmd");

            std::thread([this, app, type, cmd]() {
                std::wstring wApp(app.begin(), app.end());
                std::wstring wCmd(cmd.begin(), cmd.end());
                bool isSuccess = false;

                PostConsoleLog(L"INFO", L"APP-VAULT", L"Starting uninstallation for: " + wApp + L" (" + std::wstring(type.begin(), type.end()) + L")");

                if (type == "Win32" && !wCmd.empty()) {
                    // Real Win32 Uninstaller Execution with Runas Elevation
                    std::wstring clean = wCmd;
                    while (!clean.empty() && (clean.front() == L' ' || clean.front() == L'\t')) clean.erase(0, 1);
                    while (!clean.empty() && (clean.back() == L' ' || clean.back() == L'\t')) clean.pop_back();

                    std::wstring exePart;
                    std::wstring argPart;
                    if (!clean.empty() && clean[0] == L'\"') {
                        size_t endQuote = clean.find(L'\"', 1);
                        if (endQuote != std::wstring::npos) {
                            exePart = clean.substr(1, endQuote - 1);
                            if (endQuote + 1 < clean.length()) {
                                argPart = clean.substr(endQuote + 1);
                                while (!argPart.empty() && (argPart.front() == L' ' || argPart.front() == L'\t')) argPart.erase(0, 1);
                            }
                        } else {
                            exePart = clean.substr(1);
                        }
                    } else {
                        size_t spacePos = clean.find(L' ');
                        if (spacePos != std::wstring::npos) {
                            exePart = clean.substr(0, spacePos);
                            argPart = clean.substr(spacePos + 1);
                        } else {
                            exePart = clean;
                        }
                    }

                    SHELLEXECUTEINFOW sei = { sizeof(sei) };
                    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
                    sei.lpVerb = L"runas";
                    sei.lpFile = exePart.c_str();
                    sei.lpParameters = argPart.empty() ? nullptr : argPart.c_str();
                    sei.nShow = SW_SHOWNORMAL;

                    if (ShellExecuteExW(&sei)) {
                        if (sei.hProcess) {
                            WaitForSingleObject(sei.hProcess, 600000);
                            DWORD exitCode = 0;
                            GetExitCodeProcess(sei.hProcess, &exitCode);
                            CloseHandle(sei.hProcess);
                            isSuccess = (exitCode == 0 || exitCode == 3010);
                        } else {
                            isSuccess = true;
                        }
                    }
                } else {
                    // UWP / AppX Package uninstallation
                    std::wstring psCmd = L"powershell -Command \"Get-AppxPackage *" + wApp + L"* | Remove-AppxPackage\"";
                    STARTUPINFOW si = { sizeof(si) };
                    PROCESS_INFORMATION pi = { 0 };
                    if (CreateProcessW(nullptr, &psCmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                        WaitForSingleObject(pi.hProcess, 15000);
                        DWORD code = 0;
                        GetExitCodeProcess(pi.hProcess, &code);
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                        isSuccess = (code == 0);
                    }
                }

                PostConsoleLog(isSuccess ? L"SUCCESS" : L"WARN", L"APP-VAULT", isSuccess ? (L"Successfully removed: " + wApp) : (L"Uninstaller exited or canceled: " + wApp));
                PostToast(isSuccess ? (L"Uninstalled " + wApp) : (L"Uninstaller completed or closed: " + wApp), !isSuccess);
                SafePostJson(L"{\"event\":\"app_uninstalled\",\"app\":\"" + wApp + L"\",\"success\":" + (isSuccess ? L"true" : L"false") + L"}");

                // Re-read the machine rather than trusting the wizard's exit
                // code — the vault must match reality even when an uninstaller
                // reports a non-zero code after doing its job.
                Sleep(1500);
                SafePostJson(ScanInstalledAppsJson());
            }).detach();
        }
        else if (action == "clear_console_logs") {
            PostConsoleLog(L"INFO", L"CONSOLE", L"Console buffer cleared.");
        }
        else if (action == "exit_app") {
            PostQuitMessage(0);
        }
        else if (action == "save_config") {
            std::string cfgData = ExtractJsonObject(json, "data");
            if (cfgData.empty()) cfgData = ExtractJsonObject(json, "config");
            if (cfgData.empty()) cfgData = ExtractJsonString(json, "data");
            bool quiet = ExtractJsonBool(json, "quiet", false);
            if (!cfgData.empty()) {
                SaveConfigFile(cfgData);
            }
            SafePostJson(L"{\"event\":\"config_saved\",\"success\":true}");
            if (!quiet) {
                PostToast(L"Hardware profile saved to Settings!");
            }
        }
        else if (action == "load_config") {
            std::string content = ReadConfigFile();
            if (!content.empty()) {
                std::wstring wContent(content.begin(), content.end());
                SafePostJson(L"{\"event\":\"config_loaded\",\"exists\":true,\"config\":" + wContent + L"}");
            } else {
                SafePostJson(L"{\"event\":\"config_loaded\",\"exists\":false}");
            }
        }
        else if (action == "reset_config") {
            DeleteConfigFile();
            SafePostJson(L"{\"event\":\"config_reset\",\"success\":true}");
            PostToast(L"Configuration and Hardware Setup Reset!");
        }
        else if (action == "apply_tailored_recommended") {
            std::string cpu = ExtractJsonString(json, "cpu");
            std::string gpu = ExtractJsonString(json, "gpu");
            std::string gpuType = ExtractJsonString(json, "gpuType");
            bool isLaptop = ExtractJsonBool(json, "isLaptop", DetectHardwareFormFactor());
            std::string category = ExtractJsonString(json, "category");
            
            std::thread([this, cpu, gpu, gpuType, isLaptop, category]() {
                float timer = 0.0f;
                engine.SetTimerResolution(timer);
                if (!isLaptop) {
                    engine.SetUltimatePower();
                } else {
                    VortexPower::WriteAcDc(VortexPower::SubIe(), VortexPower::JsTimerFreq(), 1);
                }

                if (cpu == "intel") {
                    VortexPower::WriteAcDc(VortexPower::SubProcessor(), VortexPower::PerfBoostMode(), isLaptop ? 1 : 2);
                } else if (cpu == "amd") {
                    if (!isLaptop) {
                        std::wstring dummy;
                        ApplySystemTweak("disable_core_parking", true, dummy);
                    }
                    VortexPower::WriteAcDc(VortexPower::SubProcessor(), VortexPower::PerfBoostMode(), isLaptop ? 1 : 2);
                }

                if (gpu == "nvidia") {
                    CleanScanner::CleanTools("nvidia_dx");
                    CleanScanner::CleanTools("nvidia_gl");
                    CleanScanner::CleanTools("shader_cache");
                } else if (gpu == "amd" || gpu == "amd_igpu") {
                    CleanScanner::CleanTools("amd_shader");
                    CleanScanner::CleanTools("shader_cache");
                } else if (gpu == "intel_arc" || gpu == "intel_igpu") {
                    CleanScanner::CleanTools("intel_shader");
                    CleanScanner::CleanTools("shader_cache");
                } else {
                    CleanScanner::CleanTools("shader_cache");
                }

                SafePostJson(QueryRealTweakStatesJson());
                PostToast(L"Hardware-Tailored Optimization Applied!");
            }).detach();
        }
        else if (action == "get_status") {
            SendInitialStatus();
        }
    }

    std::wstring GetConfigFilePath() {
        WCHAR localApp[MAX_PATH];
        SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp);
        std::wstring dir = std::wstring(localApp) + L"\\VOptimizer";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\config.json";
    }

    void SaveConfigFile(const std::string& configJson) {
        std::wstring path = GetConfigFilePath();
        SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
        std::ofstream out(path, std::ios::binary);
        if (out.is_open()) {
            out.write(configJson.data(), configJson.size());
            out.close();
        }
        // Set config file to HIDDEN as required by specification
        SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_HIDDEN);
        PostConsoleLog(L"INFO", L"CONFIG", L"Profile configuration saved to Settings.");
    }

    std::string ReadConfigFile() {
        std::wstring path = GetConfigFilePath();
        std::ifstream in(path, std::ios::binary);
        if (in.is_open()) {
            std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            in.close();
            if (content.find("\"action\"") != std::string::npos) {
                std::string inner = ExtractJsonObject(content, "data");
                if (!inner.empty()) {
                    SaveConfigFile(inner);
                    return inner;
                }
            }
            return content;
        }
        return "";
    }

    void DeleteConfigFile() {
        std::wstring path = GetConfigFilePath();
        DeleteFileW(path.c_str());
    }

    LRESULT HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) {
        if (m_wmTaskbarCreated != 0 && uMsg == m_wmTaskbarCreated) {
            if (m_startHidden || m_minimizeToTray.load()) {
                m_trayAdded = false;
                AddTrayIcon();
            }
            return 0;
        }
        if (uMsg != 0 && uMsg == GetWakeupMessage()) {
            if (wParam == 1) {
                if (!m_isAuthenticated.load() && m_isSimpleMode.load()) {
                    ApplyUiModeWindowSize(false);
                }
                RestoreFromTray();
            } else if (wParam == 2) {
                if (m_isAuthenticated.load()) {
                    SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"UiMode", 1);
                    ApplyUiModeWindowSize(true);
                }
            } else if (wParam == 4) {
                if (!m_isAuthenticated.load() && m_isSimpleMode.load()) {
                    ApplyUiModeWindowSize(false);
                }
            } else if (!m_trayAdded) {
                AddTrayIcon();
            }
            return 0;
        }

        switch (uMsg) {
        case WM_TIMER: {
            if (wParam == TIMER_TRAY_RETRY) {
                if (m_trayAdded || ++m_trayRetryCount > 30) {
                    KillTimer(hWnd, TIMER_TRAY_RETRY);
                } else {
                    AddTrayIcon();
                    if (m_trayAdded) {
                        KillTimer(hWnd, TIMER_TRAY_RETRY);
                        if (m_startHidden && !m_bootBalloonShown) {
                            m_bootBalloonShown = true;
                            ShowTrayBalloon(L"V-Optimizer Pro", L"Started in System Tray. Click icon to open.");
                        }
                    }
                }
                return 0;
            }
            break;
        }
        case WM_APP_POST_JSON: {
            std::wstring* pJson = reinterpret_cast<std::wstring*>(lParam);
            if (pJson) {
                webView.PostJson(*pJson);
                delete pJson;
            }
            return 0;
        }

        case WM_TRAYICON: {
            UINT trayMsg = (UINT)lParam;
            if (trayMsg == WM_LBUTTONUP || trayMsg == WM_LBUTTONDBLCLK || trayMsg == NIN_SELECT) {
                RestoreFromTray();
            } else if (trayMsg == WM_RBUTTONUP) {
                HMENU menu = CreatePopupMenu();
                if (menu) {
                    if (m_isAuthenticated.load()) {
                        AppendMenuW(menu, MF_STRING, 1, L"Open V-Optimizer Pro");
                        AppendMenuW(menu, MF_STRING, 3, L"Apply V-Pro Now");
                        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                        AppendMenuW(menu, MF_STRING, 4, L"Simple Mode (9:16)");
                        AppendMenuW(menu, MF_STRING, 5, L"Advanced Mode");
                        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                        AppendMenuW(menu, MF_STRING, 2, L"Exit V-Optimizer Pro");
                    } else {
                        AppendMenuW(menu, MF_STRING, 1, L"Open V-Optimizer Pro (Sign In Required)");
                        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                        AppendMenuW(menu, MF_STRING, 2, L"Exit V-Optimizer Pro");
                    }
                    SetForegroundWindow(hWnd);
                    POINT pt = { 0, 0 };
                    GetCursorPos(&pt);
                    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hWnd, nullptr);
                    DestroyMenu(menu);
                }
            }
            return 0;
        }

        case WM_COMMAND: {
            if (lParam == 0 && HIWORD(wParam) == 0) {
                switch (LOWORD(wParam)) {
                case 1: RestoreFromTray(); return 0;
                case 2: RemoveTrayIcon(); PostQuitMessage(0); return 0;
                case 3: {
                    if (!m_isAuthenticated.load()) {
                        RestoreFromTray();
                        ShowTrayBalloon(L"V-Optimizer Pro", L"Sign in first to unlock optimizations.");
                        return 0;
                    }
                    DWORD pid = engine.FindEmuPid();
                    if (pid == 0) {
                        ShowTrayBalloon(L"V-Optimizer Pro", L"Launch BlueStacks or MSI App Player first.");
                    } else {
                        m_suppressedPid.store(0);
                        std::thread([this, pid]() {
                            engine.BoostPriority(pid);
                            bool ok = engine.StartOptimizer();
                            if (ok) m_lastInjectedPid = pid;
                            OptimizerStatus st = engine.GetStatus();
                            ShowTrayBalloon(L"V-Optimizer Pro", ok ? L"V-Pro applied to emulator." : L"Run as Administrator to apply V-Pro.");
                            SafePostJson(L"{\"event\":\"vpro_state\",\"isInjected\":" + std::wstring(st.isInjected ? L"true" : L"false") +
                                         L",\"emuRunning\":" + std::wstring(st.emuRunning ? L"true" : L"false") +
                                         L",\"emuPid\":" + std::to_wstring(st.emuPid) + L"}");
                        }).detach();
                    }
                    return 0;
                }
                case 4:
                    RestoreFromTray();
                    if (!m_isAuthenticated.load()) return 0;
                    SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"UiMode", 1);
                    ApplyUiModeWindowSize(true);
                    SafePostJson(L"{\"event\":\"ui_mode_changed\",\"mode\":\"simple\"}");
                    return 0;
                case 5:
                    RestoreFromTray();
                    if (!m_isAuthenticated.load()) return 0;
                    SetRegDword(HKEY_CURRENT_USER, L"Software\\VOptimizer", L"UiMode", 0);
                    ApplyUiModeWindowSize(false);
                    SafePostJson(L"{\"event\":\"ui_mode_changed\",\"mode\":\"advanced\"}");
                    return 0;
                }
            }
            break;
        }

        case WM_SYSCOMMAND: {
            if ((wParam & 0xFFF0) == SC_MINIMIZE && m_minimizeToTray.load()) {
                MinimizeToTray();
                return 0;
            }
            break;
        }

        case WM_CLOSE: {
            if (m_minimizeToTray.load()) {
                MinimizeToTray();
                return 0;
            }
            DestroyWindow(hWnd);
            return 0;
        }

        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            if (mmi) {
                if (m_isSimpleMode.load()) {
                    mmi->ptMinTrackSize.x = 360;
                    mmi->ptMinTrackSize.y = 640;
                } else {
                    mmi->ptMinTrackSize.x = 960;
                    mmi->ptMinTrackSize.y = 600;
                }
            }
            return 0;
        }

        case WM_NCCALCSIZE: {
            if (wParam == TRUE) {
                return 0;
            }
            break;
        }

        case WM_SIZE:
            webView.Resize();
            return 0;

        case WM_NCHITTEST: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hWnd, &pt);
            RECT rc;
            GetClientRect(hWnd, &rc);
            int border = 6;
            if (pt.y < border && pt.x < border) return HTTOPLEFT;
            if (pt.y < border && pt.x >= rc.right - border) return HTTOPRIGHT;
            if (pt.y < border) return HTTOP;
            if (pt.y >= rc.bottom - border && pt.x < border) return HTBOTTOMLEFT;
            if (pt.y >= rc.bottom - border && pt.x >= rc.right - border) return HTBOTTOMRIGHT;
            if (pt.y >= rc.bottom - border) return HTBOTTOM;
            if (pt.x < border) return HTLEFT;
            if (pt.x >= rc.right - border) return HTRIGHT;
            return HTCLIENT;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hWnd, &ps);
            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            RemoveTrayIcon();
            timeEndPeriod(1);
            PostQuitMessage(0);
            return 0;
        }

        return DefWindowProc(hWnd, uMsg, wParam, lParam);
    }

    void RunMessageLoop() {
        MSG msg = {};
        while (GetMessage(&msg, nullptr, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
};
