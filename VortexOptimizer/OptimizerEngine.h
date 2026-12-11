#pragma once
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <wincrypt.h>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <chrono>
#include <thread>
#include <functional>
#include <algorithm>
#include <locale>
#include <cmath>
#include <cstring>
#include "PayloadData.h"
#include "VxIpc.h"
#include "skCrypter.h"

#include <urlmon.h>
#include <wininet.h>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "urlmon.lib")
#pragma comment(lib, "wininet.lib")

// NT Native definitions for NtSetTimerResolution
typedef NTSTATUS(NTAPI* pfnNtSetTimerResolution)(ULONG RequestedResolution, BOOLEAN Set, PULONG ActualResolution);

struct OptimizerStatus {
    bool emuRunning = false;
    DWORD emuPid = 0;
    std::wstring emuName = L"HD-Player (Waiting)";
    bool isInjected = false;
    std::vector<std::wstring> injectedModules;
    bool isAdmin = false;
    float currentTimerMs = 0.0f;
    std::wstring lastMessage;
};

struct EngineSettings {
    float sat = 1.0f;
    float con = 1.0f;
    float shp = 0.0f;
    float warm = 0.0f;
    float bloom = 0.0f;
    float lift = 0.0f;
    float mblur = 0.0f;
    float vig = 0.5f;
    float hdr = 0.3f;
    float amb = 0.2f;
    int tweaks = 1;
    int smooth = 1;
    int fxdump = 0;
    int sensi = 10;
    int autoin = 0;
    int cv2 = 0;
    int sfx = 1;
    int sfxvol = 75;
    std::string accent = "#8B5CF6";
    int preset = 0;
    std::string presetname = "Vortex Default";
};

class OptimizerEngine {
public:
    static const std::wstring PAYLOAD_CORE_NAME;
    static const std::wstring PAYLOAD_EXC_NAME;
    static const std::wstring PAYLOAD_OPT_NAME;

    std::function<void(const std::wstring& msg, const std::wstring& level)> logCallback;
    bool isInjected = false;
    DWORD activePid = 0;
    int priorityOriginal = 0;
    DWORD prioritySessionPid = 0;

    OptimizerEngine() {}

    void SetLogger(std::function<void(const std::wstring&, const std::wstring&)> cb) {
        logCallback = cb;
    }

    void Log(const std::wstring& msg, const std::wstring& level = L"INFO") {
        if (logCallback) {
            logCallback(msg, level);
        }
    }

    static bool IsAdmin() {
        BOOL fIsAdmin = FALSE;
        PSID pAdminSid = nullptr;
        SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
        if (AllocateAndInitializeSid(&NtAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &pAdminSid)) {
            CheckTokenMembership(nullptr, pAdminSid, &fIsAdmin);
            FreeSid(pAdminSid);
        }
        return fIsAdmin == TRUE;
    }

    static std::wstring GetProgramDataPath() {
        WCHAR path[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_COMMON_APPDATA, nullptr, 0, path))) {
            return std::wstring(path);
        }
        return L"C:\\ProgramData";
    }

    static std::wstring GetDropDir() {
        return GetProgramDataPath() + L"\\VOptimizer";
    }

    static std::wstring GetSettingsIniPath() {
        return GetProgramDataPath() + L"\\vx.ini";
    }

    static std::wstring GetFxDumpPath() {
        return GetProgramDataPath() + L"\\vx_fx.txt";
    }

    static float ParseFloatClassic(const std::string& raw, float fallback) {
        std::istringstream iss(raw);
        iss.imbue(std::locale::classic());
        float v = fallback;
        if (iss >> v && std::isfinite(v)) return v;
        return fallback;
    }

    static std::string SanitizePresetName(const std::string& raw) {
        std::string clean;
        clean.reserve(31);
        for (char c : raw) {
            if (c == '\r' || c == '\n' || c == '=') continue;
            if (static_cast<unsigned char>(c) >= 0x20 && static_cast<unsigned char>(c) < 0x7F) {
                clean.push_back(c);
                if (clean.size() >= 31) break;
            }
        }
        size_t first = clean.find_first_not_of(" \t");
        if (first == std::string::npos) return "Vortex Default";
        size_t last = clean.find_last_not_of(" \t");
        return clean.substr(first, last - first + 1);
    }

    static void ClampSettings(EngineSettings& s) {
        auto clampF = [](float v, float lo, float hi) -> float {
            if (!std::isfinite(v)) return lo;
            return v < lo ? lo : (v > hi ? hi : v);
        };
        s.sat   = clampF(s.sat,   0.50f, 2.00f);
        s.con   = clampF(s.con,   0.50f, 1.60f);
        s.shp   = clampF(s.shp,   0.00f, 1.50f);
        s.warm  = clampF(s.warm, -0.08f, 0.08f);
        s.bloom = clampF(s.bloom, 0.00f, 1.00f);
        s.lift  = clampF(s.lift,  0.00f, 0.60f);
        s.mblur = clampF(s.mblur, 0.00f, 1.00f);
        s.vig   = clampF(s.vig,   0.00f, 1.00f);
        s.hdr   = clampF(s.hdr,   0.00f, 1.00f);
        s.amb   = clampF(s.amb,   0.00f, 1.00f);
        s.tweaks = 1;
        s.smooth = 1;
        s.fxdump = 0;
        s.sensi  = (std::max)(0, (std::min)(20, s.sensi));
        s.preset = (std::max)(0, (std::min)(5, s.preset));
        s.presetname = SanitizePresetName(s.presetname);
    }

    // SHA256 helper using Windows native CryptoAPI
    static std::string ComputeSHA256(const unsigned char* data, size_t len) {
        HCRYPTPROV hProv = 0;
        HCRYPTHASH hHash = 0;
        std::string result = "";

        if (CryptAcquireContext(&hProv, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
            if (CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
                if (CryptHashData(hHash, data, static_cast<DWORD>(len), 0)) {
                    DWORD hashLen = 32;
                    unsigned char hash[32];
                    if (CryptGetHashParam(hHash, HP_HASHVAL, hash, &hashLen, 0)) {
                        std::ostringstream ss;
                        for (DWORD i = 0; i < hashLen; ++i) {
                            ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(hash[i]);
                        }
                        result = ss.str();
                    }
                }
                CryptDestroyHash(hHash);
            }
            CryptReleaseContext(hProv, 0);
        }
        return result;
    }

    static std::string ComputeSHA256String(const std::string& input) {
        return ComputeSHA256(reinterpret_cast<const unsigned char*>(input.data()), input.size());
    }

    // Authentic anti-tamper guard token calculation
    std::string ComputeGuard(int dayOffset = 0) {
        std::string guid = "UNKNOWN-HWID";
        HKEY hKey = nullptr;
        std::wstring regPath = skCryptW("SOFTWARE\\Microsoft\\Cryptography");
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, regPath.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {
            WCHAR buf[256];
            DWORD bufSize = sizeof(buf);
            DWORD type = REG_SZ;
            std::wstring valName = skCryptW("MachineGuid");
            if (RegQueryValueExW(hKey, valName.c_str(), nullptr, &type, reinterpret_cast<LPBYTE>(buf), &bufSize) == ERROR_SUCCESS) {
                int len = WideCharToMultiByte(CP_UTF8, 0, buf, -1, nullptr, 0, nullptr, nullptr);
                if (len > 0) {
                    std::string str(len - 1, 0);
                    WideCharToMultiByte(CP_UTF8, 0, buf, -1, &str[0], len, nullptr, nullptr);
                    guid = str;
                }
            }
            RegCloseKey(hKey);
        }

        auto now = std::chrono::system_clock::now() + std::chrono::hours(24 * dayOffset);
        std::time_t tt = std::chrono::system_clock::to_time_t(now);
        std::tm gmt;
        gmtime_s(&gmt, &tt);

        char dayStr[16];
        strftime(dayStr, sizeof(dayStr), "%Y%m%d", &gmt);

        std::string salt = "SAHIL ADMIN.guard.v1|";
        std::string secret = "gU4rd.kZ#91qX!e7Tm$2wLpA";
        std::string raw = salt + secret + "|" + guid + "|" + dayStr;

        return ComputeSHA256String(raw);
    }

    bool SaveGuard() {
        std::string guardHash = ComputeGuard();
        std::wstring path = GetSettingsIniPath();

        std::vector<std::string> lines;
        std::ifstream inFile(path);
        if (inFile.is_open()) {
            std::string line;
            while (std::getline(inFile, line)) {
                if (line.rfind("guard=", 0) != 0) {
                    lines.push_back(line);
                }
            }
            inFile.close();
        }

        lines.insert(lines.begin(), "guard=" + guardHash);

        std::ofstream outFile(path);
        if (outFile.is_open()) {
            for (const auto& l : lines) {
                outFile << l << "\n";
            }
            outFile.close();
            Log(L"Engine anti-tamper guard token refreshed.", L"SUCCESS");
            return true;
        }
        Log(L"Warning: Could not write guard token configuration.", L"WARN");
        return false;
    }

    EngineSettings LoadSettings() {
        EngineSettings s;
        std::wstring path = GetSettingsIniPath();
        std::ifstream inFile(path);
        if (!inFile.is_open()) {
            ClampSettings(s);
            return s;
        }

        std::string line;
        while (std::getline(inFile, line)) {
            size_t first = line.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) continue;
            size_t last = line.find_last_not_of(" \t\r\n");
            line = line.substr(first, last - first + 1);
            if (line.empty() || line[0] == ';') continue;

            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;

            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);

            try {
                if (k == "sat") s.sat = ParseFloatClassic(v, s.sat);
                else if (k == "con") s.con = ParseFloatClassic(v, s.con);
                else if (k == "shp") s.shp = ParseFloatClassic(v, s.shp);
                else if (k == "warm") s.warm = ParseFloatClassic(v, s.warm);
                else if (k == "bloom") s.bloom = ParseFloatClassic(v, s.bloom);
                else if (k == "lift") s.lift = ParseFloatClassic(v, s.lift);
                else if (k == "mblur") s.mblur = ParseFloatClassic(v, s.mblur);
                else if (k == "vig") s.vig = ParseFloatClassic(v, s.vig);
                else if (k == "hdr") s.hdr = ParseFloatClassic(v, s.hdr);
                else if (k == "amb") s.amb = ParseFloatClassic(v, s.amb);
                else if (k == "tweaks") s.tweaks = std::stoi(v);
                else if (k == "smooth") s.smooth = std::stoi(v);
                else if (k == "fxdump") s.fxdump = std::stoi(v);
                else if (k == "sensi") s.sensi = std::stoi(v);
                else if (k == "autoin") s.autoin = std::stoi(v);
                else if (k == "cv2") s.cv2 = std::stoi(v);
                else if (k == "sfx") s.sfx = std::stoi(v);
                else if (k == "sfxvol") s.sfxvol = std::stoi(v);
                else if (k == "preset") s.preset = std::stoi(v);
                else if (k == "presetname") s.presetname = v;
                else if (k == "accent") s.accent = v;
            } catch (...) {}
        }
        ClampSettings(s);
        return s;
    }

    bool SaveSettings(const EngineSettings& inSettings) {
        EngineSettings s = inSettings;
        ClampSettings(s);

        std::string guardHash = ComputeGuard();
        std::wstring path = GetSettingsIniPath();
        std::wstring tmpPath = path + L".tmp";

        std::ostringstream ss;
        ss.imbue(std::locale::classic());
        ss << std::fixed << std::setprecision(2);
        ss << "guard=" << guardHash << "\n";
        ss << "preset=" << s.preset << "\n";
        ss << "presetname=" << s.presetname << "\n";
        ss << "sat=" << s.sat << "\n";
        ss << "con=" << s.con << "\n";
        ss << "shp=" << s.shp << "\n";
        ss << std::setprecision(4) << "warm=" << s.warm << "\n" << std::setprecision(2);
        ss << "bloom=" << s.bloom << "\n";
        ss << "lift=" << s.lift << "\n";
        ss << "mblur=" << s.mblur << "\n";
        ss << "vig=" << s.vig << "\n";
        ss << "hdr=" << s.hdr << "\n";
        ss << "amb=" << s.amb << "\n";
        ss << "tweaks=" << s.tweaks << "\n";
        ss << "smooth=" << s.smooth << "\n";
        ss << "fxdump=" << s.fxdump << "\n";
        ss << "sensi=" << s.sensi << "\n";
        ss << "autoin=" << s.autoin << "\n";
        ss << "cv2=" << s.cv2 << "\n";
        ss << "sfx=" << s.sfx << "\n";
        ss << "sfxvol=" << s.sfxvol << "\n";
        ss << "accent=" << s.accent << "\n";

        std::string content = ss.str();

        // Atomic temp-file swap prevents live shader engine from reading a truncated file
        std::ofstream tmpFile(tmpPath, std::ios::binary | std::ios::trunc);
        if (tmpFile.is_open()) {
            tmpFile.write(content.data(), content.size());
            tmpFile.flush();
            bool good = tmpFile.good();
            tmpFile.close();
            if (good) {
                SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
                if (MoveFileExW(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                    return true;
                }
            }
            DeleteFileW(tmpPath.c_str());
        }

        SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
        std::ofstream outFile(path, std::ios::binary | std::ios::trunc);
        if (outFile.is_open()) {
            outFile.write(content.data(), content.size());
            outFile.close();
            return true;
        }
        Log(L"Failed to save settings.", L"ERROR");
        return false;
    }

    static std::wstring SettingsToJson(const EngineSettings& inSettings) {
        EngineSettings s = inSettings;
        ClampSettings(s);

        std::wostringstream ws;
        ws.imbue(std::locale::classic());
        ws << std::fixed << std::setprecision(2);
        ws << L"{";
        ws << L"\"preset\":" << s.preset << L",";
        std::wstring wName;
        for (char c : s.presetname) {
            if (c == '\\' || c == '"') wName.push_back(L'\\');
            wName.push_back(static_cast<wchar_t>(static_cast<unsigned char>(c)));
        }
        ws << L"\"presetname\":\"" << wName << L"\",";
        ws << L"\"sat\":" << s.sat << L",";
        ws << L"\"con\":" << s.con << L",";
        ws << L"\"shp\":" << s.shp << L",";
        ws << std::setprecision(4) << L"\"warm\":" << s.warm << L"," << std::setprecision(2);
        ws << L"\"bloom\":" << s.bloom << L",";
        ws << L"\"lift\":" << s.lift << L",";
        ws << L"\"mblur\":" << s.mblur << L",";
        ws << L"\"vig\":" << s.vig << L",";
        ws << L"\"hdr\":" << s.hdr << L",";
        ws << L"\"amb\":" << s.amb << L",";
        ws << L"\"tweaks\":" << (s.tweaks != 0 ? L"true" : L"false") << L",";
        ws << L"\"smooth\":" << (s.smooth != 0 ? L"true" : L"false") << L",";
        ws << L"\"fxdump\":" << (s.fxdump != 0 ? L"true" : L"false");
        ws << L"}";
        return ws.str();
    }

    static std::string ReadFxDump() {
        std::ifstream in(GetFxDumpPath(), std::ios::binary);
        if (!in.is_open()) return "";
        std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        return content;
    }

    static bool EnableDebugPrivilege() {
        HANDLE hToken = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
            return false;
        }
        TOKEN_PRIVILEGES tp{};
        LUID luid{};
        bool ok = false;
        if (LookupPrivilegeValueW(nullptr, L"SeDebugPrivilege", &luid)) {
            tp.PrivilegeCount = 1;
            tp.Privileges[0].Luid = luid;
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), nullptr, nullptr);
            ok = (GetLastError() == ERROR_SUCCESS);
        }
        CloseHandle(hToken);
        return ok;
    }

    static bool ReadIpcStatus(const wchar_t* mapName, DWORD expectedPid, vx_ipc::StatusBlock& out) {
        if (!mapName || !mapName[0] || expectedPid == 0) return false;
        HANDLE hMap = OpenFileMappingW(FILE_MAP_READ, FALSE, mapName);
        if (!hMap) return false;
        const auto* view = reinterpret_cast<const vx_ipc::StatusBlock*>(
            MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, sizeof(vx_ipc::StatusBlock)));
        bool ok = false;
        if (view) {
            if (view->magic == vx_ipc::kMagic &&
                view->version == vx_ipc::kVersion &&
                view->pid == expectedPid) {
                out.magic = view->magic;
                out.version = view->version;
                out.pid = view->pid;
                out.armed = view->armed;
                out.hooksActive = view->hooksActive;
                out.priorityAbove = view->priorityAbove;
                ok = true;
            }
            UnmapViewOfFile(view);
        }
        CloseHandle(hMap);
        return ok;
    }

    static bool GetGuiThreadForPid(DWORD pid, DWORD& outTid, HWND& outHwnd, bool* outHasTitledVisible = nullptr) {
        outTid = 0;
        outHwnd = nullptr;
        if (outHasTitledVisible) *outHasTitledVisible = false;
        if (!pid) return false;

        struct SearchState {
            DWORD pid;
            HWND bestHwnd = nullptr;
            DWORD bestTid = 0;
            int bestScore = -1;
        } state{ pid };

        EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
            auto* st = reinterpret_cast<SearchState*>(lp);
            DWORD wpid = 0;
            DWORD tid = GetWindowThreadProcessId(hwnd, &wpid);
            if (wpid != st->pid || tid == 0) return TRUE;

            bool visible = (IsWindowVisible(hwnd) != FALSE);
            bool hasTitle = (GetWindowTextLengthW(hwnd) > 0);
            int score = (visible ? 2 : 0) + (hasTitle ? 4 : 0);
            if (score > st->bestScore) {
                st->bestScore = score;
                st->bestHwnd = hwnd;
                st->bestTid = tid;
                if (score == 6) return FALSE;
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&state));

        outTid = state.bestTid;
        outHwnd = state.bestHwnd;
        if (outHasTitledVisible) *outHasTitledVisible = (state.bestScore >= 6);
        return outTid != 0;
    }

    static DWORD FindGadgetRva(HMODULE image) {
        if (!image) return 0;
        const BYTE* base = reinterpret_cast<const BYTE*>(
            reinterpret_cast<ULONG_PTR>(image) & ~static_cast<ULONG_PTR>(3));
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) return 0;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

        const DWORD sizeOfImage = nt->OptionalHeader.SizeOfImage;
        const IMAGE_SECTION_HEADER* sections = IMAGE_FIRST_SECTION(nt);
        const WORD numSections = nt->FileHeader.NumberOfSections;

        auto scanSection = [&](const IMAGE_SECTION_HEADER* sec) -> DWORD {
            if (sec->VirtualAddress == 0 || sec->VirtualAddress >= sizeOfImage) return 0;
            DWORD vsize = sec->Misc.VirtualSize ? sec->Misc.VirtualSize : sec->SizeOfRawData;
            DWORD maxAvail = sizeOfImage - sec->VirtualAddress;
            if (vsize > maxAvail) vsize = maxAvail;
            if (vsize < 3) return 0;
            const BYTE* p = base + sec->VirtualAddress;
            for (DWORD i = 0; i <= vsize - 3; ++i) {
                if ((p[i] == 0x33 || p[i] == 0x31) && p[i + 1] == 0xC0 && p[i + 2] == 0xC3) {
                    return sec->VirtualAddress + i;
                }
            }
            return 0;
        };

        for (WORD s = 0; s < numSections; ++s) {
            if ((sections[s].Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) continue;
            if (strncmp(reinterpret_cast<const char*>(sections[s].Name), ".gadget", 7) == 0) {
                if (DWORD rva = scanSection(&sections[s])) return rva;
            }
        }
        for (WORD s = 0; s < numSections; ++s) {
            if ((sections[s].Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) continue;
            if (DWORD rva = scanSection(&sections[s])) return rva;
        }
        return 0;
    }

    static DWORD FindExportRva(HMODULE image, const char* exportName) {
        if (!image || !exportName) return 0;
        const BYTE* base = reinterpret_cast<const BYTE*>(
            reinterpret_cast<ULONG_PTR>(image) & ~static_cast<ULONG_PTR>(3));
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) return 0;
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;

        const DWORD sizeOfImage = nt->OptionalHeader.SizeOfImage;
        if (nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXPORT) return 0;
        const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        if (dir.VirtualAddress == 0 || dir.Size == 0 || dir.VirtualAddress >= sizeOfImage) return 0;

        const auto* expDir = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + dir.VirtualAddress);
        if (expDir->AddressOfNames >= sizeOfImage ||
            expDir->AddressOfNameOrdinals >= sizeOfImage ||
            expDir->AddressOfFunctions >= sizeOfImage) {
            return 0;
        }

        const auto* names = reinterpret_cast<const DWORD*>(base + expDir->AddressOfNames);
        const auto* ords  = reinterpret_cast<const WORD*>(base + expDir->AddressOfNameOrdinals);
        const auto* funcs = reinterpret_cast<const DWORD*>(base + expDir->AddressOfFunctions);

        for (DWORD i = 0; i < expDir->NumberOfNames; ++i) {
            if (names[i] >= sizeOfImage) continue;
            const char* name = reinterpret_cast<const char*>(base + names[i]);
            if (std::strcmp(name, exportName) == 0) {
                WORD ord = ords[i];
                if (ord >= expDir->NumberOfFunctions) return 0;
                DWORD fnRva = funcs[ord];
                if (fnRva >= dir.VirtualAddress && fnRva < dir.VirtualAddress + dir.Size) return 0;
                return (fnRva < sizeOfImage) ? fnRva : 0;
            }
        }
        return 0;
    }

    static bool GetIpcNameForModule(DWORD pid, const std::wstring& moduleName, wchar_t* outName, size_t cch) {
        if (_wcsicmp(moduleName.c_str(), PAYLOAD_CORE_NAME.c_str()) == 0) {
            vx_ipc::MakeCoreMapName(pid, outName, cch);
            return true;
        }
        if (_wcsicmp(moduleName.c_str(), PAYLOAD_EXC_NAME.c_str()) == 0) {
            vx_ipc::MakeSyncMapName(pid, outName, cch);
            return true;
        }
        return false;
    }

    // Emulator Process Enumeration (prefers active player GUI window PID, works under stock BS 5.22+)
    DWORD FindEmuPid() {
        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE) return 0;

        PROCESSENTRY32W pe = { sizeof(PROCESSENTRY32W) };
        std::vector<DWORD> pids;

        if (Process32FirstW(hSnap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"hd-player.exe") == 0) {
                    pids.push_back(pe.th32ProcessID);
                }
            } while (Process32NextW(hSnap, &pe));
        }
        CloseHandle(hSnap);

        if (pids.empty()) return 0;
        if (pids.size() == 1) return pids[0];

        for (DWORD candidate : pids) {
            DWORD tid = 0;
            HWND hwnd = nullptr;
            bool titledVisible = false;
            if (GetGuiThreadForPid(candidate, tid, hwnd, &titledVisible) && titledVisible) {
                return candidate;
            }
        }
        for (DWORD candidate : pids) {
            if (FindModule(candidate, L"opengl32.dll") ||
                FindModule(candidate, L"libEGL.dll") ||
                FindModule(candidate, L"dxgi.dll")) {
                return candidate;
            }
        }
        for (DWORD candidate : pids) {
            DWORD tid = 0;
            HWND hwnd = nullptr;
            if (GetGuiThreadForPid(candidate, tid, hwnd, nullptr)) {
                return candidate;
            }
        }
        return pids[0];
    }

    bool LaunchEmulator(const std::string& target, std::wstring& outMsg) {
        DWORD runningPid = FindEmuPid();
        if (runningPid != 0) {
            DWORD tid = 0;
            HWND hwnd = nullptr;
            if (GetGuiThreadForPid(runningPid, tid, hwnd, nullptr) && hwnd) {
                if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
                outMsg = L"Emulator is already running — focused window.";
                return true;
            }
        }

        struct EmuCandidate {
            const wchar_t* regSubKey;
            const wchar_t* fallbackExe;
            const wchar_t* confPath;
            const wchar_t* label;
        };
        const EmuCandidate bsCand = {
            L"SOFTWARE\\BlueStacks_nxt",
            L"C:\\Program Files\\BlueStacks_nxt\\HD-Player.exe",
            L"C:\\ProgramData\\BlueStacks_nxt\\bluestacks.conf",
            L"BlueStacks 5"
        };
        const EmuCandidate msiCand = {
            L"SOFTWARE\\BlueStacks_msi5",
            L"C:\\Program Files\\BlueStacks_msi5\\HD-Player.exe",
            L"C:\\ProgramData\\BlueStacks_msi5\\bluestacks.conf",
            L"MSI App Player"
        };

        std::vector<EmuCandidate> order;
        if (target == "msi") {
            order = { msiCand, bsCand };
        } else {
            order = { bsCand, msiCand };
        }

        auto resolveExe = [](const EmuCandidate& c) -> std::wstring {
            HKEY hKey = nullptr;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, c.regSubKey, 0, KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {
                WCHAR dir[MAX_PATH] = { 0 };
                DWORD cb = sizeof(dir);
                DWORD type = REG_SZ;
                if (RegQueryValueExW(hKey, L"InstallDir", nullptr, &type, reinterpret_cast<LPBYTE>(dir), &cb) == ERROR_SUCCESS) {
                    RegCloseKey(hKey);
                    std::wstring p = dir;
                    if (!p.empty() && p.back() != L'\\' && p.back() != L'/') p += L'\\';
                    p += L"HD-Player.exe";
                    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
                } else {
                    RegCloseKey(hKey);
                }
            }
            if (GetFileAttributesW(c.fallbackExe) != INVALID_FILE_ATTRIBUTES) {
                return c.fallbackExe;
            }
            return L"";
        };

        auto resolveInstance = [](const wchar_t* confPath) -> std::wstring {
            std::ifstream in(confPath);
            if (!in.is_open()) return L"Pie64";
            std::string line, firstInst;
            while (std::getline(in, line)) {
                if (line.rfind("bst.next_instance=", 0) == 0) {
                    std::string v = line.substr(18);
                    v.erase(std::remove_if(v.begin(), v.end(), [](char ch) {
                        return ch == '"' || ch == '\r' || ch == '\n' || ch == ' ';
                    }), v.end());
                    if (!v.empty()) return std::wstring(v.begin(), v.end());
                }
                if (firstInst.empty() && line.rfind("bst.instance.", 0) == 0) {
                    size_t p1 = 13;
                    size_t p2 = line.find('.', p1);
                    if (p2 != std::string::npos && p2 > p1) {
                        firstInst = line.substr(p1, p2 - p1);
                    }
                }
            }
            return firstInst.empty() ? L"Pie64" : std::wstring(firstInst.begin(), firstInst.end());
        };

        for (const auto& c : order) {
            std::wstring exe = resolveExe(c);
            if (exe.empty()) continue;
            std::wstring inst = resolveInstance(c.confPath);
            std::wstring args = L"--instance " + inst;
            size_t slash = exe.find_last_of(L"\\/");
            std::wstring dir = (slash != std::wstring::npos) ? exe.substr(0, slash) : L"";
            SHELLEXECUTEINFOW sei{};
            sei.cbSize = sizeof(sei);
            sei.lpVerb = L"open";
            sei.lpFile = exe.c_str();
            sei.lpParameters = args.c_str();
            sei.lpDirectory = dir.empty() ? nullptr : dir.c_str();
            sei.nShow = SW_SHOWNORMAL;
            if (ShellExecuteExW(&sei)) {
                outMsg = std::wstring(L"Launching ") + c.label + L"...";
                return true;
            }
        }

        outMsg = L"No installed BlueStacks or MSI App Player found.";
        return false;
    }

    // Locate module loaded inside target PID
    HMODULE FindModule(DWORD pid, const std::wstring& moduleName) {
        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (hSnap == INVALID_HANDLE_VALUE) return nullptr;

        MODULEENTRY32W me = { sizeof(MODULEENTRY32W) };
        HMODULE hMod = nullptr;

        if (Module32FirstW(hSnap, &me)) {
            do {
                if (_wcsicmp(me.szModule, moduleName.c_str()) == 0) {
                    hMod = me.hModule;
                    break;
                }
            } while (Module32NextW(hSnap, &me));
        }
        CloseHandle(hSnap);
        return hMod;
    }

    std::vector<std::wstring> ListInjectedPayloads(DWORD pid) {
        std::vector<std::wstring> found;
        wchar_t coreMap[96] = { 0 }, syncMap[96] = { 0 };
        vx_ipc::MakeCoreMapName(pid, coreMap, 96);
        vx_ipc::MakeSyncMapName(pid, syncMap, 96);
        vx_ipc::StatusBlock coreSt{}, syncSt{};
        const bool hasCoreIpc = ReadIpcStatus(coreMap, pid, coreSt);
        const bool hasSyncIpc = ReadIpcStatus(syncMap, pid, syncSt);
        auto isIpcArmed = [](const vx_ipc::StatusBlock& s) {
            return (s.armed != 0 || s.hooksActive != 0);
        };

        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (hSnap != INVALID_HANDLE_VALUE) {
            MODULEENTRY32W me = { sizeof(MODULEENTRY32W) };
            if (Module32FirstW(hSnap, &me)) {
                do {
                    if (_wcsicmp(me.szModule, PAYLOAD_CORE_NAME.c_str()) == 0 && hasCoreIpc) {
                        if (isIpcArmed(coreSt)) found.push_back(me.szModule);
                        continue;
                    }
                    if (_wcsicmp(me.szModule, PAYLOAD_EXC_NAME.c_str()) == 0 && hasSyncIpc) {
                        if (isIpcArmed(syncSt)) found.push_back(me.szModule);
                        continue;
                    }
                    std::wstring mName = me.szModule;
                    std::transform(mName.begin(), mName.end(), mName.begin(), ::towlower);
                    if (mName.find(L"vx_core") != std::wstring::npos ||
                        mName.find(L"vx_sync") != std::wstring::npos ||
                        mName.find(L"vortexengine") != std::wstring::npos ||
                        mName.find(L"disable v-sync") != std::wstring::npos ||
                        mName.find(L"exclusive") == 0) {
                        found.push_back(me.szModule);
                    }
                } while (Module32NextW(hSnap, &me));
            }
            CloseHandle(hSnap);
        }

        // Supplement with handle-free IPC status for protected emulators (BS 5.22.200+ stock driver)
        auto addIfArmedIpc = [&](bool hasIpc, const vx_ipc::StatusBlock& st, const std::wstring& modName) {
            if (hasIpc && isIpcArmed(st)) {
                for (const auto& existing : found) {
                    if (_wcsicmp(existing.c_str(), modName.c_str()) == 0) return;
                }
                found.push_back(modName);
            }
        };
        addIfArmedIpc(hasCoreIpc, coreSt, PAYLOAD_CORE_NAME);
        addIfArmedIpc(hasSyncIpc, syncSt, PAYLOAD_EXC_NAME);
        return found;
    }

    bool StagePayload(const std::wstring& filename, const unsigned char* data, size_t size, const std::wstring& sweepPrefix = L"") {
        std::wstring dropDir = GetDropDir();
        CreateDirectoryW(dropDir.c_str(), nullptr);
        SetFileAttributesW(dropDir.c_str(), FILE_ATTRIBUTE_HIDDEN);

        std::wstring targetPath = dropDir + L"\\" + filename;

        bool needWrite = true;
        std::ifstream inFile(targetPath, std::ios::binary);
        if (inFile.is_open()) {
            std::vector<unsigned char> existing((std::istreambuf_iterator<char>(inFile)), std::istreambuf_iterator<char>());
            inFile.close();
            if (existing.size() == size && memcmp(existing.data(), data, size) == 0) {
                needWrite = false;
            }
        }

        if (needWrite) {
            std::ofstream outFile(targetPath, std::ios::binary);
            if (!outFile.is_open()) {
                Log(L"Payload deployment blocked: please ensure BlueStacks is closed or run as Administrator.", L"ERROR");
                return false;
            }
            outFile.write(reinterpret_cast<const char*>(data), size);
            outFile.close();
        }

        SetFileAttributesW(targetPath.c_str(), FILE_ATTRIBUTE_NORMAL);

        if (!sweepPrefix.empty()) {
            WIN32_FIND_DATAW fd;
            std::wstring searchPattern = dropDir + L"\\" + sweepPrefix + L"*.dll";
            HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if (_wcsicmp(fd.cFileName, filename.c_str()) != 0) {
                        std::wstring delPath = dropDir + L"\\" + fd.cFileName;
                        DeleteFileW(delPath.c_str());
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
        }
        return true;
    }

    bool StageAllPayloads(std::wstring& outCore, std::wstring& outExclusive, std::wstring& outOpt) {
        std::wstring dropDir = GetDropDir();
        outCore = dropDir + L"\\" + PAYLOAD_CORE_NAME;
        outExclusive = dropDir + L"\\" + PAYLOAD_EXC_NAME;
        outOpt = dropDir + L"\\" + PAYLOAD_OPT_NAME;

        bool b1 = StagePayload(PAYLOAD_CORE_NAME, g_PayloadCore_data, g_PayloadCore_size, L"vx_core");
        bool b2 = StagePayload(PAYLOAD_EXC_NAME, g_PayloadExclusive_data, g_PayloadExclusive_size, L"vx_sync");
        bool b3 = StagePayload(PAYLOAD_OPT_NAME, g_PayloadOpt_data, g_PayloadOpt_size, L"vx_opt");

        std::vector<std::wstring> legacyPrefixes = { L"VortexEngine", L"Disable V-Sync", L"OptimizerPro", L"exclusive", L"opt_", L"vx_" };
        for (const auto& pfx : legacyPrefixes) {
            WIN32_FIND_DATAW fd;
            std::wstring searchPattern = dropDir + L"\\" + pfx + L"*.dll";
            HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if (_wcsicmp(fd.cFileName, PAYLOAD_CORE_NAME.c_str()) != 0 &&
                        _wcsicmp(fd.cFileName, PAYLOAD_EXC_NAME.c_str()) != 0 &&
                        _wcsicmp(fd.cFileName, PAYLOAD_OPT_NAME.c_str()) != 0) {
                        std::wstring delPath = dropDir + L"\\" + fd.cFileName;
                        DeleteFileW(delPath.c_str());
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
        }

        return b1 && b2 && b3;
    }

    bool CallExportViaHook(DWORD pid, const std::wstring& dllPath, const char* exportName, WPARAM wParam = 0) {
        DWORD guiTid = 0;
        HWND guiHwnd = nullptr;
        if (!GetGuiThreadForPid(pid, guiTid, guiHwnd) || guiTid == 0 || !guiHwnd) {
            return false;
        }

        HMODULE hLocal = LoadLibraryExW(dllPath.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
        if (!hLocal) return false;

        DWORD rva = FindExportRva(hLocal, exportName);
        if (rva == 0) {
            FreeLibrary(hLocal);
            return false;
        }

        HOOKPROC proc = reinterpret_cast<HOOKPROC>(reinterpret_cast<const BYTE*>(hLocal) + rva);
        HHOOK hHook = SetWindowsHookExW(WH_CALLWNDPROC, proc, hLocal, guiTid);
        if (!hHook) {
            FreeLibrary(hLocal);
            return false;
        }

        DWORD_PTR msgRes = 0;
        LRESULT sent = SendMessageTimeoutW(
            guiHwnd, WM_NULL, wParam, vx_ipc::kHookMagicLParam,
            SMTO_ABORTIFHUNG | SMTO_NORMAL, 1500, &msgRes);

        UnhookWindowsHookEx(hHook);
        FreeLibrary(hLocal);
        return sent != 0;
    }

    bool InjectViaWindowHook(DWORD pid, const std::wstring& dllPath, const wchar_t* ipcMapName, const std::wstring& moduleName) {
        DWORD guiTid = 0;
        HWND guiHwnd = nullptr;
        if (!GetGuiThreadForPid(pid, guiTid, guiHwnd) || guiTid == 0) {
            return false;
        }

        HMODULE hLocal = LoadLibraryExW(dllPath.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
        if (!hLocal) return false;

        DWORD gadgetRva = FindGadgetRva(hLocal);
        if (gadgetRva == 0) {
            FreeLibrary(hLocal);
            return false;
        }

        HOOKPROC gadgetProc = reinterpret_cast<HOOKPROC>(reinterpret_cast<const BYTE*>(hLocal) + gadgetRva);
        HHOOK hHook = SetWindowsHookExW(WH_GETMESSAGE, gadgetProc, hLocal, guiTid);
        if (!hHook) {
            FreeLibrary(hLocal);
            return false;
        }

        bool loaded = false;
        for (int i = 0; i < 40; ++i) {
            PostThreadMessageW(guiTid, WM_NULL, 0, 0);
            if (guiHwnd && (i % 5 == 0)) {
                DWORD_PTR ignored = 0;
                SendMessageTimeoutW(guiHwnd, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_NORMAL, 50, &ignored);
            }
            Sleep(100);

            if (ipcMapName && ipcMapName[0]) {
                vx_ipc::StatusBlock st{};
                if (ReadIpcStatus(ipcMapName, pid, st)) {
                    loaded = true;
                    break;
                }
            } else {
                if (FindModule(pid, moduleName) != nullptr) {
                    loaded = true;
                    break;
                }
                // Under stock BS 5.22+, TH32CS_SNAPMODULE is blocked; stop polling early once Core IPC confirms active process
                if (i >= 4) {
                    wchar_t coreMap[96] = { 0 };
                    vx_ipc::MakeCoreMapName(pid, coreMap, 96);
                    vx_ipc::StatusBlock coreSt{};
                    if (ReadIpcStatus(coreMap, pid, coreSt)) {
                        loaded = true;
                        break;
                    }
                }
            }
        }

        UnhookWindowsHookEx(hHook);
        FreeLibrary(hLocal);
        return loaded;
    }

    bool InjectRemoteThreadFallback(DWORD pid, const std::wstring& dllPath, const std::wstring& moduleName, const wchar_t* ipcMapName) {
        EnableDebugPrivilege();
        DWORD dwAccess = PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ;
        HANDLE hProcess = OpenProcess(dwAccess, FALSE, pid);
        if (!hProcess) {
            Log(L"Fallback attach blocked; ensure emulator window is open and visible.", L"WARN");
            return false;
        }

        size_t pathBytes = (dllPath.length() + 1) * sizeof(WCHAR);
        LPVOID rMem = VirtualAllocEx(hProcess, nullptr, pathBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!rMem) {
            CloseHandle(hProcess);
            return false;
        }

        SIZE_T written = 0;
        if (!WriteProcessMemory(hProcess, rMem, dllPath.c_str(), pathBytes, &written)) {
            VirtualFreeEx(hProcess, rMem, 0, MEM_RELEASE);
            CloseHandle(hProcess);
            return false;
        }

        HMODULE hK32 = GetModuleHandleW(L"kernel32.dll");
        LPTHREAD_START_ROUTINE pLoadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(hK32, "LoadLibraryW"));
        if (!pLoadLibrary) {
            VirtualFreeEx(hProcess, rMem, 0, MEM_RELEASE);
            CloseHandle(hProcess);
            return false;
        }

        HANDLE hThread = CreateRemoteThread(hProcess, nullptr, 0, pLoadLibrary, rMem, 0, nullptr);
        if (!hThread) {
            using PFN_RtlCreateUserThread = NTSTATUS(NTAPI*)(
                HANDLE, PVOID, BOOLEAN, ULONG, SIZE_T, SIZE_T, PVOID, PVOID, PHANDLE, PVOID);
            HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
            if (hNtdll) {
                auto pRtlCreate = reinterpret_cast<PFN_RtlCreateUserThread>(
                    GetProcAddress(hNtdll, "RtlCreateUserThread"));
                if (pRtlCreate) {
                    HANDLE hNtThread = nullptr;
                    if (pRtlCreate(hProcess, nullptr, FALSE, 0, 0, 0,
                                   reinterpret_cast<PVOID>(pLoadLibrary), rMem, &hNtThread, nullptr) >= 0) {
                        hThread = hNtThread;
                    }
                }
            }
        }

        bool success = false;
        if (hThread) {
            if (WaitForSingleObject(hThread, 10000) == WAIT_OBJECT_0) {
                CloseHandle(hThread);
                for (int i = 0; i < 16; ++i) {
                    if (ipcMapName && ipcMapName[0]) {
                        vx_ipc::StatusBlock st{};
                        if (ReadIpcStatus(ipcMapName, pid, st)) {
                            success = true;
                            break;
                        }
                    }
                    if (FindModule(pid, moduleName)) {
                        success = true;
                        break;
                    }
                    Sleep(250);
                }
            } else {
                CloseHandle(hThread);
            }
        }

        VirtualFreeEx(hProcess, rMem, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return success;
    }

    bool Inject(DWORD pid, const std::wstring& dllPath, const std::wstring& moduleName) {
        wchar_t ipcMap[96] = { 0 };
        bool hasIpc = GetIpcNameForModule(pid, moduleName, ipcMap, 96);

        // Already mapped via IPC: re-arm cleanly in-process without re-injecting
        if (hasIpc) {
            vx_ipc::StatusBlock st{};
            if (ReadIpcStatus(ipcMap, pid, st)) {
                if (st.armed == 0 || st.hooksActive == 0) {
                    CallExportViaHook(pid, dllPath, "VortexHook");
                    for (int i = 0; i < 8; ++i) {
                        Sleep(100);
                        if (ReadIpcStatus(ipcMap, pid, st) && st.armed != 0) break;
                    }
                }
                return true;
            }
        } else if (FindModule(pid, moduleName) != nullptr) {
            return true;
        }

        // Primary: Handle-free WH_GETMESSAGE load (compatible with stock BS 5.22.200+ driver)
        if (InjectViaWindowHook(pid, dllPath, hasIpc ? ipcMap : nullptr, moduleName)) {
            if (hasIpc) {
                vx_ipc::StatusBlock st{};
                if (!ReadIpcStatus(ipcMap, pid, st) || st.armed == 0) {
                    CallExportViaHook(pid, dllPath, "VortexHook");
                }
            }
            return true;
        }

        // Fallback: Classic LoadLibraryW thread injection (windowless or older setups)
        return InjectRemoteThreadFallback(pid, dllPath, moduleName, hasIpc ? ipcMap : nullptr);
    }

    bool Eject(DWORD pid, const std::wstring& moduleName, bool quiet = false) {
        std::wstring path = GetSettingsIniPath();
        std::vector<std::string> lines;
        std::ifstream inFile(path);
        if (inFile.is_open()) {
            std::string line;
            while (std::getline(inFile, line)) {
                if (line.rfind("unload=", 0) != 0) {
                    lines.push_back(line);
                }
            }
            inFile.close();
        }
        lines.push_back("unload=1");

        std::ofstream outFile(path);
        if (outFile.is_open()) {
            for (const auto& l : lines) outFile << l << "\n";
            outFile.close();
        }

        for (int i = 0; i < 12; ++i) {
            Sleep(300);
            if (!FindModule(pid, moduleName)) {
                if (!quiet) {
                    Log(L"Optimization stopped.", L"SUCCESS");
                }
                return true;
            }
        }
        return false;
    }

    int EvictOlderCopies(DWORD pid) {
        auto active = ListInjectedPayloads(pid);
        int evicted = 0;
        for (const auto& mod : active) {
            if (_wcsicmp(mod.c_str(), PAYLOAD_CORE_NAME.c_str()) == 0 ||
                _wcsicmp(mod.c_str(), PAYLOAD_EXC_NAME.c_str()) == 0) {
                wchar_t ipcMap[96] = { 0 };
                vx_ipc::StatusBlock st{};
                if (GetIpcNameForModule(pid, mod, ipcMap, 96) && ReadIpcStatus(ipcMap, pid, st)) {
                    continue;
                }
            }
            if (Eject(pid, mod, true)) {
                evicted++;
            }
        }
        if (evicted > 0) {
            Log(L"Cleaned " + std::to_wstring(evicted) + L" previous session states.", L"INFO");
        }
        return evicted;
    }

    // Authentic Windows Gaming Registry Tweaks (HKCU, completely safe & reversible)
    int SetGameTweaks() {
        int applied = 0;
        auto setDW = [&](const std::wstring& subpath, const std::wstring& name, DWORD val) {
            HKEY hKey = nullptr;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, subpath.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
                if (RegSetValueExW(hKey, name.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(DWORD)) == ERROR_SUCCESS) {
                    applied++;
                }
                RegCloseKey(hKey);
            }
        };

        setDW(L"System\\GameConfigStore", L"GameDVR_Enabled", 0);
        setDW(L"System\\GameConfigStore", L"GameDVR_FSEBehaviorMode", 2);
        setDW(L"System\\GameConfigStore", L"GameDVR_FSEBehavior", 2);
        setDW(L"System\\GameConfigStore", L"GameDVR_HonorUserFSEBehaviorMode", 1);
        setDW(L"System\\GameConfigStore", L"GameDVR_DXGIHonorFSEWindowsCompatible", 1);
        setDW(L"SOFTWARE\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1);
        setDW(L"SOFTWARE\\Microsoft\\GameBar", L"UseNexusForGameBarEnabled", 0);
        setDW(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", 0);

        Log(L"Applied " + std::to_wstring(applied) + L" Windows gaming registry flags (FSE Mode & GameDVR disabled).", L"SUCCESS");
        return applied;
    }

    // Ultimate Performance Power Scheme
    bool SetUltimatePower() {
        STARTUPINFOW si = { sizeof(STARTUPINFOW) };
        PROCESS_INFORMATION pi = { 0 };
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;

        WCHAR cmd1[] = L"powercfg /setactive e9a42b02-d5df-448d-aa00-03f14749eb61";
        if (CreateProcessW(nullptr, cmd1, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 10000);
            DWORD exitCode = 1;
            GetExitCodeProcess(pi.hProcess, &exitCode);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);

            if (exitCode == 0) {
                Log(L"Ultimate Performance Power Scheme activated successfully.", L"SUCCESS");
                return true;
            }
        }

        // Duplicate scheme fallback if not present
        WCHAR cmdDup[] = L"powercfg /duplicatescheme e9a42b02-d5df-448d-aa00-03f14749eb61";
        if (CreateProcessW(nullptr, cmdDup, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 10000);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }

        // Fallback to High Performance GUID
        WCHAR cmdHigh[] = L"powercfg /setactive 8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c";
        if (CreateProcessW(nullptr, cmdHigh, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 10000);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            Log(L"High Performance Power Scheme activated.", L"SUCCESS");
            return true;
        }

        Log(L"Power Scheme activation failed.", L"WARN");
        return false;
    }

    // High Precision 0.5ms Timer Resolution
    bool SetTimerResolution(float& outMs) {
        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (!hNtdll) return false;

        pfnNtSetTimerResolution pfn = reinterpret_cast<pfnNtSetTimerResolution>(GetProcAddress(hNtdll, "NtSetTimerResolution"));
        if (!pfn) return false;

        ULONG actual = 0;
        NTSTATUS st = pfn(5000, TRUE, &actual);
        if (st == 0) {
            outMs = actual / 10000.0f;
            WCHAR buf[64];
            swprintf_s(buf, L"High-precision timer resolution locked to %.3f ms.", outMs);
            Log(buf, L"SUCCESS");
            return true;
        }
        Log(L"NtSetTimerResolution request returned error status.", L"ERROR");
        return false;
    }

    // Emulator Process Priority (OpenProcess with WH_CALLWNDPROC in-process fallback for BS 5.22+)
    bool BoostPriority(DWORD pid) {
        if (!pid) return false;
        HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProcess) {
            DWORD currentPriority = GetPriorityClass(hProcess);
            if (prioritySessionPid != pid) {
                priorityOriginal = currentPriority;
                prioritySessionPid = pid;
            }
            BOOL ok = SetPriorityClass(hProcess, ABOVE_NORMAL_PRIORITY_CLASS);
            CloseHandle(hProcess);
            if (ok) {
                Log(L"Emulator process priority boosted to Above Normal.", L"SUCCESS");
                return true;
            }
        }

        // Fallback via pinned PayloadCore export when driver strips OpenProcess(PROCESS_SET_INFORMATION)
        std::wstring corePath = GetDropDir() + L"\\" + PAYLOAD_CORE_NAME;
        if (CallExportViaHook(pid, corePath, "VortexSetPriority", 1)) {
            prioritySessionPid = pid;
            Log(L"Emulator process priority boosted to Above Normal (handle-free).", L"SUCCESS");
            return true;
        }
        return false;
    }

    bool RestorePriority(DWORD pid) {
        if (!pid) return false;
        HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProcess) {
            DWORD target = priorityOriginal ? priorityOriginal : NORMAL_PRIORITY_CLASS;
            BOOL ok = SetPriorityClass(hProcess, target);
            CloseHandle(hProcess);
            if (ok) {
                Log(L"Emulator process priority restored to normal.", L"INFO");
                prioritySessionPid = 0;
                return true;
            }
        }

        wchar_t coreMap[96] = { 0 };
        vx_ipc::MakeCoreMapName(pid, coreMap, 96);
        vx_ipc::StatusBlock st{};
        if (ReadIpcStatus(coreMap, pid, st) && st.priorityAbove != 0) {
            std::wstring corePath = GetDropDir() + L"\\" + PAYLOAD_CORE_NAME;
            if (CallExportViaHook(pid, corePath, "VortexSetPriority", 0)) {
                Log(L"Emulator process priority restored to normal (handle-free).", L"INFO");
                prioritySessionPid = 0;
                return true;
            }
        }
        return false;
    }

    // QML Cache Cleaner
    int CleanQmlCache() {
        if (FindEmuPid() != 0) {
            Log(L"Please close HD-Player.exe before cleaning QML cache.", L"WARN");
            return -1;
        }

        WCHAR localApp[MAX_PATH];
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp))) {
            return 0;
        }

        std::vector<std::wstring> targets = {
            std::wstring(localApp) + L"\\HD-Player",
            std::wstring(localApp) + L"\\HD-Player_msi5",
            std::wstring(localApp) + L"\\HD-Player_nxt_cn"
        };

        int cleaned = 0;
        for (const auto& base : targets) {
            std::wstring searchPattern = base + L"\\*";
            WIN32_FIND_DATAW fd;
            HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
                        std::wstring sub = base + L"\\" + fd.cFileName;
                        std::wstring qml = sub + L"\\qmlcache";
                        DWORD qAttr = GetFileAttributesW(qml.c_str());
                        if (qAttr != INVALID_FILE_ATTRIBUTES && (qAttr & FILE_ATTRIBUTE_DIRECTORY)) {
                            // Recursively remove directory
                            SHFILEOPSTRUCTW sf = { 0 };
                            sf.wFunc = FO_DELETE;
                            std::wstring qmlDoubleNull = qml + L'\0' + L'\0';
                            sf.pFrom = qmlDoubleNull.c_str();
                            sf.fFlags = FOF_NO_UI;
                            if (SHFileOperationW(&sf) == 0) {
                                cleaned++;
                            }
                        }
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
        }
        Log(L"Cleaned " + std::to_wstring(cleaned) + L" emulator QML cache folders. App data preserved.", L"SUCCESS");
        return cleaned;
    }

    // Master 1-Click Optimization Pipeline
    bool StartOptimizer(std::function<void(int pct, const std::wstring& msg)> progressCb = nullptr) {
        auto step = [&](int pct, const std::wstring& msg) {
            if (progressCb) progressCb(pct, msg);
            Log(msg, L"INFO");
        };

        step(10, L"Starting V-Optimizer Pro");
        // Engine payload size verify
        if (g_PayloadCore_size == 0 || g_PayloadCore_size != sizeof(g_PayloadCore_data) ||
            g_PayloadExclusive_size == 0 || g_PayloadExclusive_size != sizeof(g_PayloadExclusive_data) ||
            g_PayloadOpt_size != 110336) {
            Log(L"Engine initialization check failed.", L"ERROR");
            return false;
        }

        DWORD pid = FindEmuPid();
        if (!pid) {
            Log(L"No active emulator detected - please launch BlueStacks or MSI App Player first.", L"WARN");
            return false;
        }
        activePid = pid;

        EvictOlderCopies(pid);
        SaveSettings(LoadSettings());

        step(25, L"Applying Step 1");
        std::wstring corePath, excPath, optPath;
        if (!StageAllPayloads(corePath, excPath, optPath)) {
            Log(L"Failed at Step 1.", L"ERROR");
            return false;
        }

        step(50, L"Applying Step 2");
        bool coreOk = Inject(pid, corePath, PAYLOAD_CORE_NAME);
        if (!coreOk) {
            Log(L"Failed at Step 2. Run as Administrator and verify emulator is active.", L"ERROR");
            return false;
        }
        Inject(pid, excPath, PAYLOAD_EXC_NAME);

        step(75, L"Applying Step 3");
        Inject(pid, optPath, PAYLOAD_OPT_NAME);

        step(90, L"Finalizing");
        SetGameTweaks();
        SetUltimatePower();

        float timerMs = 0.0f;
        SetTimerResolution(timerMs);
        BoostPriority(pid);

        isInjected = true;
        step(100, L"Active");
        return true;
    }

    bool StopOptimizer() {
        DWORD pid = FindEmuPid();
        if (!pid) pid = activePid;

        if (!pid) {
            isInjected = false;
            Log(L"No active emulator session found.", L"INFO");
            return true;
        }

        Log(L"Stopping active V-Pro optimization...", L"INFO");
        std::wstring dropDir = GetDropDir();
        std::wstring corePath = dropDir + L"\\" + PAYLOAD_CORE_NAME;
        std::wstring excPath = dropDir + L"\\" + PAYLOAD_EXC_NAME;

        wchar_t coreMap[96] = { 0 }, syncMap[96] = { 0 };
        vx_ipc::MakeCoreMapName(pid, coreMap, 96);
        vx_ipc::MakeSyncMapName(pid, syncMap, 96);

        vx_ipc::StatusBlock coreSt{}, syncSt{};
        bool hadCoreIpc = ReadIpcStatus(coreMap, pid, coreSt);
        bool hadSyncIpc = ReadIpcStatus(syncMap, pid, syncSt);

        if (hadSyncIpc) {
            CallExportViaHook(pid, excPath, "VortexUnhook");
        }
        if (hadCoreIpc) {
            CallExportViaHook(pid, corePath, "VortexUnhook");
        }

        if (hadCoreIpc || hadSyncIpc) {
            for (int i = 0; i < 15; ++i) {
                Sleep(100);
                bool cDone = !ReadIpcStatus(coreMap, pid, coreSt) || (coreSt.armed == 0 && coreSt.hooksActive == 0);
                bool sDone = !ReadIpcStatus(syncMap, pid, syncSt) || (syncSt.armed == 0 && syncSt.hooksActive == 0);
                if (cDone && sDone) break;
            }
        }

        if (!hadSyncIpc && FindModule(pid, PAYLOAD_EXC_NAME)) {
            Eject(pid, PAYLOAD_EXC_NAME, true);
        }
        if (!hadCoreIpc && FindModule(pid, PAYLOAD_CORE_NAME)) {
            Eject(pid, PAYLOAD_CORE_NAME, false);
        }

        RestorePriority(pid);

        auto remaining = ListInjectedPayloads(pid);
        bool coreStillArmed = ReadIpcStatus(coreMap, pid, coreSt) && (coreSt.armed != 0 || coreSt.hooksActive != 0);
        bool syncStillArmed = ReadIpcStatus(syncMap, pid, syncSt) && (syncSt.armed != 0 || syncSt.hooksActive != 0);
        isInjected = !remaining.empty() || coreStillArmed || syncStillArmed;
        if (isInjected) {
            Log(L"Warning: Some V-Pro optimizations are still active.", L"WARN");
            return false;
        } else {
            SaveSettings(LoadSettings());
            Log(L"V-Pro optimization stopped.", L"SUCCESS");
            return true;
        }
    }

    // --- ADB EMULATOR DEBLOAT ENGINE ---
    static std::wstring FindAdbPath() {
        if (GetFileAttributesW(L"C:\\Program Files\\BlueStacks_nxt\\HD-Adb.exe") != INVALID_FILE_ATTRIBUTES) {
            return L"\"C:\\Program Files\\BlueStacks_nxt\\HD-Adb.exe\"";
        }
        if (GetFileAttributesW(L"C:\\Program Files\\BlueStacks_msi5\\HD-Adb.exe") != INVALID_FILE_ATTRIBUTES) {
            return L"\"C:\\Program Files\\BlueStacks_msi5\\HD-Adb.exe\"";
        }
        return L"adb.exe";
    }

    static std::wstring RunAdb(const std::wstring& args) {
        std::wstring cmd = FindAdbPath() + L" " + args;
        SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
        HANDLE hRead, hWrite;
        if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return L"Pipe creation error";
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si = { sizeof(si) };
        si.dwFlags |= STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.hStdOutput = hWrite;
        si.hStdError = hWrite;
        si.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION pi = {};
        std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
        cmdBuf.push_back(0);

        if (CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(hWrite);
            CloseHandle(pi.hThread);

            std::string output;
            char buffer[1024];
            DWORD startTime = GetTickCount();

            while (true) {
                DWORD bytesAvail = 0;
                if (PeekNamedPipe(hRead, nullptr, 0, nullptr, &bytesAvail, nullptr) && bytesAvail > 0) {
                    DWORD bytesRead = 0;
                    DWORD toRead = (bytesAvail < sizeof(buffer) - 1) ? bytesAvail : (sizeof(buffer) - 1);
                    if (ReadFile(hRead, buffer, toRead, &bytesRead, nullptr) && bytesRead > 0) {
                        buffer[bytesRead] = 0;
                        output += buffer;
                    }
                }

                DWORD waitRes = WaitForSingleObject(pi.hProcess, 30);
                if (waitRes == WAIT_OBJECT_0) {
                    // Process exited - drain remaining buffer
                    while (PeekNamedPipe(hRead, nullptr, 0, nullptr, &bytesAvail, nullptr) && bytesAvail > 0) {
                        DWORD bytesRead = 0;
                        DWORD toRead = (bytesAvail < sizeof(buffer) - 1) ? bytesAvail : (sizeof(buffer) - 1);
                        if (ReadFile(hRead, buffer, toRead, &bytesRead, nullptr) && bytesRead > 0) {
                            buffer[bytesRead] = 0;
                            output += buffer;
                        } else {
                            break;
                        }
                    }
                    break;
                }

                if (GetTickCount() - startTime > 4000) {
                    // Force terminate if hung
                    TerminateProcess(pi.hProcess, 1);
                    break;
                }
            }

            CloseHandle(pi.hProcess);
            CloseHandle(hRead);

            int wlen = MultiByteToWideChar(CP_UTF8, 0, output.c_str(), -1, nullptr, 0);
            if (wlen > 0) {
                std::wstring wout(wlen - 1, 0);
                MultiByteToWideChar(CP_UTF8, 0, output.c_str(), -1, &wout[0], wlen);
                return wout;
            }
            return L"Done.";
        }
        CloseHandle(hWrite);
        CloseHandle(hRead);
        return L"Failed to start ADB executable.";
    }

    bool ConnectAdb(int port, std::wstring& outResult) {
        std::wstring target = L"127.0.0.1:" + std::to_wstring(port);
        outResult = RunAdb(L"connect " + target);
        std::wstring lower = outResult;
        for (auto& c : lower) c = towlower(c);

        bool ok = (lower.find(L"connected to " + target) != std::wstring::npos ||
                   lower.find(L"already connected") != std::wstring::npos ||
                   (lower.find(L"connected") != std::wstring::npos &&
                    lower.find(L"cannot") == std::wstring::npos &&
                    lower.find(L"failed") == std::wstring::npos &&
                    lower.find(L"unable") == std::wstring::npos));
        if (ok) {
            Log(L"ADB Connected to " + target, L"SUCCESS");
        } else {
            Log(L"ADB Connect to " + target + L" failed: " + outResult, L"WARN");
        }
        return ok;
    }

    bool DisconnectAdb(int port, std::wstring& outResult) {
        std::wstring target = L"127.0.0.1:" + std::to_wstring(port);
        outResult = RunAdb(L"disconnect " + target);
        return true;
    }

    std::vector<std::wstring> GetAdbPackages(int port) {
        std::wstring target = L"127.0.0.1:" + std::to_wstring(port);
        std::wstring raw = RunAdb(L"-s " + target + L" shell pm list packages");
        std::vector<std::wstring> list;
        std::wstringstream ss(raw);
        std::wstring line;
        while (std::getline(ss, line)) {
            while (!line.empty() && (line.back() == L'\r' || line.back() == L'\n' || line.back() == L' ')) {
                line.pop_back();
            }
            if (line.rfind(L"package:", 0) == 0 && line.length() > 8) {
                list.push_back(line.substr(8));
            }
        }
        return list;
    }

    int DebloatEmulator(int port, std::vector<std::wstring>& uninstalledList) {
        std::wstring target = L"127.0.0.1:" + std::to_wstring(port);
        const std::vector<std::wstring> bloatTargets = {
            L"com.bluestacks.gamecenter",
            L"com.bluestacks.launcher",
            L"com.bluestacks.home",
            L"com.bluestacks.quest",
            L"com.bluestacks.nowgg",
            L"com.google.android.gms",
            L"com.android.vending",
            L"com.google.android.apps.games",
            L"com.google.android.play.games",
            L"com.google.android.feedback",
            L"com.android.chrome"
        };

        int count = 0;
        for (const auto& pkg : bloatTargets) {
            std::wstring res = RunAdb(L"-s " + target + L" shell pm uninstall -k --user 0 " + pkg);
            if (res.find(L"Success") != std::wstring::npos) {
                count++;
                uninstalledList.push_back(pkg);
                Log(L"Uninstalled bloat: " + pkg, L"INFO");
            } else {
                // Try disable
                RunAdb(L"-s " + target + L" shell pm disable-user --user 0 " + pkg);
            }
        }
        return count;
    }

    // --- AUTHENTIC GAME LAUNCHER & OPTIMIZATION ENGINE (101% REAL, NON-FAKE) ---

    bool LaunchGame(const std::string& game) {
        WCHAR localAppData[MAX_PATH];
        SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData);
        WCHAR appData[MAX_PATH];
        SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData);
        WCHAR progFilesX86[MAX_PATH];
        SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILESX86, nullptr, 0, progFilesX86);
        WCHAR progFiles[MAX_PATH];
        SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, progFiles);

        if (game == "roblox") {
            // 1. Check Bloxstrap executable
            std::wstring bloxstrap = std::wstring(localAppData) + L"\\Bloxstrap\\Bloxstrap.exe";
            if (GetFileAttributesW(bloxstrap.c_str()) != INVALID_FILE_ATTRIBUTES) {
                HINSTANCE h = ShellExecuteW(nullptr, L"open", bloxstrap.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                if ((INT_PTR)h > 32) {
                    Log(L"Launched Bloxstrap Client", L"SUCCESS");
                    return true;
                }
            }
            // 2. Scan %LocalAppData%\Roblox\Versions for RobloxPlayerBeta.exe
            std::wstring robloxVersions = std::wstring(localAppData) + L"\\Roblox\\Versions\\*";
            WIN32_FIND_DATAW fd;
            HANDLE hFind = FindFirstFileW(robloxVersions.c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                        std::wstring exe = std::wstring(localAppData) + L"\\Roblox\\Versions\\" + fd.cFileName + L"\\RobloxPlayerBeta.exe";
                        if (GetFileAttributesW(exe.c_str()) != INVALID_FILE_ATTRIBUTES) {
                            FindClose(hFind);
                            HINSTANCE h = ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                            if ((INT_PTR)h > 32) {
                                Log(L"Launched RobloxPlayerBeta.exe", L"SUCCESS");
                                return true;
                            }
                        }
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
            // 3. Native Windows roblox-player URI Protocol
            HINSTANCE h = ShellExecuteW(nullptr, L"open", L"roblox-player:1", nullptr, nullptr, SW_SHOWNORMAL);
            if ((INT_PTR)h > 32) {
                Log(L"Invoked roblox-player: URI Protocol", L"SUCCESS");
                return true;
            }
            Log(L"Could not launch Roblox automatically. Please launch via Roblox website or Bloxstrap.", L"WARN");
            return false;
        }
        else if (game == "valorant") {
            // 1. Riot Client Services paths
            std::vector<std::wstring> riotPaths = {
                L"C:\\Riot Games\\Riot Client\\RiotClientServices.exe",
                L"D:\\Riot Games\\Riot Client\\RiotClientServices.exe",
                L"E:\\Riot Games\\Riot Client\\RiotClientServices.exe"
            };
            for (const auto& p : riotPaths) {
                if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    HINSTANCE h = ShellExecuteW(nullptr, L"open", p.c_str(), L"--launch-product=valorant --launch-patchline=live", nullptr, SW_SHOWNORMAL);
                    if ((INT_PTR)h > 32) {
                        Log(L"Launched VALORANT via Riot Client Services", L"SUCCESS");
                        return true;
                    }
                }
            }
            // 2. Direct VALORANT.exe
            std::vector<std::wstring> valPaths = {
                L"C:\\Riot Games\\VALORANT\\live\\VALORANT.exe",
                L"D:\\Riot Games\\VALORANT\\live\\VALORANT.exe",
                L"E:\\Riot Games\\VALORANT\\live\\VALORANT.exe"
            };
            for (const auto& p : valPaths) {
                if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    HINSTANCE h = ShellExecuteW(nullptr, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    if ((INT_PTR)h > 32) {
                        Log(L"Launched VALORANT directly", L"SUCCESS");
                        return true;
                    }
                }
            }
            Log(L"VALORANT or Riot Client not found in standard paths (C:\\Riot Games).", L"WARN");
            return false;
        }
        else if (game == "fivem") {
            // 1. FiveM.exe in LocalAppData
            std::wstring fivemPath = std::wstring(localAppData) + L"\\FiveM\\FiveM.exe";
            if (GetFileAttributesW(fivemPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
                HINSTANCE h = ShellExecuteW(nullptr, L"open", fivemPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                if ((INT_PTR)h > 32) {
                    Log(L"Launched FiveM Client", L"SUCCESS");
                    return true;
                }
            }
            // 2. fivem:// URI Protocol
            HINSTANCE h = ShellExecuteW(nullptr, L"open", L"fivem://", nullptr, nullptr, SW_SHOWNORMAL);
            if ((INT_PTR)h > 32) {
                Log(L"Invoked fivem:// URI Protocol", L"SUCCESS");
                return true;
            }
            Log(L"FiveM client not found at %LocalAppData%\\FiveM\\FiveM.exe.", L"WARN");
            return false;
        }
        else if (game == "minecraft_java") {
            // 1. Official and popular Minecraft launchers
            std::vector<std::wstring> mcPaths = {
                std::wstring(localAppData) + L"\\Programs\\Minecraft Launcher\\MinecraftLauncher.exe",
                std::wstring(progFilesX86) + L"\\Minecraft Launcher\\MinecraftLauncher.exe",
                std::wstring(progFiles) + L"\\Minecraft Launcher\\MinecraftLauncher.exe",
                L"C:\\XboxGames\\Minecraft Launcher\\Content\\Minecraft.exe",
                std::wstring(appData) + L"\\PrismLauncher\\PrismLauncher.exe"
            };
            for (const auto& p : mcPaths) {
                if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    HINSTANCE h = ShellExecuteW(nullptr, L"open", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    if ((INT_PTR)h > 32) {
                        Log(L"Launched Minecraft Java Launcher", L"SUCCESS");
                        return true;
                    }
                }
            }
            // 2. minecraft: URI Protocol
            HINSTANCE h = ShellExecuteW(nullptr, L"open", L"minecraft:", nullptr, nullptr, SW_SHOWNORMAL);
            if ((INT_PTR)h > 32) {
                Log(L"Invoked minecraft: URI Protocol", L"SUCCESS");
                return true;
            }
            Log(L"Minecraft Java Launcher not detected in standard directories.", L"WARN");
            return false;
        }
        else if (game == "minecraft_bedrock") {
            // Bedrock is a UWP app launched instantly via minecraft://
            HINSTANCE h = ShellExecuteW(nullptr, L"open", L"minecraft://", nullptr, nullptr, SW_SHOWNORMAL);
            if ((INT_PTR)h > 32) {
                Log(L"Launched Minecraft Bedrock via UWP protocol (minecraft://)", L"SUCCESS");
                return true;
            }
            Log(L"Failed to launch Minecraft Bedrock UWP protocol.", L"WARN");
            return false;
        }
        return false;
    }

    static bool CleanFolderRecursive(const std::wstring& path, int depth = 0) {
        if (depth > 8) return false;
        DWORD rootAttr = GetFileAttributesW(path.c_str());
        if (rootAttr == INVALID_FILE_ATTRIBUTES) return false;
        if (rootAttr & FILE_ATTRIBUTE_REPARSE_POINT) return false;

        std::wstring pattern = path + L"\\*";
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return false;

        bool anyDeleted = false;
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring full = path + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
                if (CleanFolderRecursive(full, depth + 1)) anyDeleted = true;
                SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                if (RemoveDirectoryW(full.c_str())) anyDeleted = true;
            } else {
                SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileW(full.c_str())) anyDeleted = true;
            }
        } while (FindNextFileW(hFind, &fd));

        FindClose(hFind);
        return anyDeleted;
    }

    // --- Shared Game Mode Helpers ---
    static void GameEnsureDirRecursive(const std::wstring& dir) {
        if (dir.empty()) return;
        size_t pos = 0;
        if (dir.size() >= 3 && dir[1] == L':' && (dir[2] == L'\\' || dir[2] == L'/')) {
            pos = 3;
        }
        while (pos <= dir.size()) {
            size_t next = dir.find_first_of(L"\\/", pos);
            std::wstring sub = (next == std::wstring::npos) ? dir : dir.substr(0, next);
            if (!sub.empty() && !(sub.size() == 2 && sub[1] == L':')) {
                CreateDirectoryW(sub.c_str(), nullptr);
            }
            if (next == std::wstring::npos) break;
            pos = next + 1;
        }
    }

    static bool GameWriteUtf8File(const std::wstring& path, const std::string& content) {
        size_t slash = path.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            GameEnsureDirRecursive(path.substr(0, slash));
        }
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return false;
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.close();
        return out.good();
    }

    static bool GameReadUtf8File(const std::wstring& path, std::string& outContent) {
        std::ifstream in(path, std::ios::binary);
        if (!in.is_open()) return false;
        outContent.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return true;
    }

    static void GameSetRegistrySz(HKEY root, const std::wstring& subKey, const std::wstring& valueName, const std::wstring& valueData) {
        HKEY hKey = nullptr;
        if (RegCreateKeyExW(root, subKey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
            RegSetValueExW(hKey, valueName.c_str(), 0, REG_SZ,
                           reinterpret_cast<const BYTE*>(valueData.c_str()),
                           static_cast<DWORD>((valueData.size() + 1) * sizeof(wchar_t)));
            RegCloseKey(hKey);
        }
    }

    static void GameSetIfeoPerfOptions(const std::wstring& exeFileName, bool highCpu, bool highIo) {
        if (!highCpu && !highIo) return;
        std::wstring subKey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\" + exeFileName + L"\\PerfOptions";
        HKEY hKey = nullptr;
        if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, subKey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
            if (highCpu) {
                DWORD prio = 3; // High
                RegSetValueExW(hKey, L"CpuPriorityClass", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&prio), sizeof(prio));
            }
            if (highIo) {
                DWORD ioPrio = 2; // High
                RegSetValueExW(hKey, L"IoPriority", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&ioPrio), sizeof(ioPrio));
            }
            RegCloseKey(hKey);
        }
    }

    static void GameRegisterExePrefs(const std::wstring& exeOrFullPath, bool highGpu, bool disableFse, bool highDpi) {
        if (exeOrFullPath.empty()) return;
        if (highGpu) {
            GameSetRegistrySz(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", exeOrFullPath, L"GpuPreference=2;");
        }
        if (disableFse || highDpi) {
            std::wstring layer = L"~";
            if (disableFse) layer += L" DISABLEDXMAXIMIZEDWINDOWEDMODE";
            if (highDpi) layer += L" HIGHDPIAWARE";
            GameSetRegistrySz(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers", exeOrFullPath, layer);
        }
    }

    static std::vector<std::wstring> GameFindRunningExePaths(const std::wstring& targetExeName, bool boostPriority = false) {
        std::vector<std::wstring> paths;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return paths;
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, targetExeName.c_str()) == 0) {
                    DWORD access = boostPriority ? (PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_INFORMATION)
                                                 : PROCESS_QUERY_LIMITED_INFORMATION;
                    HANDLE hProc = OpenProcess(access, FALSE, pe.th32ProcessID);
                    if (!hProc && boostPriority) {
                        hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                    }
                    if (hProc) {
                        WCHAR fullPath[MAX_PATH]{};
                        DWORD sz = MAX_PATH;
                        if (QueryFullProcessImageNameW(hProc, 0, fullPath, &sz) && sz > 0) {
                            paths.emplace_back(fullPath);
                        }
                        if (boostPriority) {
                            SetPriorityClass(hProc, HIGH_PRIORITY_CLASS);
                        }
                        CloseHandle(hProc);
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
        return paths;
    }

    static void GameUpsertXmlNamedTag(std::string& xml, const std::string& tagType, const std::string& attrName, const std::string& value) {
        std::string openNeedle = "<" + tagType + " name=\"" + attrName + "\">";
        std::string closeTag = "</" + tagType + ">";
        size_t pos = xml.find(openNeedle);
        if (pos != std::string::npos) {
            size_t valStart = pos + openNeedle.size();
            size_t valEnd = xml.find(closeTag, valStart);
            if (valEnd != std::string::npos) {
                xml.replace(valStart, valEnd - valStart, value);
                return;
            }
        }
        size_t propsEnd = xml.find("</Properties>");
        if (propsEnd != std::string::npos) {
            std::string entry = "      " + openNeedle + value + closeTag + "\n";
            xml.insert(propsEnd, entry);
        }
    }

    static void GameUpsertIniKey(std::string& ini, const std::string& sectionHeader, const std::string& key, const std::string& value) {
        std::string targetPrefix = key + "=";
        std::string replacement = key + "=" + value;
        size_t searchStart = 0;
        size_t sectionEnd = ini.size();

        if (!sectionHeader.empty()) {
            size_t secPos = ini.find(sectionHeader);
            if (secPos != std::string::npos) {
                searchStart = ini.find('\n', secPos);
                searchStart = (searchStart == std::string::npos) ? ini.size() : searchStart + 1;
                size_t nextSec = ini.find("\n[", searchStart);
                if (nextSec != std::string::npos) sectionEnd = nextSec + 1;
            } else {
                if (!ini.empty() && ini.back() != '\n') ini += "\n";
                ini += sectionHeader + "\n" + replacement + "\n";
                return;
            }
        }

        size_t lineStart = searchStart;
        while (lineStart < sectionEnd) {
            size_t nl = ini.find('\n', lineStart);
            size_t lineEnd = (nl == std::string::npos || nl >= sectionEnd) ? sectionEnd : nl;
            size_t cleanEnd = (lineEnd > lineStart && ini[lineEnd - 1] == '\r') ? (lineEnd - 1) : lineEnd;
            if (cleanEnd >= lineStart + targetPrefix.size() &&
                ini.compare(lineStart, targetPrefix.size(), targetPrefix) == 0) {
                ini.replace(lineStart, cleanEnd - lineStart, replacement);
                return;
            }
            if (nl == std::string::npos || nl >= sectionEnd) break;
            lineStart = nl + 1;
        }

        std::string ins = replacement + "\n";
        if (sectionEnd > 0 && ini[sectionEnd - 1] != '\n') ins = "\n" + ins;
        ini.insert(sectionEnd, ins);
    }

    // 1. ROBLOX
    bool OptimizeRoblox(int targetFps, const std::string& graphicsApi, const std::string& lightingMode,
                        bool lowLOD, bool exclusiveFullscreen, bool disableTelemetry, bool perfTextures, bool highGpu) {
        WCHAR localAppData[MAX_PATH];
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) return false;
        std::wstring localApp(localAppData);

        int effectiveFps = (targetFps > 0) ? targetFps : 9999;

        std::string json = "{\n";
        json += "  \"DFIntTaskSchedulerTargetFps\": " + std::to_string(effectiveFps) + ",\n";
        json += "  \"FFlagTaskSchedulerLimitTargetFpsTo2402\": false,\n";
        json += "  \"FFlagGameBasicSettingsFramerateCap5\": true,\n";

        if (graphicsApi == "vulkan") {
            json += "  \"FFlagDebugGraphicsPreferVulkan\": true,\n";
            json += "  \"FFlagDebugGraphicsDisableDirect3D11\": false,\n";
        } else if (graphicsApi == "d3d10") {
            json += "  \"FFlagDebugGraphicsPreferD3D11\": false,\n";
            json += "  \"FFlagDebugGraphicsDisableDirect3D11\": true,\n";
        } else if (graphicsApi == "opengl") {
            json += "  \"FFlagDebugGraphicsDisableOpenGL\": false,\n";
            json += "  \"FFlagDebugGraphicsPreferOpenGL\": true,\n";
        } else {
            json += "  \"FFlagDebugGraphicsPreferD3D11\": true,\n";
            json += "  \"FFlagDebugGraphicsDisableDirect3D11\": false,\n";
        }

        if (lightingMode == "quality") {
            json += "  \"FIntRenderShadowIntensity\": 100,\n";
            json += "  \"FFlagFastGPULightCulling3\": true,\n";
        } else if (lightingMode == "balanced") {
            json += "  \"FIntRenderShadowIntensity\": 50,\n";
            json += "  \"FFlagFastGPULightCulling3\": true,\n";
        } else {
            json += "  \"FIntRenderShadowIntensity\": 0,\n";
            json += "  \"FFlagFastGPULightCulling3\": true,\n";
        }

        if (lowLOD) {
            json += "  \"DFIntCSGLevelOfDetailSwitchingDistance\": 0,\n";
            json += "  \"DFIntCSGLevelOfDetailSwitchingDistanceL1\": 0,\n";
            json += "  \"DFIntCSGLevelOfDetailSwitchingDistanceL2\": 0,\n";
            json += "  \"DFIntCSGLevelOfDetailSwitchingDistanceL3\": 0,\n";
        }

        if (exclusiveFullscreen) {
            json += "  \"FFlagHandleAltEnterFullscreenManually\": false,\n";
        }

        if (disableTelemetry) {
            json += "  \"DFFlagDisableTelemetry\": true,\n";
            json += "  \"FFlagDebugDisableTelemetry\": true,\n";
            json += "  \"DFStringCrashUploadToBacktracePercentage\": \"0\",\n";
            json += "  \"DFStringCrashUploadToBacktraceBlackholeToken\": \"0\",\n";
        }

        if (perfTextures) {
            json += "  \"DFFlagTextureQualityOverrideEnabled\": true,\n";
            json += "  \"DFIntTextureQualityOverride\": 1,\n";
        }

        json += "  \"FFlagFixGraphicsQuality\": true\n";
        json += "}\n";

        int writtenFlagsCount = 0;
        if (GameWriteUtf8File(localApp + L"\\Roblox\\ClientSettings\\ClientAppSettings.json", json)) {
            writtenFlagsCount++;
        }

        // Write to Bloxstrap and Fishstrap ClientSettings if present
        const wchar_t* bootstrappers[] = { L"\\Bloxstrap", L"\\Fishstrap" };
        for (const wchar_t* bs : bootstrappers) {
            std::wstring bsRoot = localApp + bs;
            if (GetFileAttributesW(bsRoot.c_str()) != INVALID_FILE_ATTRIBUTES) {
                if (GameWriteUtf8File(bsRoot + L"\\Modifications\\ClientSettings\\ClientAppSettings.json", json)) {
                    writtenFlagsCount++;
                }
            }
        }

        std::vector<std::wstring> rbxExePaths = GameFindRunningExePaths(L"RobloxPlayerBeta.exe", true);
        std::vector<std::wstring> versionRoots = {
            localApp + L"\\Roblox\\Versions",
            L"C:\\Program Files (x86)\\Roblox\\Versions",
            L"C:\\Program Files\\Roblox\\Versions"
        };

        // Enumerate all Roblox Versions directories across LocalAppData and Program Files
        for (const auto& vRoot : versionRoots) {
            if (GetFileAttributesW(vRoot.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
            WIN32_FIND_DATAW fd{};
            HANDLE hFind = FindFirstFileW((vRoot + L"\\*").c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                        wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
                        std::wstring verDir = vRoot + L"\\" + fd.cFileName;
                        if (GameWriteUtf8File(verDir + L"\\ClientSettings\\ClientAppSettings.json", json)) {
                            writtenFlagsCount++;
                        }
                        std::wstring exeCandidate = verDir + L"\\RobloxPlayerBeta.exe";
                        if (GetFileAttributesW(exeCandidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                            rbxExePaths.push_back(exeCandidate);
                        }
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
        }

        // Patch GlobalBasicSettings_13.xml (Desktop + MS Store UWP) so Roblox native FramerateCap matches targetFps
        std::vector<std::wstring> xmlCandidates = { localApp + L"\\Roblox\\GlobalBasicSettings_13.xml" };
        WIN32_FIND_DATAW pkgFd{};
        HANDLE hPkg = FindFirstFileW((localApp + L"\\Packages\\ROBLOXCORPORATION.ROBLOX_*").c_str(), &pkgFd);
        if (hPkg != INVALID_HANDLE_VALUE) {
            do {
                if (pkgFd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    std::wstring pkgRoot = localApp + L"\\Packages\\" + pkgFd.cFileName;
                    xmlCandidates.push_back(pkgRoot + L"\\LocalState\\GlobalBasicSettings_13.xml");
                    if (highGpu) {
                        std::wstring aumid = std::wstring(pkgFd.cFileName) + L"!App";
                        GameSetRegistrySz(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", aumid, L"GpuPreference=2;");
                    }
                }
            } while (FindNextFileW(hPkg, &pkgFd));
            FindClose(hPkg);
        }

        int xmlPatched = 0;
        for (const auto& xmlPath : xmlCandidates) {
            std::string xml;
            if (GameReadUtf8File(xmlPath, xml)) {
                GameUpsertXmlNamedTag(xml, "int", "FramerateCap", std::to_string(effectiveFps));
                if (exclusiveFullscreen) {
                    GameUpsertXmlNamedTag(xml, "bool", "Fullscreen", "true");
                }
                if (lightingMode == "performance") {
                    GameUpsertXmlNamedTag(xml, "token", "SavedQualityLevel", "1");
                }
                if (GameWriteUtf8File(xmlPath, xml)) {
                    xmlPatched++;
                }
            }
        }

        // Register FULL RobloxPlayerBeta.exe paths for High-Performance GPU + FSE Optimization disable
        std::sort(rbxExePaths.begin(), rbxExePaths.end());
        rbxExePaths.erase(std::unique(rbxExePaths.begin(), rbxExePaths.end()), rbxExePaths.end());
        for (const auto& exePath : rbxExePaths) {
            GameRegisterExePrefs(exePath, highGpu, exclusiveFullscreen, true);
        }

        // Process Priority Registry (IFEO PerfOptions)
        GameSetIfeoPerfOptions(L"RobloxPlayerBeta.exe", true, true);

        Log(L"Roblox unlocked -> FPS " + std::to_wstring(effectiveFps) +
            L" | ClientSettings files: " + std::to_wstring(writtenFlagsCount) +
            L" | XML FramerateCap patched: " + std::to_wstring(xmlPatched), L"SUCCESS");
        return writtenFlagsCount > 0 || xmlPatched > 0;
    }

    static void GameUpsertColonKey(std::string& txt, const std::string& key, const std::string& value) {
        std::string prefix = key + ":";
        std::string replacement = prefix + value;
        size_t lineStart = 0;
        while (lineStart < txt.size()) {
            size_t nl = txt.find('\n', lineStart);
            size_t lineEnd = (nl == std::string::npos) ? txt.size() : nl;
            size_t cleanEnd = (lineEnd > lineStart && txt[lineEnd - 1] == '\r') ? (lineEnd - 1) : lineEnd;
            if (cleanEnd >= lineStart + prefix.size() &&
                txt.compare(lineStart, prefix.size(), prefix) == 0) {
                txt.replace(lineStart, cleanEnd - lineStart, replacement);
                return;
            }
            if (nl == std::string::npos) break;
            lineStart = nl + 1;
        }
        if (!txt.empty() && txt.back() != '\n') txt += "\n";
        txt += replacement + "\n";
    }

    static bool GameReadColonKey(const std::string& txt, const std::string& key, std::string& outVal) {
        std::string prefix = key + ":";
        size_t lineStart = 0;
        while (lineStart < txt.size()) {
            size_t nl = txt.find('\n', lineStart);
            size_t lineEnd = (nl == std::string::npos) ? txt.size() : nl;
            size_t cleanEnd = (lineEnd > lineStart && txt[lineEnd - 1] == '\r') ? (lineEnd - 1) : lineEnd;
            if (cleanEnd >= lineStart + prefix.size() &&
                txt.compare(lineStart, prefix.size(), prefix) == 0) {
                outVal = txt.substr(lineStart + prefix.size(), cleanEnd - (lineStart + prefix.size()));
                return true;
            }
            if (nl == std::string::npos) break;
            lineStart = nl + 1;
        }
        return false;
    }

    static void GameFindFilesByNameRecursive(const std::wstring& rootDir, const std::wstring& fileName,
                                             int maxDepth, std::vector<std::wstring>& outPaths) {
        if (maxDepth < 0 || GetFileAttributesW(rootDir.c_str()) == INVALID_FILE_ATTRIBUTES) return;
        std::wstring exact = rootDir + L"\\" + fileName;
        if (GetFileAttributesW(exact.c_str()) != INVALID_FILE_ATTRIBUTES) {
            outPaths.push_back(exact);
        }
        if (maxDepth == 0) return;
        WIN32_FIND_DATAW fd{};
        HANDLE hFind = FindFirstFileW((rootDir + L"\\*").c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
                GameFindFilesByNameRecursive(rootDir + L"\\" + fd.cFileName, fileName, maxDepth - 1, outPaths);
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    static void GameBoostProcessPrefix(const std::wstring& exePrefixLower, std::vector<std::wstring>& outPaths, bool boostPriority) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) return;
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                std::wstring procName = pe.szExeFile;
                std::transform(procName.begin(), procName.end(), procName.begin(), ::towlower);
                if (procName.rfind(exePrefixLower, 0) == 0) {
                    DWORD access = boostPriority ? (PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_INFORMATION)
                                                 : PROCESS_QUERY_LIMITED_INFORMATION;
                    HANDLE hProc = OpenProcess(access, FALSE, pe.th32ProcessID);
                    if (!hProc && boostPriority) hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                    if (hProc) {
                        WCHAR fullPath[MAX_PATH]{};
                        DWORD sz = MAX_PATH;
                        if (QueryFullProcessImageNameW(hProc, 0, fullPath, &sz) && sz > 0) {
                            outPaths.emplace_back(fullPath);
                        }
                        if (boostPriority) SetPriorityClass(hProc, HIGH_PRIORITY_CLASS);
                        CloseHandle(hProc);
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }

    // 2. VALORANT
    bool OptimizeValorant(int fpsLimit, const std::string& fullscreenMode, bool highCpuPriority,
                          bool highIoPriority, bool disableFse, bool nvidiaReflex, bool compSettings, bool netThrottling) {
        std::vector<std::wstring> exes = { L"VALORANT-Win64-Shipping.exe", L"VALORANT.exe" };
        for (const auto& exe : exes) {
            if (highCpuPriority || highIoPriority) {
                GameSetIfeoPerfOptions(exe, highCpuPriority, highIoPriority);
            }
        }

        // Discover full VALORANT-Win64-Shipping.exe paths (running + RiotClientInstalls.json + common drives)
        std::vector<std::wstring> valExePaths = GameFindRunningExePaths(L"VALORANT-Win64-Shipping.exe", highCpuPriority);
        for (const auto& vp : GameFindRunningExePaths(L"VALORANT.exe", highCpuPriority)) {
            valExePaths.push_back(vp);
        }
        for (wchar_t drv = L'C'; drv <= L'F'; ++drv) {
            std::wstring candidate = std::wstring(1, drv) + L":\\Riot Games\\VALORANT\\live\\ShooterGame\\Binaries\\Win64\\VALORANT-Win64-Shipping.exe";
            if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                valExePaths.push_back(candidate);
            }
        }
        std::sort(valExePaths.begin(), valExePaths.end());
        valExePaths.erase(std::unique(valExePaths.begin(), valExePaths.end()), valExePaths.end());
        for (const auto& exePath : valExePaths) {
            GameRegisterExePrefs(exePath, true, disableFse, true);
        }

        int patchedIniCount = 0;
        WCHAR localAppData[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) {
            std::wstring valConfigBase = std::wstring(localAppData) + L"\\VALORANT\\Saved\\Config";
            WIN32_FIND_DATAW fd{};
            HANDLE hFind = FindFirstFileW((valConfigBase + L"\\*").c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                        wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0 &&
                        _wcsicmp(fd.cFileName, L"CrashReportClient") != 0) {
                        const wchar_t* subDirs[] = { L"\\WindowsClient\\GameUserSettings.ini", L"\\Windows\\GameUserSettings.ini" };
                        for (const wchar_t* relIni : subDirs) {
                            std::wstring iniPath = valConfigBase + L"\\" + fd.cFileName + relIni;
                            std::string content;
                            if (!GameReadUtf8File(iniPath, content)) continue;

                            const std::string shooterSec = "[/Script/ShooterGame.ShooterGameUserSettings]";
                            const std::string scaleSec = "[ScalabilityGroups]";
                            std::string fpsVal = (fpsLimit > 0) ? (std::to_string(fpsLimit) + ".000000") : "0.000000";
                            std::string fsMode = (fullscreenMode == "exclusive") ? "0" : "1";

                            GameUpsertIniKey(content, shooterSec, "bUseVSync", "False");
                            GameUpsertIniKey(content, shooterSec, "FrameRateLimit", fpsVal);
                            GameUpsertIniKey(content, shooterSec, "FullscreenMode", fsMode);
                            GameUpsertIniKey(content, shooterSec, "LastConfirmedFullscreenMode", fsMode);
                            if (nvidiaReflex) {
                                GameUpsertIniKey(content, shooterSec, "bEnableNVIDIAAndReflex", "True");
                            }
                            if (compSettings) {
                                GameUpsertIniKey(content, scaleSec, "sg.ShadowQuality", "0");
                                GameUpsertIniKey(content, scaleSec, "sg.PostProcessQuality", "0");
                                GameUpsertIniKey(content, scaleSec, "sg.FoliageQuality", "0");
                                GameUpsertIniKey(content, scaleSec, "sg.EffectsQuality", "0");
                            }

                            if (GameWriteUtf8File(iniPath, content)) {
                                patchedIniCount++;
                            }
                        }
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
        }

        if (netThrottling) {
            HKEY hNet = nullptr;
            if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile",
                                0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &hNet, nullptr) == ERROR_SUCCESS) {
                DWORD noThrottle = 0xFFFFFFFF;
                DWORD zeroLatency = 0;
                RegSetValueExW(hNet, L"NetworkThrottlingIndex", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&noThrottle), sizeof(noThrottle));
                RegSetValueExW(hNet, L"SystemResponsiveness", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&zeroLatency), sizeof(zeroLatency));
                RegCloseKey(hNet);
            }
        }

        Log(L"VALORANT IFEO, GPU (" + std::to_wstring(valExePaths.size()) + L" exe), INI (" + std::to_wstring(patchedIniCount) + L" files) Optimized", L"SUCCESS");
        return true;
    }

    // 3. FIVEM (GTA RP)
    bool OptimizeFiveM(const std::string& textureBudget, int refreshRate, bool cleanCache,
                       bool cleanCrashDumps, bool highCpuPriority, bool tuneSettingsXml, bool hyperthreading) {
        WCHAR localAppData[MAX_PATH];
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) return false;
        std::wstring localApp(localAppData);

        if (cleanCache) {
            CleanFolderRecursive(localApp + L"\\FiveM\\FiveM.app\\data\\cache");
            CleanFolderRecursive(localApp + L"\\FiveM\\FiveM.app\\data\\server-cache");
            CleanFolderRecursive(localApp + L"\\FiveM\\FiveM.app\\data\\server-cache-priv");
        }

        if (cleanCrashDumps) {
            CleanFolderRecursive(localApp + L"\\FiveM\\FiveM.app\\crashes");
        }

        std::wstring fivemApp = localApp + L"\\FiveM\\FiveM.app";
        if (GetFileAttributesW(fivemApp.c_str()) != INVALID_FILE_ATTRIBUTES) {
            int scrW = GetSystemMetrics(SM_CXSCREEN);
            int scrH = GetSystemMetrics(SM_CYSCREEN);
            if (scrW <= 0) scrW = 1920;
            if (scrH <= 0) scrH = 1080;

            std::string cmdContent = "-textureBudgetMultiplier " + textureBudget + "\n";
            cmdContent += "-refreshrate " + std::to_string(refreshRate > 0 ? refreshRate : 144) + "\n";
            cmdContent += "-novsync\n";
            cmdContent += "-width " + std::to_string(scrW) + "\n-height " + std::to_string(scrH) + "\n-fullscreen\n";
            if (hyperthreading) {
                cmdContent += "-disableHyperthreading=false\n";
            }
            GameWriteUtf8File(fivemApp + L"\\commandline.txt", cmdContent);
        }

        if (tuneSettingsXml) {
            std::vector<std::wstring> xmlCandidates;
            WCHAR myDocs[MAX_PATH];
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, myDocs))) {
                xmlCandidates.push_back(std::wstring(myDocs) + L"\\Rockstar Games\\GTA V\\settings.xml");
            }
            WCHAR userProf[MAX_PATH];
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, userProf))) {
                xmlCandidates.push_back(std::wstring(userProf) + L"\\Documents\\Rockstar Games\\GTA V\\settings.xml");
                xmlCandidates.push_back(std::wstring(userProf) + L"\\OneDrive\\Documents\\Rockstar Games\\GTA V\\settings.xml");
            }
            std::sort(xmlCandidates.begin(), xmlCandidates.end());
            xmlCandidates.erase(std::unique(xmlCandidates.begin(), xmlCandidates.end()), xmlCandidates.end());

            for (const auto& settingsXml : xmlCandidates) {
                std::string xml;
                if (!GameReadUtf8File(settingsXml, xml)) continue;

                auto replaceAttr = [&](const std::string& tag, const std::string& replacement) {
                    size_t p = xml.find("<" + tag + " value=");
                    if (p != std::string::npos) {
                        size_t endTag = xml.find("/>", p);
                        if (endTag != std::string::npos) {
                            xml.replace(p, (endTag + 2) - p, "<" + tag + " value=\"" + replacement + "\" />");
                        }
                    }
                };

                replaceAttr("VSync", "0");
                replaceAttr("ShadowQuality", "0");
                replaceAttr("ReflectionQuality", "0");
                replaceAttr("PedLodBias", "-1.000000");
                replaceAttr("VehicleLodBias", "-1.000000");
                replaceAttr("MaxLodScale", "0.000000");

                GameWriteUtf8File(settingsXml, xml);
            }
        }

        std::vector<std::wstring> gtaExeNames = {
            L"GTA5.exe", L"FiveM.exe", L"FiveM_GTAProcess.exe",
            L"FiveM_b2699_GTAProcess.exe", L"FiveM_b2802_GTAProcess.exe",
            L"FiveM_b2944_GTAProcess.exe", L"FiveM_b3095_GTAProcess.exe",
            L"FiveM_b3258_GTAProcess.exe", L"FiveM_b3407_GTAProcess.exe"
        };
        std::vector<std::wstring> fullFiveMPaths;
        std::wstring subProcDir = fivemApp + L"\\data\\cache\\subprocess";
        if (GetFileAttributesW(subProcDir.c_str()) != INVALID_FILE_ATTRIBUTES) {
            WIN32_FIND_DATAW fd{};
            HANDLE hFind = FindFirstFileW((subProcDir + L"\\FiveM*.exe").c_str(), &fd);
            if (hFind != INVALID_HANDLE_VALUE) {
                do {
                    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                        gtaExeNames.emplace_back(fd.cFileName);
                        fullFiveMPaths.push_back(subProcDir + L"\\" + fd.cFileName);
                    }
                } while (FindNextFileW(hFind, &fd));
                FindClose(hFind);
            }
        }
        std::wstring topExe = fivemApp + L"\\FiveM.exe";
        if (GetFileAttributesW(topExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
            fullFiveMPaths.push_back(topExe);
        }
        GameBoostProcessPrefix(L"fivem", fullFiveMPaths, highCpuPriority);
        GameBoostProcessPrefix(L"gta5", fullFiveMPaths, highCpuPriority);

        if (highCpuPriority) {
            std::sort(gtaExeNames.begin(), gtaExeNames.end());
            gtaExeNames.erase(std::unique(gtaExeNames.begin(), gtaExeNames.end()), gtaExeNames.end());
            for (const auto& exe : gtaExeNames) {
                GameSetIfeoPerfOptions(exe, true, true);
            }
        }
        std::sort(fullFiveMPaths.begin(), fullFiveMPaths.end());
        fullFiveMPaths.erase(std::unique(fullFiveMPaths.begin(), fullFiveMPaths.end()), fullFiveMPaths.end());
        for (const auto& exePath : fullFiveMPaths) {
            GameRegisterExePrefs(exePath, true, true, true);
        }

        Log(L"FiveM texture budget (" + std::wstring(textureBudget.begin(), textureBudget.end()) + L"x), cache, GPU & settings.xml tuned", L"SUCCESS");
        return true;
    }

    // 4. MINECRAFT JAVA EDITION
    bool OptimizeMinecraftJava(int ramGb, int maxFps, bool aikarFlags, bool highDpiOverride,
                               bool highPerformanceGpu, bool patchOptionsTxt, bool cpuPriority) {
        WCHAR appData[MAX_PATH];
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData))) return false;

        std::wstring mcDir = std::wstring(appData) + L"\\.minecraft";
        GameEnsureDirRecursive(mcDir);

        int minRam = ramGb > 2 ? ramGb / 2 : 2;
        std::string jvmArgs = "-Xms" + std::to_string(minRam) + "G -Xmx" + std::to_string(ramGb) + "G";
        if (aikarFlags) {
            jvmArgs += " -XX:+UseG1GC -XX:+ParallelRefProcEnabled -XX:MaxGCPauseMillis=200 -XX:+UnlockExperimentalVMOptions -XX:+DisableExplicitGC -XX:+AlwaysPreTouch -XX:G1NewSizePercent=30 -XX:G1MaxNewSizePercent=40 -XX:G1ReservePercent=20 -XX:G1HeapWastePercent=5 -XX:G1MixedGCCountTarget=4 -XX:InitiatingHeapOccupancyPercent=15 -XX:G1MixedGCLiveThresholdPercent=90 -XX:G1RSetUpdatingPauseTimePercent=5 -XX:SurvivorRatio=32 -XX:+PerfDisableSharedMem -XX:MaxTenuringThreshold=1";
        }
        GameWriteUtf8File(mcDir + L"\\vortex_jvm_args.txt", jvmArgs);

        // Also update existing "javaArgs" fields inside launcher_profiles.json safely
        std::string profilesJson;
        if (GameReadUtf8File(mcDir + L"\\launcher_profiles.json", profilesJson)) {
            size_t pos = 0;
            int updatedProfiles = 0;
            while ((pos = profilesJson.find("\"javaArgs\"", pos)) != std::string::npos) {
                size_t colon = profilesJson.find(':', pos + 10);
                if (colon == std::string::npos) break;
                size_t qStart = profilesJson.find('"', colon + 1);
                if (qStart == std::string::npos) break;
                size_t qEnd = qStart + 1;
                while (qEnd < profilesJson.size()) {
                    if (profilesJson[qEnd] == '\\') { qEnd += 2; continue; }
                    if (profilesJson[qEnd] == '"') break;
                    qEnd++;
                }
                if (qEnd >= profilesJson.size()) break;
                profilesJson.replace(qStart + 1, qEnd - (qStart + 1), jvmArgs);
                pos = qStart + 1 + jvmArgs.size() + 1;
                updatedProfiles++;
            }
            if (updatedProfiles > 0) {
                GameWriteUtf8File(mcDir + L"\\launcher_profiles.json", profilesJson);
            }
        }

        if (patchOptionsTxt) {
            std::wstring optPath = mcDir + L"\\options.txt";
            std::string content;
            GameReadUtf8File(optPath, content);

            GameUpsertColonKey(content, "enableVsync", "false");
            GameUpsertColonKey(content, "maxFps", std::to_string(maxFps > 0 ? maxFps : 260));
            GameUpsertColonKey(content, "graphicsMode", "0");
            std::string curAo;
            if (GameReadColonKey(content, "ao", curAo) && (curAo == "true" || curAo == "false")) {
                GameUpsertColonKey(content, "ao", "false");
            } else {
                GameUpsertColonKey(content, "ao", "0");
            }
            GameUpsertColonKey(content, "entityShadows", "false");
            GameUpsertColonKey(content, "particles", "2");
            GameUpsertColonKey(content, "mipmapLevels", "0");

            GameWriteUtf8File(optPath, content);
        }

        if (cpuPriority) {
            GameSetIfeoPerfOptions(L"javaw.exe", true, true);
        }

        // Discover real javaw.exe full paths (running + MC runtime + standard JDK folders) for Registry
        std::vector<std::wstring> javawPaths = GameFindRunningExePaths(L"javaw.exe", cpuPriority);
        GameFindFilesByNameRecursive(L"C:\\Program Files (x86)\\Minecraft Launcher\\runtime", L"javaw.exe", 5, javawPaths);
        GameFindFilesByNameRecursive(L"C:\\Program Files\\Java", L"javaw.exe", 3, javawPaths);
        GameFindFilesByNameRecursive(L"C:\\Program Files\\Eclipse Adoptium", L"javaw.exe", 3, javawPaths);
        GameFindFilesByNameRecursive(L"C:\\Program Files\\Zulu", L"javaw.exe", 3, javawPaths);

        WCHAR localAppData[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) {
            WIN32_FIND_DATAW fd{};
            HANDLE hPkg = FindFirstFileW((std::wstring(localAppData) + L"\\Packages\\Microsoft.4297127D64EC6_*").c_str(), &fd);
            if (hPkg != INVALID_HANDLE_VALUE) {
                do {
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                        std::wstring runtimeDir = std::wstring(localAppData) + L"\\Packages\\" + fd.cFileName + L"\\LocalCache\\Local\\runtime";
                        GameFindFilesByNameRecursive(runtimeDir, L"javaw.exe", 5, javawPaths);
                    }
                } while (FindNextFileW(hPkg, &fd));
                FindClose(hPkg);
            }
        }

        std::sort(javawPaths.begin(), javawPaths.end());
        javawPaths.erase(std::unique(javawPaths.begin(), javawPaths.end()), javawPaths.end());
        for (const auto& jPath : javawPaths) {
            GameRegisterExePrefs(jPath, highPerformanceGpu, false, highDpiOverride);
        }

        Log(L"Minecraft Java Heap (" + std::to_wstring(ramGb) + L"GB), Aikar G1GC & " +
            std::to_wstring(javawPaths.size()) + L" javaw paths configured", L"SUCCESS");
        return true;
    }

    // 5. MINECRAFT BEDROCK EDITION
    bool OptimizeMinecraftBedrock(const std::string& msaa, bool disableVsync, bool unlockFps,
                                   bool reduceRenderSync, bool perfGraphics, bool highPerformanceGpu) {
        std::vector<std::wstring> optPaths;

        WCHAR localAppData[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) {
            std::wstring localApp(localAppData);
            optPaths.push_back(localApp + L"\\Packages\\Microsoft.MinecraftUWP_8wekyb3d8bbwe\\LocalState\\games\\com.mojang\\minecraftpe\\options.txt");
            optPaths.push_back(localApp + L"\\Packages\\Microsoft.MinecraftWindowsBeta_8wekyb3d8bbwe\\LocalState\\games\\com.mojang\\minecraftpe\\options.txt");
        }

        // Support GDK Bedrock (2025/2026) under %AppData%\Minecraft Bedrock\Users\*\games\com.mojang\minecraftpe\options.txt
        WCHAR appData[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData))) {
            const wchar_t* gdkRoots[] = { L"\\Minecraft Bedrock\\Users", L"\\Minecraft Bedrock Preview\\Users" };
            for (const wchar_t* relRoot : gdkRoots) {
                std::wstring usersDir = std::wstring(appData) + relRoot;
                WIN32_FIND_DATAW fd{};
                HANDLE hFind = FindFirstFileW((usersDir + L"\\*").c_str(), &fd);
                if (hFind != INVALID_HANDLE_VALUE) {
                    do {
                        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                            wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
                            optPaths.push_back(usersDir + L"\\" + fd.cFileName + L"\\games\\com.mojang\\minecraftpe\\options.txt");
                        }
                    } while (FindNextFileW(hFind, &fd));
                    FindClose(hFind);
                }
            }
        }

        int patchedCount = 0;
        for (const auto& optPath : optPaths) {
            std::string content;
            if (!GameReadUtf8File(optPath, content)) continue;

            if (disableVsync) GameUpsertColonKey(content, "gfx_vsync", "0");
            if (unlockFps) GameUpsertColonKey(content, "gfx_max_framerate", "0");
            if (reduceRenderSync) GameUpsertColonKey(content, "gfx_rendersynchronization", "0");
            if (perfGraphics) {
                GameUpsertColonKey(content, "gfx_fancygraphics", "0");
                GameUpsertColonKey(content, "gfx_raytracing", "0");
            }
            GameUpsertColonKey(content, "gfx_msaa", msaa.empty() ? "1" : msaa);

            if (GameWriteUtf8File(optPath, content)) {
                patchedCount++;
            }
        }

        GameSetIfeoPerfOptions(L"Minecraft.Windows.exe", true, true);

        if (highPerformanceGpu) {
            GameSetRegistrySz(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences",
                              L"Microsoft.MinecraftUWP_8wekyb3d8bbwe!App", L"GpuPreference=2;");
            GameSetRegistrySz(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences",
                              L"Microsoft.MinecraftWindowsBeta_8wekyb3d8bbwe!App", L"GpuPreference=2;");
            for (const auto& mcExe : GameFindRunningExePaths(L"Minecraft.Windows.exe", true)) {
                GameRegisterExePrefs(mcExe, true, false, false);
            }
        }

        Log(L"Minecraft Bedrock V-Sync:0, Unlocked FPS (" + std::to_wstring(patchedCount) + L" profiles) & GPU Applied", L"SUCCESS");
        return patchedCount > 0 || highPerformanceGpu;
    }


    OptimizerStatus GetStatus() {
        OptimizerStatus st;
        st.emuPid = FindEmuPid();
        st.emuRunning = (st.emuPid != 0);
        if (st.emuRunning) {
            st.emuName = L"Emulator Active";
            st.injectedModules = ListInjectedPayloads(st.emuPid);

            wchar_t coreMap[96] = { 0 };
            vx_ipc::MakeCoreMapName(st.emuPid, coreMap, 96);
            vx_ipc::StatusBlock coreSt{};
            if (ReadIpcStatus(coreMap, st.emuPid, coreSt)) {
                st.isInjected = (coreSt.armed != 0 || coreSt.hooksActive != 0) || !st.injectedModules.empty();
            } else {
                st.isInjected = !st.injectedModules.empty() || (isInjected && st.emuPid == activePid);
            }
        } else {
            st.emuName = L"Waiting for Emulator Launch";
            st.isInjected = false;
        }
        st.isAdmin = IsAdmin();
        return st;
    }
};

inline const std::wstring OptimizerEngine::PAYLOAD_CORE_NAME = L"vx_core.dll";
inline const std::wstring OptimizerEngine::PAYLOAD_EXC_NAME  = L"vx_sync.dll";
inline const std::wstring OptimizerEngine::PAYLOAD_OPT_NAME  = L"vx_opt.dll";
