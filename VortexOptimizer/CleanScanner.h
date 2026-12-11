#pragma once
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <sstream>
#include <cstdint>
#include <iomanip>

struct CleanToolScanItem {
    std::string id;
    std::string name;
    uint64_t bytes = 0;
    uint32_t files = 0;
    bool exists = false;
};

struct CleanToolDef {
    std::string id;
    std::string name;
    std::vector<std::wstring> paths;
};

struct CleanSweepReport {
    std::string tool;
    uint64_t freedBytes = 0;
    uint32_t deletedFiles = 0;
    uint32_t skippedLocked = 0;
    bool recycleEmptied = false;
};

struct CleanScanSummary {
    uint64_t totalBytes = 0;
    uint32_t totalFiles = 0;
    uint32_t activeAreas = 0;
    std::vector<CleanToolScanItem> items;

    static std::wstring FormatBytesStatic(uint64_t b, bool showCleanTag = true) {
        std::wstringstream ss;
        if (b >= 1024ULL * 1024ULL * 1024ULL) {
            float gb = (float)b / (1024.0f * 1024.0f * 1024.0f);
            ss << std::fixed << std::setprecision(1) << gb << L" GB";
        } else if (b >= 1024ULL * 1024ULL) {
            float mb = (float)b / (1024.0f * 1024.0f);
            ss << std::fixed << std::setprecision(1) << mb << L" MB";
        } else if (b >= 1024ULL) {
            float kb = (float)b / 1024.0f;
            ss << std::fixed << std::setprecision(1) << kb << L" KB";
        } else if (b > 0) {
            ss << b << L" B";
        } else {
            ss << (showCleanTag ? L"0 B (Clean)" : L"0 B");
        }
        return ss.str();
    }

    std::wstring FormatBytes(uint64_t b) const {
        return FormatBytesStatic(b, true);
    }

    std::wstring ToJson() const {
        std::wstringstream ss;
        ss << L"{\"event\":\"clean_scan_result\",";
        ss << L"\"totalBytes\":" << totalBytes << L",";
        ss << L"\"totalFiles\":" << totalFiles << L",";
        ss << L"\"activeAreas\":" << activeAreas << L",";
        ss << L"\"totalFormatted\":\"" << FormatBytes(totalBytes) << L"\",";
        ss << L"\"tools\":[";

        for (size_t i = 0; i < items.size(); ++i) {
            if (i > 0) ss << L",";
            ss << L"{\"id\":\"" << std::wstring(items[i].id.begin(), items[i].id.end()) << L"\",";
            ss << L"\"bytes\":" << items[i].bytes << L",";
            ss << L"\"files\":" << items[i].files << L",";
            ss << L"\"exists\":" << (items[i].exists ? L"true" : L"false") << L",";
            ss << L"\"formatted\":\"" << FormatBytes(items[i].bytes) << L"\"}";
        }

        ss << L"]}";
        return ss.str();
    }
};

class CleanScanner {
public:
    static std::vector<std::wstring> CollectProfileSubfolders(const std::wstring& profilesRoot, const std::vector<std::wstring>& subNames) {
        std::vector<std::wstring> result;
        if (GetFileAttributesW(profilesRoot.c_str()) == INVALID_FILE_ATTRIBUTES) return result;
        std::wstring pattern = profilesRoot + L"\\*";
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return result;
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0) {
                for (const auto& sub : subNames) {
                    std::wstring p = profilesRoot + L"\\" + fd.cFileName + L"\\" + sub;
                    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) {
                        result.push_back(p);
                    }
                }
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
        return result;
    }

    static std::vector<CleanToolDef> GetToolDefs() {
        WCHAR localApp[MAX_PATH] = { 0 };
        WCHAR roamingApp[MAX_PATH] = { 0 };
        WCHAR tempPath[MAX_PATH] = { 0 };

        SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp);
        SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, roamingApp);
        GetTempPathW(MAX_PATH, tempPath);

        std::wstring wLocal(localApp);
        std::wstring wRoaming(roamingApp);
        std::wstring wTemp(tempPath);
        if (!wTemp.empty() && wTemp.back() == L'\\') wTemp.pop_back();

        auto ffLocalCaches = CollectProfileSubfolders(wLocal + L"\\Mozilla\\Firefox\\Profiles", { L"cache2", L"jumpListCache", L"OfflineCache", L"thumbnails" });
        auto ffStartupCaches = CollectProfileSubfolders(wLocal + L"\\Mozilla\\Firefox\\Profiles", { L"startupCache", L"shader-cache" });
        auto ffRoamingStartup = CollectProfileSubfolders(wRoaming + L"\\Mozilla\\Firefox\\Profiles", { L"startupCache", L"shader-cache" });
        ffStartupCaches.insert(ffStartupCaches.end(), ffRoamingStartup.begin(), ffRoamingStartup.end());

        std::vector<CleanToolDef> defs = {
            { "win_temp", "Windows Temp Files", { L"C:\\Windows\\Temp" } },
            { "user_temp", "User Temporary Files", { wTemp } },
            { "prefetch", "Windows Prefetch Cache", { L"C:\\Windows\\Prefetch" } },
            { "wer", "Windows Error Reports", { wLocal + L"\\Microsoft\\Windows\\WER" } },
            { "crash_dumps", "Application Crash Dumps", { wLocal + L"\\CrashDumps" } },
            { "win_logs", "Windows CBS & System Logs", { L"C:\\Windows\\Logs" } },
            { "memory_dumps", "Kernel Memory Minidumps", { L"C:\\Windows\\Minidump" } },
            { "delivery_opt", "Delivery Optimization Cache", { L"C:\\Windows\\SoftwareDistribution\\DeliveryOptimization" } },
            { "update_cache", "Windows Update Cache", { L"C:\\Windows\\SoftwareDistribution\\Download" } },
            { "shader_cache", "DirectX D3D Shader Cache", { wLocal + L"\\D3DSCache" } },
            { "browser_runtime", "WebView2 Runtime Cache", { wTemp + L"\\EBWebView", wLocal + L"\\Microsoft\\EdgeWebView\\EBWebView\\Default\\Cache", wLocal + L"\\Microsoft\\EdgeWebView\\EBWebView\\Default\\Code Cache" } },
            { "chrome", "Google Chrome Web Cache", { wLocal + L"\\Google\\Chrome\\User Data\\Default\\Cache" } },
            { "chrome_code", "Google Chrome Code Cache", { wLocal + L"\\Google\\Chrome\\User Data\\Default\\Code Cache" } },
            { "chrome_gpu", "Google Chrome GPU Cache", { wLocal + L"\\Google\\Chrome\\User Data\\Default\\GPUCache" } },
            { "chrome_crash", "Google Chrome Crashpad", { wLocal + L"\\Google\\Chrome\\User Data\\Crashpad" } },
            { "chrome_sessions", "Google Chrome Stale Sessions", { wLocal + L"\\Google\\Chrome\\User Data\\Default\\Sessions" } },
            { "edge_cache", "Microsoft Edge Web Cache", { wLocal + L"\\Microsoft\\Edge\\User Data\\Default\\Cache" } },
            { "edge_code", "Microsoft Edge Code Cache", { wLocal + L"\\Microsoft\\Edge\\User Data\\Default\\Code Cache" } },
            { "edge_gpu", "Microsoft Edge GPU Cache", { wLocal + L"\\Microsoft\\Edge\\User Data\\Default\\GPUCache" } },
            { "edge_sessions", "Microsoft Edge Stale Sessions", { wLocal + L"\\Microsoft\\Edge\\User Data\\Default\\Sessions" } },
            { "firefox_cache", "Mozilla Firefox Cache", ffLocalCaches },
            { "firefox_startup", "Mozilla Firefox Startup Cache", ffStartupCaches },
            { "brave_cache", "Brave Browser Web Cache", { wLocal + L"\\BraveSoftware\\Brave-Browser\\User Data\\Default\\Cache" } },
            { "brave_code", "Brave Browser Code Cache", { wLocal + L"\\BraveSoftware\\Brave-Browser\\User Data\\Default\\Code Cache" } },
            { "nvidia_dx", "NVIDIA DirectX Cache", { wLocal + L"\\NVIDIA\\DXCache" } },
            { "nvidia_gl", "NVIDIA OpenGL Cache", { wLocal + L"\\NVIDIA\\GLCache" } },
            { "amd_shader", "AMD Radeon DxCache", { wLocal + L"\\AMD\\DxCache", wLocal + L"\\AMD\\GLCache" } },
            { "intel_shader", "Intel Graphics Shader Cache", { wLocal + L"\\Intel\\ShaderCache" } },
            { "steam_cache", "Steam HTML Web Cache", { wLocal + L"\\Steam\\htmlcache", L"C:\\Program Files (x86)\\Steam\\appcache\\httpcache" } },
            { "epic_cache", "Epic Games Web Cache", { wLocal + L"\\EpicGamesLauncher\\Saved\\webcache", wLocal + L"\\EpicGamesLauncher\\Saved\\webcache_4147", wLocal + L"\\EpicGamesLauncher\\Saved\\webcache_4430" } },
            { "discord", "Discord Media & Code Cache", { wLocal + L"\\Discord\\Cache", wRoaming + L"\\discord\\Cache", wRoaming + L"\\discord\\Code Cache", wRoaming + L"\\discord\\GPUCache" } },
            { "teams_cache", "Microsoft Teams Cache", { wRoaming + L"\\Microsoft\\Teams\\Cache", wLocal + L"\\Packages\\MSTeams_8wekyb3d8bbwe\\LocalCache" } },
            { "vscode_cache", "Visual Studio Code Cache", { wRoaming + L"\\Code\\Cache", wRoaming + L"\\Code\\CachedData", wRoaming + L"\\Code\\GPUCache" } },
            { "spotify_cache", "Spotify Offline Storage", { wLocal + L"\\Spotify\\Storage" } },
            { "thumbnail_cache", "Windows Explorer Thumbnails", { wLocal + L"\\Microsoft\\Windows\\Explorer" } },
            { "installer_temp", "Installer Setup Residue", { L"C:\\Windows\\Installer\\Temp", L"C:\\Windows\\Config.Msi" } },
            { "downloaded_installations", "Downloaded Program Files", { L"C:\\Windows\\Downloaded Program Files" } },
            { "recent_docs", "Recent Documents History", { wRoaming + L"\\Microsoft\\Windows\\Recent" } },
            { "jump_lists", "Taskbar Jump List Traces", { wRoaming + L"\\Microsoft\\Windows\\Recent\\AutomaticDestinations", wRoaming + L"\\Microsoft\\Windows\\Recent\\CustomDestinations" } }
        };
        return defs;
    }

    static void MeasureFolder(const std::wstring& folderPath, uint64_t& outBytes, uint32_t& outFiles, int depth = 0) {
        if (depth > 8) return; // Guard against deep recursion / cycles
        DWORD rootAttr = GetFileAttributesW(folderPath.c_str());
        if (rootAttr == INVALID_FILE_ATTRIBUTES) return;
        if (rootAttr & FILE_ATTRIBUTE_REPARSE_POINT) return; // Never follow symlinks/junctions

        std::wstring searchPattern = folderPath + L"\\*";
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return;

        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                    MeasureFolder(folderPath + L"\\" + fd.cFileName, outBytes, outFiles, depth + 1);
                }
            } else {
                ULARGE_INTEGER sz;
                sz.LowPart = fd.nFileSizeLow;
                sz.HighPart = fd.nFileSizeHigh;
                outBytes += sz.QuadPart;
                outFiles++;
            }
        } while (FindNextFileW(hFind, &fd));

        FindClose(hFind);
    }

    // Deletes all unlocked files and subdirectories inside folderPath while keeping
    // folderPath itself intact and never aborting on single locked files.
    static void CleanFolderContents(const std::wstring& folderPath, uint64_t& outFreedBytes,
                                    uint32_t& outDeletedFiles, uint32_t& outSkippedLocked,
                                    int depth = 0, bool removeSubdirs = true) {
        if (depth > 8) return;
        DWORD rootAttr = GetFileAttributesW(folderPath.c_str());
        if (rootAttr == INVALID_FILE_ATTRIBUTES) return;
        if (rootAttr & FILE_ATTRIBUTE_REPARSE_POINT) return;

        std::wstring searchPattern = folderPath + L"\\*";
        WIN32_FIND_DATAW fd;
        HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) return;

        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring full = folderPath + L"\\" + fd.cFileName;

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
                CleanFolderContents(full, outFreedBytes, outDeletedFiles, outSkippedLocked, depth + 1, removeSubdirs);
                if (removeSubdirs) {
                    SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                    RemoveDirectoryW(full.c_str());
                }
            } else {
                ULARGE_INTEGER sz;
                sz.LowPart = fd.nFileSizeLow;
                sz.HighPart = fd.nFileSizeHigh;
                if (fd.dwFileAttributes & (FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) {
                    SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                }
                if (DeleteFileW(full.c_str())) {
                    outFreedBytes += sz.QuadPart;
                    outDeletedFiles++;
                } else {
                    outSkippedLocked++;
                }
            }
        } while (FindNextFileW(hFind, &fd));

        FindClose(hFind);
    }

    static std::string NormalizeToolAlias(const std::string& rawTool) {
        if (rawTool == "edge") return "edge_cache";
        if (rawTool == "brave") return "brave_cache";
        if (rawTool == "spotify") return "spotify_cache";
        return rawTool;
    }

    static CleanSweepReport CleanTools(const std::string& toolFilter) {
        CleanSweepReport rep;
        rep.tool = NormalizeToolAlias(toolFilter);
        auto defs = GetToolDefs();

        for (const auto& d : defs) {
            if (!rep.tool.empty() && d.id != rep.tool) continue;
            for (const auto& p : d.paths) {
                CleanFolderContents(p, rep.freedBytes, rep.deletedFiles, rep.skippedLocked, 0, true);
            }
        }

        // Handle legacy extra target if specifically requested
        if (rep.tool == "telegram") {
            WCHAR localApp[MAX_PATH] = { 0 };
            if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp))) {
                CleanFolderContents(std::wstring(localApp) + L"\\Telegram Desktop\\tdata\\user_data",
                                    rep.freedBytes, rep.deletedFiles, rep.skippedLocked, 0, true);
            }
        }

        // On full Clean All Junk, also empty the Windows Recycle Bin silently
        if (rep.tool.empty()) {
            HRESULT hr = SHEmptyRecycleBinW(nullptr, nullptr, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND);
            rep.recycleEmptied = SUCCEEDED(hr);
        }

        return rep;
    }

    static CleanScanSummary ScanAll() {
        CleanScanSummary summary;
        auto defs = GetToolDefs();

        for (const auto& d : defs) {
            CleanToolScanItem item;
            item.id = d.id;
            item.name = d.name;

            for (const auto& p : d.paths) {
                if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    item.exists = true;
                    MeasureFolder(p, item.bytes, item.files);
                }
            }

            if (item.bytes > 0) {
                summary.totalBytes += item.bytes;
                summary.totalFiles += item.files;
                summary.activeAreas++;
            }

            summary.items.push_back(item);
        }

        return summary;
    }
};
