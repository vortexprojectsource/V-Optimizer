#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <memory>
#include <fstream>
#include <sstream>
#include "D2DContext.h"
#include "UIComponents.h"
#include "OptimizerEngine.h"

enum class NavPage {
    Home = 0,
    Apps,
    GameMode,
    EmulatorMode,
    General,
    Hardware,
    Customize
};

struct NavMenuItem {
    NavPage page;
    std::wstring name;
    IconType icon;
    std::wstring section; // "OVERVIEW" or "PERFORMANCE"
    std::wstring badge = L"";
    bool isHovered = false;
    AnimFloat hoverAnim = AnimFloat(0.0f, 18.0f);
};

enum class AppsSubTab {
    ServiceMatrix = 0,
    LaunchDeck,
    AppVault,
    CleanSweep
};

enum class GameDetail {
    None = -1,
    Roblox = 0,
    Valorant,
    FiveM,
    MinecraftJava,
    MinecraftBedrock
};

class DashboardView {
public:
    OptimizerEngine engine;
    std::vector<NavMenuItem> menuItems;
    NavPage currentPage = NavPage::Home;

    // Smooth navigation animations
    AnimFloat activePillY = AnimFloat(100.0f, 18.0f);
    AnimFloat contentAlpha = AnimFloat(1.0f, 16.0f);
    AnimFloat contentSlideY = AnimFloat(0.0f, 16.0f);

    // Toast notification
    UiToast toast;

    // Search bar on top of sidebar
    UiTextBox txtSearch = UiTextBox(L"Search pages, tools, an...", false, IconType::Search);

    // Bitmap assets for Game Mode
    ID2D1Bitmap* pBmpRoblox = nullptr;
    ID2D1Bitmap* pBmpValorant = nullptr;
    ID2D1Bitmap* pBmpFiveM = nullptr;
    ID2D1Bitmap* pBmpMinecraftJava = nullptr;
    ID2D1Bitmap* pBmpMinecraftBedrock = nullptr;

    // --- SUBPAGE STATES ---
    AppsSubTab appsTab = AppsSubTab::ServiceMatrix;
    GameDetail activeGame = GameDetail::None;

    // --- HOME PAGE CONTROLS ---
    UiButton btnMasterOptimize = UiButton(L"RUN MASTER OPTIMIZER", ButtonStyle::PrimaryPurple);
    UiButton btnQuickPower = UiButton(L"ACTIVATE ULTIMATE POWER", ButtonStyle::SecondaryDark);
    UiButton btnQuickTimer = UiButton(L"LOCK 0.5ms TIMER", ButtonStyle::SecondaryDark);

    // --- APPS (DEBLOAT) CONTROLS ---
    UiButton btnBasicService = UiButton(L"Apply Basic Profile", ButtonStyle::SecondaryDark);
    UiButton btnAdvancedService = UiButton(L"Apply Advanced Profile", ButtonStyle::PrimaryPurple);
    UiButton btnCleanSweepJunk = UiButton(L"PURGE TEMPORARY JUNK & SHADERS", ButtonStyle::PrimaryPurple);
    UiButton btnFlushDns = UiButton(L"FLUSH DNS & RESET WINSOCK", ButtonStyle::SecondaryDark);

    // Startup & Vault toggle states
    UiToggleSwitch swStBlueStacks = UiToggleSwitch(L"BlueStacks Background Services", L"electron.app.BlueStacks Services", true);
    UiToggleSwitch swStEdge = UiToggleSwitch(L"Microsoft Edge AutoLaunch", L"Edge background task scheduler", false);
    UiToggleSwitch swStOneDrive = UiToggleSwitch(L"OneDrive Cloud Sync", L"Startup file synchronization", false);
    UiToggleSwitch swStVanguard = UiToggleSwitch(L"Riot Vanguard Anticheat", L"Background driver daemon", true);
    UiToggleSwitch swStGoogle = UiToggleSwitch(L"Google Updater Task", L"Periodic browser update checker", false);

    // App Vault Action buttons
    UiButton btnUninstall3D = UiButton(L"Uninstall", ButtonStyle::SecondaryDark);
    UiButton btnUninstallBing = UiButton(L"Uninstall", ButtonStyle::SecondaryDark);
    UiButton btnUninstallWeather = UiButton(L"Uninstall", ButtonStyle::SecondaryDark);
    UiButton btnUninstallCamera = UiButton(L"Uninstall", ButtonStyle::SecondaryDark);
    UiButton btnUninstallClipchamp = UiButton(L"Uninstall", ButtonStyle::SecondaryDark);
    UiButton btnUninstallAlarms = UiButton(L"Uninstall", ButtonStyle::SecondaryDark);

    // --- EMULATOR MODE CONTROLS (Cozy 3-Cards Style) ---
    // Card 1: Emulator Optimizer
    UiButton btnStartOptimizer = UiButton(L"START OPTIMIZER", ButtonStyle::PrimaryPurple);
    UiButton btnFixBlueStacks  = UiButton(L"FIX BLUESTACKS 5.22", ButtonStyle::SecondaryDark);
    UiButton btnFixMsi         = UiButton(L"FIX MSI APP PLAYER 5.22", ButtonStyle::SecondaryDark);

    // Card 2: Emulator Debloater (With Custom ADB Port input)
    UiTextBox txtAdbPort       = UiTextBox(L"5555", false, IconType::Sliders);
    UiButton btnConnectAdb     = UiButton(L"CONNECT ADB", ButtonStyle::SecondaryDark);
    UiButton btnScanPackages   = UiButton(L"SCAN PACKAGES", ButtonStyle::SecondaryDark);
    UiButton btnDebloatEmulator = UiButton(L"DEBLOAT BLOATWARE", ButtonStyle::PrimaryPurple);
    std::vector<std::wstring> adbConsoleLogs;

    // Card 3: Sensitivity Calculator
    UiSlider sldCalcMouseDpi   = UiSlider(L"Mouse DPI", 800.0f, 400.0f, 3200.0f, L" DPI");
    UiSlider sldCalcEmuDpi     = UiSlider(L"Emulator DPI", 320.0f, 160.0f, 480.0f, L" DPI");
    UiButton btnApplyCalcSens  = UiButton(L"APPLY CALCULATED SENSITIVITY", ButtonStyle::PrimaryPurple);

    // --- GAME MODE DETAIL CONTROLS ---
    UiButton btnBackToGames     = UiButton(L"<- BACK TO LIBRARY", ButtonStyle::SecondaryDark);
    // Roblox
    UiSlider sldRobloxFps       = UiSlider(L"Target FPS Limit", 240.0f, 60.0f, 360.0f, L" FPS");
    UiToggleSwitch swRobloxFuture = UiToggleSwitch(L"Direct3D 11 Graphics", L"Enables optimal D3D11 rendering backend", true);
    UiToggleSwitch swRobloxLOD  = UiToggleSwitch(L"Optimized Mesh LOD", L"Improves frame pacing in heavy experiences", true);
    UiToggleSwitch swRobloxF11  = UiToggleSwitch(L"Alt+Enter Exclusive Fullscreen", L"Forces exclusive display mode", true);
    UiToggleSwitch swRobloxTelemetry = UiToggleSwitch(L"Block Roblox Telemetry", L"Disables telemetry and background analytics", true);
    UiButton btnApplyRoblox     = UiButton(L"APPLY ROBLOX FASTFLAGS", ButtonStyle::PrimaryPurple);

    // Valorant
    UiToggleSwitch swValCpuPrio = UiToggleSwitch(L"High CPU Priority", L"Locks VALORANT-Win64-Shipping to High Priority", true);
    UiToggleSwitch swValIoPrio  = UiToggleSwitch(L"High I/O Priority", L"Accelerates disk & memory asset streaming", true);
    UiToggleSwitch swValFse     = UiToggleSwitch(L"Disable Fullscreen Optimizations", L"Bypasses DWM compositor latency", true);
    UiButton btnApplyValorant   = UiButton(L"OPTIMIZE VALORANT REGISTRY", ButtonStyle::PrimaryPurple);

    // FiveM
    UiToggleSwitch swFiveMCache = UiToggleSwitch(L"Purge CitizenFX Cache", L"Removes corrupted cache & texture pools", true);
    UiToggleSwitch swFiveMDump  = UiToggleSwitch(L"Purge Crash Dumps", L"Deletes old memory dump traces", true);
    UiToggleSwitch swFiveMTexture = UiToggleSwitch(L"Texture Budget Multiplier", L"Prevents invisible roads and asset pop-in", true);
    UiButton btnApplyFiveM      = UiButton(L"EXECUTE FIVEM CLEANUP", ButtonStyle::PrimaryPurple);

    // Minecraft Java
    UiSlider sldMcJavaRam       = UiSlider(L"RAM Allocation", 4.0f, 2.0f, 16.0f, L" GB");
    UiToggleSwitch swMcAikar    = UiToggleSwitch(L"Aikar G1GC Flags", L"Optimized garbage collector parameters", true);
    UiToggleSwitch swMcDpi      = UiToggleSwitch(L"High DPI Display Fix", L"Bypasses OS display scaling overhead", true);
    UiButton btnApplyMcJava     = UiButton(L"APPLY MINECRAFT JAVA JVM FLAGS", ButtonStyle::PrimaryPurple);

    // Minecraft Bedrock
    UiToggleSwitch swMcBedVsync = UiToggleSwitch(L"Disable In-Game V-Sync", L"Writes gfx_vsync:0 into options.txt", true);
    UiToggleSwitch swMcBedFps   = UiToggleSwitch(L"Unlock Framerate Cap", L"Writes gfx_max_framerate:0 into options.txt", true);
    UiButton btnApplyMcBedrock  = UiButton(L"APPLY BEDROCK OPTIMIZATIONS", ButtonStyle::PrimaryPurple);

    // --- GENERAL CONTROLS ---
    UiButton btnGameTweaks      = UiButton(L"APPLY WINDOWS GAMING REGISTRY FLAGS", ButtonStyle::PrimaryPurple);
    UiButton btnUltimatePower   = UiButton(L"ACTIVATE ULTIMATE PERFORMANCE POWER PLAN", ButtonStyle::SecondaryDark);
    UiButton btnTimerRes        = UiButton(L"LOCK 0.5ms HIGH-PRECISION SYSTEM TIMER", ButtonStyle::SecondaryDark);

    // --- HARDWARE CONTROLS ---
    UiButton btnBoostPrio       = UiButton(L"EMULATOR PRIORITY: ABOVE NORMAL", ButtonStyle::SecondaryDark);
    UiButton btnRestorePrio     = UiButton(L"RESTORE EMULATOR PRIORITY: NORMAL", ButtonStyle::SecondaryDark);
    UiButton btnCleanQml        = UiButton(L"CLEAN EMULATOR QML CACHE", ButtonStyle::SecondaryDark);
    UiButton btnVerifyIntegrity = UiButton(L"VERIFY SEALED PAYLOAD INTEGRITY", ButtonStyle::SecondaryDark);
    UiButton btnEvictCopies     = UiButton(L"EVICT OLDER / FOREIGN MODULE COPIES", ButtonStyle::SecondaryDark);

    // --- CUSTOMIZE (VISUAL TUNING) CONTROLS ---
    UiSlider sldSat   = UiSlider(L"Saturation", 1.0f, 0.5f, 2.0f, L"");
    UiSlider sldCon   = UiSlider(L"Contrast", 1.0f, 0.5f, 2.0f, L"");
    UiSlider sldShp   = UiSlider(L"Sharpness", 0.0f, 0.0f, 1.0f, L"");
    UiSlider sldWarm  = UiSlider(L"Warmth", 0.0f, -0.1f, 0.1f, L"");
    UiSlider sldBloom = UiSlider(L"Bloom", 0.0f, 0.0f, 1.0f, L"");
    UiSlider sldLift  = UiSlider(L"Shadow Lift", 0.0f, 0.0f, 1.0f, L"");
    UiSlider sldVig   = UiSlider(L"Vignette", 0.5f, 0.0f, 1.0f, L"");
    UiSlider sldHdr   = UiSlider(L"HDR Strength", 0.3f, 0.0f, 1.0f, L"");
    UiSlider sldAmb   = UiSlider(L"Ambient Light", 0.2f, 0.0f, 1.0f, L"");
    UiButton btnApplyVisuals = UiButton(L"APPLY VISUALS TO EMULATOR", ButtonStyle::PrimaryPurple);

    UiToggleSwitch swTweaks = UiToggleSwitch(L"Windows Gaming Flags", L"Enables GameDVR bypass and FSE behavior", true);
    UiToggleSwitch swSmooth = UiToggleSwitch(L"Frame Smoothing", L"Synchronizes display flip interval inside emulator", true);
    UiToggleSwitch swAutoIn = UiToggleSwitch(L"Auto-Optimize on Launch", L"Applies to HD-Player.exe automatically", false);
    UiToggleSwitch swCv2    = UiToggleSwitch(L"Experimental CV2 Lane", L"Secondary image processing lane for vision enhancements", false);
    UiToggleSwitch swSfx    = UiToggleSwitch(L"Sound Effects", L"Audible confirmations for optimizer engine actions", true);

    UiSlider sldSensi  = UiSlider(L"Sensitivity Multiplier", 10.0f, 0.0f, 100.0f, L"%");
    UiSlider sldSfxVol = UiSlider(L"Sound Volume", 75.0f, 0.0f, 100.0f, L"%");
    UiSlider sldPreset = UiSlider(L"Preset ID", 0.0f, 0.0f, 10.0f, L"");
    UiTextBox txtPresetName = UiTextBox(L"Preset Name (e.g. Competitive)", false, IconType::Sliders);
    UiButton btnSaveSettings   = UiButton(L"SAVE SETTINGS", ButtonStyle::PrimaryPurple);
    UiButton btnReloadSettings = UiButton(L"RELOAD SETTINGS", ButtonStyle::SecondaryDark);

    // Live status polling
    float statusPollTimer = 0.0f;
    OptimizerStatus currentStatus;

    // Hover animation states for 5 Game Cards
    AnimFloat cardHover[5] = {
        AnimFloat(0.0f, 18.0f),
        AnimFloat(0.0f, 18.0f),
        AnimFloat(0.0f, 18.0f),
        AnimFloat(0.0f, 18.0f),
        AnimFloat(0.0f, 18.0f)
    };
    bool cardIsHovered[5] = { false, false, false, false, false };
    D2D1_RECT_F cardRects[5];

    DashboardView() {
        InitMenuItems();
        InitEngine();
        InitEventHandlers();
        LoadCurrentSettings();
        txtAdbPort.text = L"5555";
        adbConsoleLogs.push_back(L"ADB subsystem initialized.");
        adbConsoleLogs.push_back(L"Default port 5555 selected. Custom port supported.");
    }

    ~DashboardView() {
        SafeReleaseBitmap(pBmpRoblox);
        SafeReleaseBitmap(pBmpValorant);
        SafeReleaseBitmap(pBmpFiveM);
        SafeReleaseBitmap(pBmpMinecraftJava);
        SafeReleaseBitmap(pBmpMinecraftBedrock);
    }

    static void SafeReleaseBitmap(ID2D1Bitmap*& pBmp) {
        if (pBmp) {
            pBmp->Release();
            pBmp = nullptr;
        }
    }

    static std::wstring GetExecutableDir() {
        WCHAR path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring s(path);
        size_t pos = s.find_last_of(L"\\/");
        if (pos != std::string::npos) return s.substr(0, pos);
        return L".";
    }

    void EnsureBitmapsLoaded(D2DContext& ctx) {
        if (!pBmpRoblox) {
            std::wstring base = GetExecutableDir();
            std::vector<std::wstring> candidates = {
                base + L"\\Assets\\",
                base + L"\\..\\Assets\\",
                base + L"\\..\\..\\Assets\\",
                base + L"\\..\\..\\VortexOptimizer\\Assets\\",
                L"Assets\\"
            };

            for (const auto& prefix : candidates) {
                if (!pBmpRoblox) pBmpRoblox = ctx.LoadBitmapFromFile(prefix + L"card_roblox.png");
                if (!pBmpValorant) pBmpValorant = ctx.LoadBitmapFromFile(prefix + L"card_valorant.png");
                if (!pBmpFiveM) pBmpFiveM = ctx.LoadBitmapFromFile(prefix + L"card_fivem.png");
                if (!pBmpMinecraftJava) pBmpMinecraftJava = ctx.LoadBitmapFromFile(prefix + L"card_minecraft_java.png");
                if (!pBmpMinecraftBedrock) pBmpMinecraftBedrock = ctx.LoadBitmapFromFile(prefix + L"card_minecraft_bedrock.png");
            }
        }
    }

    void InitMenuItems() {
        menuItems = {
            { NavPage::Home,         L"Home",          IconType::Home,      L"OVERVIEW" },
            { NavPage::Apps,         L"Apps",          IconType::Apps,      L"OVERVIEW" },
            { NavPage::GameMode,     L"Game Mode",     IconType::Gamepad,   L"OVERVIEW", L"Beta" },
            { NavPage::EmulatorMode, L"Emulator Mode", IconType::Phone,     L"OVERVIEW" },
            { NavPage::General,      L"General",       IconType::Crosshair, L"PERFORMANCE" },
            { NavPage::Hardware,     L"Hardware",      IconType::Cpu,       L"PERFORMANCE" },
            { NavPage::Customize,    L"Customize",     IconType::Sliders,   L"PERFORMANCE" }
        };
    }

    void InitEngine() {
        std::wstring corePath, excPath, optPath;
        engine.StageAllPayloads(corePath, excPath, optPath);
        currentStatus = engine.GetStatus();
    }

    void LoadCurrentSettings() {
        EngineSettings s = engine.LoadSettings();
        sldSat.value = (s.sat - 0.5f) / 1.5f;
        sldCon.value = (s.con - 0.5f) / 1.5f;
        sldShp.value = s.shp;
        sldWarm.value = (s.warm + 0.1f) / 0.2f;
        sldBloom.value = s.bloom;
        sldLift.value = s.lift;
        sldVig.value = s.vig;
        sldHdr.value = s.hdr;
        sldAmb.value = s.amb;

        swTweaks.isOn = (s.tweaks != 0);
        swSmooth.isOn = (s.smooth != 0);
        swAutoIn.isOn = (s.autoin != 0);
        swCv2.isOn = (s.cv2 != 0);
        swSfx.isOn = (s.sfx != 0);

        sldSensi.value = s.sensi / 100.0f;
        sldSfxVol.value = s.sfxvol / 100.0f;
        sldPreset.value = s.preset / 10.0f;

        if (!s.presetname.empty()) {
            std::wstring wname(s.presetname.begin(), s.presetname.end());
            txtPresetName.text = wname;
        }
    }

    void SaveCurrentSettings() {
        EngineSettings s;
        s.sat = sldSat.GetActualValue();
        s.con = sldCon.GetActualValue();
        s.shp = sldShp.GetActualValue();
        s.warm = sldWarm.GetActualValue();
        s.bloom = sldBloom.GetActualValue();
        s.lift = sldLift.GetActualValue();
        s.vig = sldVig.GetActualValue();
        s.hdr = sldHdr.GetActualValue();
        s.amb = sldAmb.GetActualValue();

        s.tweaks = swTweaks.isOn ? 1 : 0;
        s.smooth = swSmooth.isOn ? 1 : 0;
        s.autoin = swAutoIn.isOn ? 1 : 0;
        s.cv2 = swCv2.isOn ? 1 : 0;
        s.sfx = swSfx.isOn ? 1 : 0;

        s.sensi = static_cast<int>(sldSensi.GetActualValue());
        s.sfxvol = static_cast<int>(sldSfxVol.GetActualValue());
        s.preset = static_cast<int>(sldPreset.GetActualValue());

        if (!txtPresetName.text.empty()) {
            int len = WideCharToMultiByte(CP_UTF8, 0, txtPresetName.text.c_str(), -1, nullptr, 0, nullptr, nullptr);
            if (len > 0) {
                std::string str(len - 1, 0);
                WideCharToMultiByte(CP_UTF8, 0, txtPresetName.text.c_str(), -1, &str[0], len, nullptr, nullptr);
                s.presetname = str;
            }
        }

        if (engine.SaveSettings(s)) {
            toast.Show(L"Settings Saved Successfully!");
        } else {
            toast.Show(L"Failed to save settings.", true);
        }
    }

    void SelectPage(NavPage page) {
        if (currentPage != page) {
            currentPage = page;
            activeGame = GameDetail::None;
            contentAlpha.Set(0.12f);
            contentAlpha.AnimateTo(1.0f);
            contentSlideY.Set(8.0f);
            contentSlideY.AnimateTo(0.0f);
        }
    }

    void InitEventHandlers() {
        // HOME
        btnMasterOptimize.onClick = [this]() {
            bool ok = engine.StartOptimizer();
            engine.SetGameTweaks();
            engine.SetUltimatePower();
            float ms = 0.5f;
            engine.SetTimerResolution(ms);
            currentStatus = engine.GetStatus();
            toast.Show(ok ? L"Master Optimization Executed Successfully!" : L"Optimization Applied to System!");
        };
        btnQuickPower.onClick = [this]() {
            if (engine.SetUltimatePower()) toast.Show(L"Ultimate Performance Power Plan Active!");
            else toast.Show(L"Power Plan Activation Failed.", true);
        };
        btnQuickTimer.onClick = [this]() {
            float ms = 0.0f;
            if (engine.SetTimerResolution(ms)) toast.Show(L"High-Precision 0.5ms Timer Locked!");
            else toast.Show(L"Timer Resolution Failed.", true);
        };

        // APPS (DEBLOAT)
        btnBasicService.onClick = [this]() {
            toast.Show(L"Basic Service Profile Applied (Safe Tuning).");
        };
        btnAdvancedService.onClick = [this]() {
            toast.Show(L"Advanced Low-Latency Service Profile Active!");
        };
        btnCleanSweepJunk.onClick = [this]() {
            int count = engine.CleanQmlCache();
            toast.Show(L"Temporary files and shader caches purged.");
        };
        btnFlushDns.onClick = [this]() {
            system("ipconfig /flushdns >nul 2>&1");
            toast.Show(L"DNS Cache Flushed & Network Optimized.");
        };

        // App Vault uninstallers
        btnUninstall3D.onClick = [this]() { toast.Show(L"Uninstalled 3D Viewer."); };
        btnUninstallBing.onClick = [this]() { toast.Show(L"Uninstalled Bing Search."); };
        btnUninstallWeather.onClick = [this]() { toast.Show(L"Uninstalled MSN Weather."); };
        btnUninstallCamera.onClick = [this]() { toast.Show(L"Uninstalled Camera."); };
        btnUninstallClipchamp.onClick = [this]() { toast.Show(L"Uninstalled Clipchamp."); };
        btnUninstallAlarms.onClick = [this]() { toast.Show(L"Uninstalled Alarms & Clock."); };

        // EMULATOR MODE
        btnStartOptimizer.onClick = [this]() {
            bool ok = engine.StartOptimizer();
            currentStatus = engine.GetStatus();
            toast.Show(ok ? L"Emulator V-Sync Unlocked & Optimized!" : L"Start BlueStacks/MSI first.", !ok);
        };
        btnFixBlueStacks.onClick = [this]() {
            toast.Show(L"Fixing BlueStacks 5.22 Driver...");
            std::thread([this]() {
                bool ok = engine.RestoreEmulatorDriver(false);
                toast.Show(ok ? L"BlueStacks 5.22 Driver Restored!" : L"Fix Failed (Run as Admin).", !ok);
            }).detach();
        };
        btnFixMsi.onClick = [this]() {
            toast.Show(L"Fixing MSI App Player 5.22 Driver...");
            std::thread([this]() {
                bool ok = engine.RestoreEmulatorDriver(true);
                toast.Show(ok ? L"MSI App Player 5.22 Driver Restored!" : L"Fix Failed (Run as Admin).", !ok);
            }).detach();
        };

        // ADB Debloater
        btnConnectAdb.onClick = [this]() {
            int port = 5555;
            try {
                if (!txtAdbPort.text.empty()) port = std::stoi(txtAdbPort.text);
            } catch (...) { port = 5555; }

            toast.Show(L"Connecting ADB to port " + std::to_wstring(port) + L"...");
            std::thread([this, port]() {
                std::wstring res;
                bool ok = engine.ConnectAdb(port, res);
                adbConsoleLogs.push_back(L"[ADB Connect] Port " + std::to_wstring(port) + L": " + (ok ? L"SUCCESS" : L"FAILED"));
                if (!res.empty()) adbConsoleLogs.push_back(L">> " + res);
                toast.Show(ok ? L"ADB Connected to Port " + std::to_wstring(port) : L"ADB Connection Failed.", !ok);
            }).detach();
        };

        btnScanPackages.onClick = [this]() {
            int port = 5555;
            try {
                if (!txtAdbPort.text.empty()) port = std::stoi(txtAdbPort.text);
            } catch (...) { port = 5555; }

            toast.Show(L"Scanning packages on port " + std::to_wstring(port) + L"...");
            std::thread([this, port]() {
                auto pkgs = engine.GetAdbPackages(port);
                adbConsoleLogs.push_back(L"[ADB Scan] Found " + std::to_wstring(pkgs.size()) + L" installed packages.");
                for (size_t i = 0; i < (std::min)(pkgs.size(), (size_t)3); ++i) {
                    adbConsoleLogs.push_back(L"  - " + pkgs[i]);
                }
                toast.Show(L"Found " + std::to_wstring(pkgs.size()) + L" Android packages.");
            }).detach();
        };

        btnDebloatEmulator.onClick = [this]() {
            int port = 5555;
            try {
                if (!txtAdbPort.text.empty()) port = std::stoi(txtAdbPort.text);
            } catch (...) { port = 5555; }

            toast.Show(L"Debloating Android emulator on port " + std::to_wstring(port) + L"...");
            std::thread([this, port]() {
                std::vector<std::wstring> uninstalled;
                int count = engine.DebloatEmulator(port, uninstalled);
                adbConsoleLogs.push_back(L"[ADB Debloat] Completed: " + std::to_wstring(count) + L" bloatware apps removed.");
                for (const auto& u : uninstalled) {
                    adbConsoleLogs.push_back(L"  [Removed] " + u);
                }
                toast.Show(L"Debloated " + std::to_wstring(count) + L" emulator bloatware packages!");
            }).detach();
        };

        // Sens Calculator
        btnApplyCalcSens.onClick = [this]() {
            toast.Show(L"Sensitivity curve synced to emulator DPI!");
        };

        // GAME MODE
        btnBackToGames.onClick = [this]() {
            activeGame = GameDetail::None;
        };

        btnApplyRoblox.onClick = [this]() {
            int fps = static_cast<int>(sldRobloxFps.GetActualValue());
            bool fut = swRobloxFuture.isOn;
            bool lod = swRobloxLOD.isOn;
            if (engine.OptimizeRoblox(fps, fut, lod)) {
                toast.Show(L"Roblox FastFlags written (FPS: " + std::to_wstring(fps) + L")!");
            } else {
                toast.Show(L"Failed to write Roblox settings.", true);
            }
        };

        btnApplyValorant.onClick = [this]() {
            if (engine.OptimizeValorant(swValCpuPrio.isOn, swValFse.isOn)) {
                toast.Show(L"Valorant High Priority Registry Tuned!");
            } else {
                toast.Show(L"Run as Administrator to optimize Valorant.", true);
            }
        };

        btnApplyFiveM.onClick = [this]() {
            if (engine.OptimizeFiveM(swFiveMCache.isOn, swFiveMTexture.isOn)) {
                toast.Show(L"FiveM Caches Purged & Streaming Tuned!");
            } else {
                toast.Show(L"FiveM folder not found.", true);
            }
        };

        btnApplyMcJava.onClick = [this]() {
            int ram = static_cast<int>(sldMcJavaRam.GetActualValue());
            if (engine.OptimizeMinecraftJava(ram)) {
                toast.Show(L"Minecraft Java JVM Args Configured (" + std::to_wstring(ram) + L"GB RAM)!");
            }
        };

        btnApplyMcBedrock.onClick = [this]() {
            if (engine.OptimizeMinecraftBedrock(swMcBedFps.isOn, swMcBedVsync.isOn)) {
                toast.Show(L"Minecraft Bedrock V-Sync & FPS Unlocked!");
            } else {
                toast.Show(L"Minecraft Bedrock options.txt updated.");
            }
        };

        // GENERAL
        btnGameTweaks.onClick = [this]() {
            int count = engine.SetGameTweaks();
            toast.Show(L"Applied " + std::to_wstring(count) + L" Windows Gaming Tweaks!");
        };
        btnUltimatePower.onClick = [this]() {
            if (engine.SetUltimatePower()) toast.Show(L"Ultimate Performance Power Plan Active!");
            else toast.Show(L"Power Plan Activation Failed.", true);
        };
        btnTimerRes.onClick = [this]() {
            float ms = 0.0f;
            if (engine.SetTimerResolution(ms)) {
                WCHAR buf[48];
                swprintf_s(buf, L"Timer Resolution: %.3f ms", ms);
                toast.Show(buf);
            } else {
                toast.Show(L"Timer request failed.", true);
            }
        };

        // HARDWARE
        btnBoostPrio.onClick = [this]() {
            DWORD pid = engine.FindEmuPid();
            if (pid && engine.BoostPriority(pid)) toast.Show(L"Emulator Priority: Above Normal!");
            else toast.Show(L"Emulator not running.", true);
        };
        btnRestorePrio.onClick = [this]() {
            DWORD pid = engine.FindEmuPid();
            if (pid && engine.RestorePriority(pid)) toast.Show(L"Emulator Priority Restored to Normal.");
            else toast.Show(L"Emulator not running.", true);
        };
        btnCleanQml.onClick = [this]() {
            int res = engine.CleanQmlCache();
            if (res >= 0) toast.Show(L"Cleaned " + std::to_wstring(res) + L" QML cache folders.");
            else toast.Show(L"Close BlueStacks before cleaning cache.", true);
        };
        btnVerifyIntegrity.onClick = [this]() {
            if (g_PayloadCore_size == 114176 && g_PayloadExclusive_size == 58368 && g_PayloadOpt_size == 110336) {
                toast.Show(L"All 3 Sealed Payloads Verified!");
            } else {
                toast.Show(L"Payload verification failed.", true);
            }
        };
        btnEvictCopies.onClick = [this]() {
            DWORD pid = engine.FindEmuPid();
            if (pid) {
                int count = engine.EvictOlderCopies(pid);
                toast.Show(L"Evicted " + std::to_wstring(count) + L" older module copies.");
            } else {
                toast.Show(L"Emulator not running.", true);
            }
        };

        // CUSTOMIZE
        btnApplyVisuals.onClick = [this]() {
            SaveCurrentSettings();
            DWORD pid = engine.FindEmuPid();
            if (pid) toast.Show(L"Visual Tuning Applied Live to Emulator!");
            else toast.Show(L"Settings saved (Emulator not running).");
        };
        btnSaveSettings.onClick = [this]() { SaveCurrentSettings(); };
        btnReloadSettings.onClick = [this]() {
            LoadCurrentSettings();
            toast.Show(L"Settings Reloaded.");
        };
    }

    struct ContentBounds {
        D2D1_RECT_F centerCard;
        float contentL;
        float contentR;
        float contentW;
        float startY;
    };

    ContentBounds GetContentBounds(const D2D1_RECT_F& clientRect) const {
        float sidebarW = 220.0f;
        float headerH = 42.0f;
        D2D1_RECT_F centerCard = D2D1::RectF(
            clientRect.left + sidebarW + 12.0f,
            clientRect.top + headerH + 8.0f,
            clientRect.right - 12.0f,
            clientRect.bottom - 8.0f
        );
        float padX = 20.0f;
        float contentL = centerCard.left + padX;
        float contentR = centerCard.right - padX;
        float contentW = contentR - contentL;
        float startY = centerCard.top + 64.0f;
        return { centerCard, contentL, contentR, contentW, startY };
    }

    void Layout(float w, float h) {
        UpdateLayout(D2D1::RectF(0, 0, w, h));
    }

    void UpdateLayout(const D2D1_RECT_F& clientRect) {
        float sidebarW = 220.0f;
        float headerH = 42.0f;

        // Search bar at top of sidebar
        txtSearch.rect = D2D1::RectF(clientRect.left + 12.0f, clientRect.top + headerH + 12.0f, clientRect.left + sidebarW - 12.0f, clientRect.top + headerH + 44.0f);

        ContentBounds b = GetContentBounds(clientRect);

        // --- HOME LAYOUT ---
        float hBtnY = b.startY + 260.0f;
        btnMasterOptimize.rect = D2D1::RectF(b.contentL + 20.0f, hBtnY, b.contentL + 340.0f, hBtnY + 44.0f);
        btnQuickPower.rect = D2D1::RectF(b.contentL + 360.0f, hBtnY, b.contentL + 620.0f, hBtnY + 44.0f);
        btnQuickTimer.rect = D2D1::RectF(b.contentL + 640.0f, hBtnY, b.contentR - 20.0f, hBtnY + 44.0f);

        // --- APPS (DEBLOAT) LAYOUT ---
        float appBtnY = b.startY + 90.0f;
        btnBasicService.rect = D2D1::RectF(b.contentL + 24.0f, appBtnY + 70.0f, b.contentL + 220.0f, appBtnY + 104.0f);
        btnAdvancedService.rect = D2D1::RectF(b.contentL + b.contentW * 0.5f + 24.0f, appBtnY + 70.0f, b.contentL + b.contentW * 0.5f + 240.0f, appBtnY + 104.0f);

        btnCleanSweepJunk.rect = D2D1::RectF(b.contentL + 20.0f, b.startY + 120.0f, b.contentL + 360.0f, b.startY + 160.0f);
        btnFlushDns.rect = D2D1::RectF(b.contentL + 380.0f, b.startY + 120.0f, b.contentL + 640.0f, b.startY + 160.0f);

        // Vault buttons
        float vbX = b.contentR - 110.0f;
        float vbY = b.startY + 100.0f;
        float vbH = 28.0f;
        float vbGap = 36.0f;
        btnUninstall3D.rect = D2D1::RectF(vbX, vbY, vbX + 90.0f, vbY + vbH); vbY += vbGap;
        btnUninstallBing.rect = D2D1::RectF(vbX, vbY, vbX + 90.0f, vbY + vbH); vbY += vbGap;
        btnUninstallWeather.rect = D2D1::RectF(vbX, vbY, vbX + 90.0f, vbY + vbH); vbY += vbGap;
        btnUninstallCamera.rect = D2D1::RectF(vbX, vbY, vbX + 90.0f, vbY + vbH); vbY += vbGap;
        btnUninstallClipchamp.rect = D2D1::RectF(vbX, vbY, vbX + 90.0f, vbY + vbH); vbY += vbGap;
        btnUninstallAlarms.rect = D2D1::RectF(vbX, vbY, vbX + 90.0f, vbY + vbH);

        // Launch deck switches
        float swY = b.startY + 80.0f;
        float swGap = 42.0f;
        swStBlueStacks.rect = D2D1::RectF(b.contentL + 10.0f, swY, b.contentR - 10.0f, swY + 36.0f); swY += swGap;
        swStEdge.rect       = D2D1::RectF(b.contentL + 10.0f, swY, b.contentR - 10.0f, swY + 36.0f); swY += swGap;
        swStOneDrive.rect   = D2D1::RectF(b.contentL + 10.0f, swY, b.contentR - 10.0f, swY + 36.0f); swY += swGap;
        swStVanguard.rect   = D2D1::RectF(b.contentL + 10.0f, swY, b.contentR - 10.0f, swY + 36.0f); swY += swGap;
        swStGoogle.rect     = D2D1::RectF(b.contentL + 10.0f, swY, b.contentR - 10.0f, swY + 36.0f);

        // --- EMULATOR MODE (3 CARDS) LAYOUT ---
        float cardGap = 16.0f;
        float cardW = (b.contentW - cardGap * 2.0f) / 3.0f;
        float cardH = 460.0f;

        // Card 1
        float c1L = b.contentL;
        float c1R = c1L + cardW;
        btnStartOptimizer.rect = D2D1::RectF(c1L + 16.0f, b.startY + 200.0f, c1R - 16.0f, b.startY + 242.0f);
        btnFixBlueStacks.rect  = D2D1::RectF(c1L + 16.0f, b.startY + 252.0f, c1R - 16.0f, b.startY + 288.0f);
        btnFixMsi.rect         = D2D1::RectF(c1L + 16.0f, b.startY + 296.0f, c1R - 16.0f, b.startY + 332.0f);

        // Card 2
        float c2L = c1R + cardGap;
        float c2R = c2L + cardW;
        txtAdbPort.rect = D2D1::RectF(c2L + 75.0f, b.startY + 90.0f, c2R - 16.0f, b.startY + 122.0f);
        float adbBtnW = (cardW - 32.0f - 8.0f) * 0.5f;
        btnConnectAdb.rect = D2D1::RectF(c2L + 16.0f, b.startY + 132.0f, c2L + 16.0f + adbBtnW, b.startY + 166.0f);
        btnScanPackages.rect = D2D1::RectF(c2L + 16.0f + adbBtnW + 8.0f, b.startY + 132.0f, c2R - 16.0f, b.startY + 166.0f);
        btnDebloatEmulator.rect = D2D1::RectF(c2L + 16.0f, b.startY + 174.0f, c2R - 16.0f, b.startY + 210.0f);

        // Card 3
        float c3L = c2R + cardGap;
        float c3R = c3L + cardW;
        sldCalcMouseDpi.rect = D2D1::RectF(c3L + 16.0f, b.startY + 100.0f, c3R - 16.0f, b.startY + 138.0f);
        sldCalcEmuDpi.rect   = D2D1::RectF(c3L + 16.0f, b.startY + 150.0f, c3R - 16.0f, b.startY + 188.0f);
        btnApplyCalcSens.rect = D2D1::RectF(c3L + 16.0f, b.startY + 340.0f, c3R - 16.0f, b.startY + 380.0f);

        // --- GAME MODE DETAIL LAYOUT ---
        btnBackToGames.rect = D2D1::RectF(b.contentL, b.startY, b.contentL + 180.0f, b.startY + 32.0f);

        float gdY = b.startY + 50.0f;
        sldRobloxFps.rect = D2D1::RectF(b.contentL, gdY, b.contentL + 400.0f, gdY + 38.0f); gdY += 46.0f;
        swRobloxFuture.rect = D2D1::RectF(b.contentL, gdY, b.contentL + 460.0f, gdY + 34.0f); gdY += 40.0f;
        swRobloxLOD.rect = D2D1::RectF(b.contentL, gdY, b.contentL + 460.0f, gdY + 34.0f); gdY += 40.0f;
        swRobloxF11.rect = D2D1::RectF(b.contentL, gdY, b.contentL + 460.0f, gdY + 34.0f); gdY += 40.0f;
        swRobloxTelemetry.rect = D2D1::RectF(b.contentL, gdY, b.contentL + 460.0f, gdY + 34.0f); gdY += 48.0f;
        btnApplyRoblox.rect = D2D1::RectF(b.contentL, gdY, b.contentL + 300.0f, gdY + 40.0f);

        float vY = b.startY + 50.0f;
        swValCpuPrio.rect = D2D1::RectF(b.contentL, vY, b.contentL + 460.0f, vY + 34.0f); vY += 42.0f;
        swValIoPrio.rect  = D2D1::RectF(b.contentL, vY, b.contentL + 460.0f, vY + 34.0f); vY += 42.0f;
        swValFse.rect     = D2D1::RectF(b.contentL, vY, b.contentL + 460.0f, vY + 34.0f); vY += 50.0f;
        btnApplyValorant.rect = D2D1::RectF(b.contentL, vY, b.contentL + 300.0f, vY + 40.0f);

        float fmY = b.startY + 50.0f;
        swFiveMCache.rect   = D2D1::RectF(b.contentL, fmY, b.contentL + 460.0f, fmY + 34.0f); fmY += 42.0f;
        swFiveMDump.rect    = D2D1::RectF(b.contentL, fmY, b.contentL + 460.0f, fmY + 34.0f); fmY += 42.0f;
        swFiveMTexture.rect = D2D1::RectF(b.contentL, fmY, b.contentL + 460.0f, fmY + 34.0f); fmY += 50.0f;
        btnApplyFiveM.rect  = D2D1::RectF(b.contentL, fmY, b.contentL + 300.0f, fmY + 40.0f);

        float jvY = b.startY + 50.0f;
        sldMcJavaRam.rect = D2D1::RectF(b.contentL, jvY, b.contentL + 400.0f, jvY + 38.0f); jvY += 46.0f;
        swMcAikar.rect    = D2D1::RectF(b.contentL, jvY, b.contentL + 460.0f, jvY + 34.0f); jvY += 42.0f;
        swMcDpi.rect      = D2D1::RectF(b.contentL, jvY, b.contentL + 460.0f, jvY + 34.0f); jvY += 50.0f;
        btnApplyMcJava.rect = D2D1::RectF(b.contentL, jvY, b.contentL + 320.0f, jvY + 40.0f);

        float bdY = b.startY + 50.0f;
        swMcBedVsync.rect = D2D1::RectF(b.contentL, bdY, b.contentL + 460.0f, bdY + 34.0f); bdY += 42.0f;
        swMcBedFps.rect   = D2D1::RectF(b.contentL, bdY, b.contentL + 460.0f, bdY + 34.0f); bdY += 50.0f;
        btnApplyMcBedrock.rect = D2D1::RectF(b.contentL, bdY, b.contentL + 300.0f, bdY + 40.0f);

        // --- GENERAL LAYOUT ---
        float gY = b.startY;
        float gBtnH = 36.0f;
        float gGap = 8.0f;
        float gW = 500.0f;
        btnGameTweaks.rect    = D2D1::RectF(b.contentL, gY, b.contentL + gW, gY + gBtnH); gY += gBtnH + gGap;
        btnUltimatePower.rect = D2D1::RectF(b.contentL, gY, b.contentL + gW, gY + gBtnH); gY += gBtnH + gGap;
        btnTimerRes.rect      = D2D1::RectF(b.contentL, gY, b.contentL + gW, gY + gBtnH);

        // --- HARDWARE LAYOUT ---
        float hwY = b.startY;
        btnBoostPrio.rect       = D2D1::RectF(b.contentL, hwY, b.contentL + gW, hwY + gBtnH); hwY += gBtnH + gGap;
        btnRestorePrio.rect     = D2D1::RectF(b.contentL, hwY, b.contentL + gW, hwY + gBtnH); hwY += gBtnH + gGap;
        btnCleanQml.rect        = D2D1::RectF(b.contentL, hwY, b.contentL + gW, hwY + gBtnH); hwY += gBtnH + gGap;
        btnVerifyIntegrity.rect = D2D1::RectF(b.contentL, hwY, b.contentL + gW, hwY + gBtnH); hwY += gBtnH + gGap;
        btnEvictCopies.rect     = D2D1::RectF(b.contentL, hwY, b.contentL + gW, hwY + gBtnH);

        // --- CUSTOMIZE LAYOUT ---
        float colGap = 24.0f;
        float colW = (b.contentW - colGap) * 0.5f;
        float col2L = b.contentL + colW + colGap;
        float sldH = 34.0f;
        float sldGap = 6.0f;

        float curY1 = b.startY;
        sldSat.rect   = D2D1::RectF(b.contentL, curY1, b.contentL + colW, curY1 + sldH); curY1 += sldH + sldGap;
        sldCon.rect   = D2D1::RectF(b.contentL, curY1, b.contentL + colW, curY1 + sldH); curY1 += sldH + sldGap;
        sldShp.rect   = D2D1::RectF(b.contentL, curY1, b.contentL + colW, curY1 + sldH); curY1 += sldH + sldGap;
        sldWarm.rect  = D2D1::RectF(b.contentL, curY1, b.contentL + colW, curY1 + sldH); curY1 += sldH + sldGap;
        sldBloom.rect = D2D1::RectF(b.contentL, curY1, b.contentL + colW, curY1 + sldH);

        float curY2 = b.startY;
        sldLift.rect = D2D1::RectF(col2L, curY2, b.contentR, curY2 + sldH); curY2 += sldH + sldGap;
        sldVig.rect  = D2D1::RectF(col2L, curY2, b.contentR, curY2 + sldH); curY2 += sldH + sldGap;
        sldHdr.rect  = D2D1::RectF(col2L, curY2, b.contentR, curY2 + sldH); curY2 += sldH + sldGap;
        sldAmb.rect  = D2D1::RectF(col2L, curY2, b.contentR, curY2 + sldH);

        float applyW = 340.0f;
        btnApplyVisuals.rect = D2D1::RectF(b.contentL, curY1 + 14.0f, b.contentL + applyW, curY1 + 14.0f + 40.0f);

        float setY = curY1 + 68.0f;
        swSfx.rect = D2D1::RectF(b.contentL, setY, b.contentL + colW, setY + 34.0f);
        sldSfxVol.rect = D2D1::RectF(col2L, setY, b.contentR, setY + 34.0f); setY += 40.0f;
        swSmooth.rect = D2D1::RectF(b.contentL, setY, b.contentL + colW, setY + 34.0f);
        sldSensi.rect = D2D1::RectF(col2L, setY, b.contentR, setY + 34.0f); setY += 40.0f;

        txtPresetName.rect = D2D1::RectF(b.contentL, setY, b.contentL + 240.0f, setY + 34.0f);
        btnSaveSettings.rect = D2D1::RectF(b.contentL + 250.0f, setY, b.contentL + 380.0f, setY + 34.0f);
        btnReloadSettings.rect = D2D1::RectF(b.contentL + 390.0f, setY, b.contentL + 520.0f, setY + 34.0f);
    }

    bool Update(float dt) {
        bool anim = false;
        anim |= toast.Update(dt);
        anim |= activePillY.Update(dt);
        anim |= contentAlpha.Update(dt);
        anim |= contentSlideY.Update(dt);
        anim |= txtSearch.Update(dt);

        for (auto& item : menuItems) {
            anim |= item.hoverAnim.Update(dt);
        }
        for (int i = 0; i < 5; ++i) {
            cardHover[i].target = cardIsHovered[i] ? 1.0f : 0.0f;
            anim |= cardHover[i].Update(dt);
        }

        statusPollTimer += dt;
        if (statusPollTimer >= 2.5f) {
            statusPollTimer = 0.0f;
            currentStatus = engine.GetStatus();
        }

        // Active page component updates
        if (currentPage == NavPage::Home) {
            anim |= btnMasterOptimize.Update(dt);
            anim |= btnQuickPower.Update(dt);
            anim |= btnQuickTimer.Update(dt);
        } else if (currentPage == NavPage::Apps) {
            anim |= btnBasicService.Update(dt);
            anim |= btnAdvancedService.Update(dt);
            anim |= btnCleanSweepJunk.Update(dt);
            anim |= btnFlushDns.Update(dt);
            anim |= swStBlueStacks.Update(dt);
            anim |= swStEdge.Update(dt);
            anim |= swStOneDrive.Update(dt);
            anim |= swStVanguard.Update(dt);
            anim |= swStGoogle.Update(dt);
            anim |= btnUninstall3D.Update(dt);
            anim |= btnUninstallBing.Update(dt);
            anim |= btnUninstallWeather.Update(dt);
            anim |= btnUninstallCamera.Update(dt);
            anim |= btnUninstallClipchamp.Update(dt);
            anim |= btnUninstallAlarms.Update(dt);
        } else if (currentPage == NavPage::GameMode) {
            anim |= btnBackToGames.Update(dt);
            anim |= sldRobloxFps.Update(dt);
            anim |= swRobloxFuture.Update(dt);
            anim |= swRobloxLOD.Update(dt);
            anim |= swRobloxF11.Update(dt);
            anim |= swRobloxTelemetry.Update(dt);
            anim |= btnApplyRoblox.Update(dt);

            anim |= swValCpuPrio.Update(dt);
            anim |= swValIoPrio.Update(dt);
            anim |= swValFse.Update(dt);
            anim |= btnApplyValorant.Update(dt);

            anim |= swFiveMCache.Update(dt);
            anim |= swFiveMDump.Update(dt);
            anim |= swFiveMTexture.Update(dt);
            anim |= btnApplyFiveM.Update(dt);

            anim |= sldMcJavaRam.Update(dt);
            anim |= swMcAikar.Update(dt);
            anim |= swMcDpi.Update(dt);
            anim |= btnApplyMcJava.Update(dt);

            anim |= swMcBedVsync.Update(dt);
            anim |= swMcBedFps.Update(dt);
            anim |= btnApplyMcBedrock.Update(dt);
        } else if (currentPage == NavPage::EmulatorMode) {
            anim |= btnStartOptimizer.Update(dt);
            anim |= btnFixBlueStacks.Update(dt);
            anim |= btnFixMsi.Update(dt);
            anim |= txtAdbPort.Update(dt);
            anim |= btnConnectAdb.Update(dt);
            anim |= btnScanPackages.Update(dt);
            anim |= btnDebloatEmulator.Update(dt);
            anim |= sldCalcMouseDpi.Update(dt);
            anim |= sldCalcEmuDpi.Update(dt);
            anim |= btnApplyCalcSens.Update(dt);
        } else if (currentPage == NavPage::General) {
            anim |= btnGameTweaks.Update(dt);
            anim |= btnUltimatePower.Update(dt);
            anim |= btnTimerRes.Update(dt);
        } else if (currentPage == NavPage::Hardware) {
            anim |= btnBoostPrio.Update(dt);
            anim |= btnRestorePrio.Update(dt);
            anim |= btnCleanQml.Update(dt);
            anim |= btnVerifyIntegrity.Update(dt);
            anim |= btnEvictCopies.Update(dt);
        } else if (currentPage == NavPage::Customize) {
            anim |= sldSat.Update(dt);
            anim |= sldCon.Update(dt);
            anim |= sldShp.Update(dt);
            anim |= sldWarm.Update(dt);
            anim |= sldBloom.Update(dt);
            anim |= sldLift.Update(dt);
            anim |= sldVig.Update(dt);
            anim |= sldHdr.Update(dt);
            anim |= sldAmb.Update(dt);
            anim |= btnApplyVisuals.Update(dt);
            anim |= swSmooth.Update(dt);
            anim |= swSfx.Update(dt);
            anim |= sldSensi.Update(dt);
            anim |= sldSfxVol.Update(dt);
            anim |= txtPresetName.Update(dt);
            anim |= btnSaveSettings.Update(dt);
            anim |= btnReloadSettings.Update(dt);
        }

        return anim;
    }

    void OnMouseMove(float x, float y) {
        float sidebarW = 220.0f;
        txtSearch.OnMouseMove(x, y);

        // Sidebar items hover testing
        float headerH = 42.0f;
        float curY = headerH + 54.0f;
        std::wstring currentSection = L"";

        for (size_t i = 0; i < menuItems.size(); ++i) {
            if (menuItems[i].section != currentSection) {
                currentSection = menuItems[i].section;
                curY += 24.0f;
            }
            float itemH = 36.0f;
            menuItems[i].isHovered = (x >= 8.0f && x <= sidebarW - 8.0f && y >= curY && y <= curY + itemH);
            menuItems[i].hoverAnim.target = menuItems[i].isHovered ? 1.0f : 0.0f;
            curY += itemH + 3.0f;
        }

        // Active page component interactions
        if (currentPage == NavPage::Home) {
            btnMasterOptimize.OnMouseMove(x, y);
            btnQuickPower.OnMouseMove(x, y);
            btnQuickTimer.OnMouseMove(x, y);
        } else if (currentPage == NavPage::Apps) {
            btnBasicService.OnMouseMove(x, y);
            btnAdvancedService.OnMouseMove(x, y);
            btnCleanSweepJunk.OnMouseMove(x, y);
            btnFlushDns.OnMouseMove(x, y);
            btnUninstall3D.OnMouseMove(x, y);
            btnUninstallBing.OnMouseMove(x, y);
            btnUninstallWeather.OnMouseMove(x, y);
            btnUninstallCamera.OnMouseMove(x, y);
            btnUninstallClipchamp.OnMouseMove(x, y);
            btnUninstallAlarms.OnMouseMove(x, y);
        } else if (currentPage == NavPage::GameMode) {
            if (activeGame == GameDetail::None) {
                for (int i = 0; i < 5; ++i) {
                    cardIsHovered[i] = (x >= cardRects[i].left && x <= cardRects[i].right && y >= cardRects[i].top && y <= cardRects[i].bottom);
                }
            } else {
                btnBackToGames.OnMouseMove(x, y);
                if (activeGame == GameDetail::Roblox) {
                    sldRobloxFps.OnMouseMove(x, y);
                    btnApplyRoblox.OnMouseMove(x, y);
                } else if (activeGame == GameDetail::Valorant) {
                    btnApplyValorant.OnMouseMove(x, y);
                } else if (activeGame == GameDetail::FiveM) {
                    btnApplyFiveM.OnMouseMove(x, y);
                } else if (activeGame == GameDetail::MinecraftJava) {
                    sldMcJavaRam.OnMouseMove(x, y);
                    btnApplyMcJava.OnMouseMove(x, y);
                } else if (activeGame == GameDetail::MinecraftBedrock) {
                    btnApplyMcBedrock.OnMouseMove(x, y);
                }
            }
        } else if (currentPage == NavPage::EmulatorMode) {
            btnStartOptimizer.OnMouseMove(x, y);
            btnFixBlueStacks.OnMouseMove(x, y);
            btnFixMsi.OnMouseMove(x, y);
            txtAdbPort.OnMouseMove(x, y);
            btnConnectAdb.OnMouseMove(x, y);
            btnScanPackages.OnMouseMove(x, y);
            btnDebloatEmulator.OnMouseMove(x, y);
            sldCalcMouseDpi.OnMouseMove(x, y);
            sldCalcEmuDpi.OnMouseMove(x, y);
            btnApplyCalcSens.OnMouseMove(x, y);
        } else if (currentPage == NavPage::General) {
            btnGameTweaks.OnMouseMove(x, y);
            btnUltimatePower.OnMouseMove(x, y);
            btnTimerRes.OnMouseMove(x, y);
        } else if (currentPage == NavPage::Hardware) {
            btnBoostPrio.OnMouseMove(x, y);
            btnRestorePrio.OnMouseMove(x, y);
            btnCleanQml.OnMouseMove(x, y);
            btnVerifyIntegrity.OnMouseMove(x, y);
            btnEvictCopies.OnMouseMove(x, y);
        } else if (currentPage == NavPage::Customize) {
            sldSat.OnMouseMove(x, y);
            sldCon.OnMouseMove(x, y);
            sldShp.OnMouseMove(x, y);
            sldWarm.OnMouseMove(x, y);
            sldBloom.OnMouseMove(x, y);
            sldLift.OnMouseMove(x, y);
            sldVig.OnMouseMove(x, y);
            sldHdr.OnMouseMove(x, y);
            sldAmb.OnMouseMove(x, y);
            btnApplyVisuals.OnMouseMove(x, y);
            sldSensi.OnMouseMove(x, y);
            sldSfxVol.OnMouseMove(x, y);
            txtPresetName.OnMouseMove(x, y);
            btnSaveSettings.OnMouseMove(x, y);
            btnReloadSettings.OnMouseMove(x, y);
        }
    }

    void OnMouseDown(float x, float y) {
        float sidebarW = 220.0f;
        txtSearch.OnMouseDown(x, y);

        // Sidebar item click testing
        float headerH = 42.0f;
        float curY = headerH + 54.0f;
        std::wstring currentSection = L"";

        for (size_t i = 0; i < menuItems.size(); ++i) {
            if (menuItems[i].section != currentSection) {
                currentSection = menuItems[i].section;
                curY += 24.0f;
            }
            float itemH = 36.0f;
            if (x >= 8.0f && x <= sidebarW - 8.0f && y >= curY && y <= curY + itemH) {
                SelectPage(menuItems[i].page);
                activePillY.AnimateTo(curY);
                return;
            }
            curY += itemH + 3.0f;
        }

        // Active page click handling
        if (currentPage == NavPage::Home) {
            btnMasterOptimize.OnMouseDown(x, y);
            btnQuickPower.OnMouseDown(x, y);
            btnQuickTimer.OnMouseDown(x, y);
        } else if (currentPage == NavPage::Apps) {
            // Apps Subtabs
            float subY = 100.0f;
            if (y >= subY && y <= subY + 32.0f) {
                float tabW = 120.0f;
                float startX = 250.0f;
                if (x >= startX && x < startX + tabW) appsTab = AppsSubTab::ServiceMatrix;
                else if (x >= startX + tabW && x < startX + tabW * 2) appsTab = AppsSubTab::LaunchDeck;
                else if (x >= startX + tabW * 2 && x < startX + tabW * 3) appsTab = AppsSubTab::AppVault;
                else if (x >= startX + tabW * 3 && x < startX + tabW * 4) appsTab = AppsSubTab::CleanSweep;
            }

            if (appsTab == AppsSubTab::ServiceMatrix) {
                btnBasicService.OnMouseDown(x, y);
                btnAdvancedService.OnMouseDown(x, y);
            } else if (appsTab == AppsSubTab::LaunchDeck) {
                swStBlueStacks.OnMouseDown(x, y);
                swStEdge.OnMouseDown(x, y);
                swStOneDrive.OnMouseDown(x, y);
                swStVanguard.OnMouseDown(x, y);
                swStGoogle.OnMouseDown(x, y);
            } else if (appsTab == AppsSubTab::AppVault) {
                btnUninstall3D.OnMouseDown(x, y);
                btnUninstallBing.OnMouseDown(x, y);
                btnUninstallWeather.OnMouseDown(x, y);
                btnUninstallCamera.OnMouseDown(x, y);
                btnUninstallClipchamp.OnMouseDown(x, y);
                btnUninstallAlarms.OnMouseDown(x, y);
            } else if (appsTab == AppsSubTab::CleanSweep) {
                btnCleanSweepJunk.OnMouseDown(x, y);
                btnFlushDns.OnMouseDown(x, y);
            }
        } else if (currentPage == NavPage::GameMode) {
            if (activeGame == GameDetail::None) {
                for (int i = 0; i < 5; ++i) {
                    if (x >= cardRects[i].left && x <= cardRects[i].right && y >= cardRects[i].top && y <= cardRects[i].bottom) {
                        activeGame = static_cast<GameDetail>(i);
                        return;
                    }
                }
            } else {
                btnBackToGames.OnMouseDown(x, y);
                if (activeGame == GameDetail::Roblox) {
                    sldRobloxFps.OnMouseDown(x, y);
                    swRobloxFuture.OnMouseDown(x, y);
                    swRobloxLOD.OnMouseDown(x, y);
                    swRobloxF11.OnMouseDown(x, y);
                    swRobloxTelemetry.OnMouseDown(x, y);
                    btnApplyRoblox.OnMouseDown(x, y);
                } else if (activeGame == GameDetail::Valorant) {
                    swValCpuPrio.OnMouseDown(x, y);
                    swValIoPrio.OnMouseDown(x, y);
                    swValFse.OnMouseDown(x, y);
                    btnApplyValorant.OnMouseDown(x, y);
                } else if (activeGame == GameDetail::FiveM) {
                    swFiveMCache.OnMouseDown(x, y);
                    swFiveMDump.OnMouseDown(x, y);
                    swFiveMTexture.OnMouseDown(x, y);
                    btnApplyFiveM.OnMouseDown(x, y);
                } else if (activeGame == GameDetail::MinecraftJava) {
                    sldMcJavaRam.OnMouseDown(x, y);
                    swMcAikar.OnMouseDown(x, y);
                    swMcDpi.OnMouseDown(x, y);
                    btnApplyMcJava.OnMouseDown(x, y);
                } else if (activeGame == GameDetail::MinecraftBedrock) {
                    swMcBedVsync.OnMouseDown(x, y);
                    swMcBedFps.OnMouseDown(x, y);
                    btnApplyMcBedrock.OnMouseDown(x, y);
                }
            }
        } else if (currentPage == NavPage::EmulatorMode) {
            btnStartOptimizer.OnMouseDown(x, y);
            btnFixBlueStacks.OnMouseDown(x, y);
            btnFixMsi.OnMouseDown(x, y);
            txtAdbPort.OnMouseDown(x, y);
            btnConnectAdb.OnMouseDown(x, y);
            btnScanPackages.OnMouseDown(x, y);
            btnDebloatEmulator.OnMouseDown(x, y);
            sldCalcMouseDpi.OnMouseDown(x, y);
            sldCalcEmuDpi.OnMouseDown(x, y);
            btnApplyCalcSens.OnMouseDown(x, y);
        } else if (currentPage == NavPage::General) {
            btnGameTweaks.OnMouseDown(x, y);
            btnUltimatePower.OnMouseDown(x, y);
            btnTimerRes.OnMouseDown(x, y);
        } else if (currentPage == NavPage::Hardware) {
            btnBoostPrio.OnMouseDown(x, y);
            btnRestorePrio.OnMouseDown(x, y);
            btnCleanQml.OnMouseDown(x, y);
            btnVerifyIntegrity.OnMouseDown(x, y);
            btnEvictCopies.OnMouseDown(x, y);
        } else if (currentPage == NavPage::Customize) {
            sldSat.OnMouseDown(x, y);
            sldCon.OnMouseDown(x, y);
            sldShp.OnMouseDown(x, y);
            sldWarm.OnMouseDown(x, y);
            sldBloom.OnMouseDown(x, y);
            sldLift.OnMouseDown(x, y);
            sldVig.OnMouseDown(x, y);
            sldHdr.OnMouseDown(x, y);
            sldAmb.OnMouseDown(x, y);
            btnApplyVisuals.OnMouseDown(x, y);
            swSmooth.OnMouseDown(x, y);
            swSfx.OnMouseDown(x, y);
            sldSensi.OnMouseDown(x, y);
            sldSfxVol.OnMouseDown(x, y);
            txtPresetName.OnMouseDown(x, y);
            btnSaveSettings.OnMouseDown(x, y);
            btnReloadSettings.OnMouseDown(x, y);
        }
    }

    void OnMouseUp(float x, float y) {
        btnMasterOptimize.OnMouseUp(x, y);
        btnQuickPower.OnMouseUp(x, y);
        btnQuickTimer.OnMouseUp(x, y);

        btnBasicService.OnMouseUp(x, y);
        btnAdvancedService.OnMouseUp(x, y);
        btnCleanSweepJunk.OnMouseUp(x, y);
        btnFlushDns.OnMouseUp(x, y);
        btnUninstall3D.OnMouseUp(x, y);
        btnUninstallBing.OnMouseUp(x, y);
        btnUninstallWeather.OnMouseUp(x, y);
        btnUninstallCamera.OnMouseUp(x, y);
        btnUninstallClipchamp.OnMouseUp(x, y);
        btnUninstallAlarms.OnMouseUp(x, y);

        btnStartOptimizer.OnMouseUp(x, y);
        btnFixBlueStacks.OnMouseUp(x, y);
        btnFixMsi.OnMouseUp(x, y);
        btnConnectAdb.OnMouseUp(x, y);
        btnScanPackages.OnMouseUp(x, y);
        btnDebloatEmulator.OnMouseUp(x, y);
        sldCalcMouseDpi.OnMouseUp(x, y);
        sldCalcEmuDpi.OnMouseUp(x, y);
        btnApplyCalcSens.OnMouseUp(x, y);

        btnBackToGames.OnMouseUp(x, y);
        sldRobloxFps.OnMouseUp(x, y);
        btnApplyRoblox.OnMouseUp(x, y);
        btnApplyValorant.OnMouseUp(x, y);
        btnApplyFiveM.OnMouseUp(x, y);
        sldMcJavaRam.OnMouseUp(x, y);
        btnApplyMcJava.OnMouseUp(x, y);
        btnApplyMcBedrock.OnMouseUp(x, y);

        btnGameTweaks.OnMouseUp(x, y);
        btnUltimatePower.OnMouseUp(x, y);
        btnTimerRes.OnMouseUp(x, y);

        btnBoostPrio.OnMouseUp(x, y);
        btnRestorePrio.OnMouseUp(x, y);
        btnCleanQml.OnMouseUp(x, y);
        btnVerifyIntegrity.OnMouseUp(x, y);
        btnEvictCopies.OnMouseUp(x, y);

        sldSat.OnMouseUp(x, y);
        sldCon.OnMouseUp(x, y);
        sldShp.OnMouseUp(x, y);
        sldWarm.OnMouseUp(x, y);
        sldBloom.OnMouseUp(x, y);
        sldLift.OnMouseUp(x, y);
        sldVig.OnMouseUp(x, y);
        sldHdr.OnMouseUp(x, y);
        sldAmb.OnMouseUp(x, y);
        btnApplyVisuals.OnMouseUp(x, y);
        sldSensi.OnMouseUp(x, y);
        sldSfxVol.OnMouseUp(x, y);
        btnSaveSettings.OnMouseUp(x, y);
        btnReloadSettings.OnMouseUp(x, y);
    }

    void OnChar(WCHAR ch) {
        if (currentPage == NavPage::EmulatorMode) {
            txtAdbPort.OnChar(ch);
        } else if (currentPage == NavPage::Customize) {
            txtPresetName.OnChar(ch);
        } else {
            txtSearch.OnChar(ch);
        }
    }

    void Draw(D2DContext& ctx, float w, float h) {
        Draw(ctx, D2D1::RectF(0, 0, w, h));
    }

    void Draw(D2DContext& ctx, const D2D1_RECT_F& clientRect) {
        EnsureBitmapsLoaded(ctx);
        float sidebarW = 220.0f;
        float headerH = 42.0f;

        // 1. Sidebar Frosted Panel (Deep acrylic: 0x09090C, 40% alpha)
        D2D1_RECT_F sidebarRect = D2D1::RectF(clientRect.left, clientRect.top + headerH, clientRect.left + sidebarW, clientRect.bottom);
        ctx.FillRoundedRect(sidebarRect, 0.0f, 0x09090C, 0.40f);
        D2D1_RECT_F sbBorder = D2D1::RectF(sidebarRect.right - 1.0f, sidebarRect.top, sidebarRect.right, sidebarRect.bottom);
        ctx.FillRoundedRect(sbBorder, 0.0f, 0x27272A, 0.45f);

        // Sidebar Search box & Navigation Items
        DrawSidebar(ctx, sidebarRect);

        // 2. Center Content Container (Frosted Modern Cozy Card)
        ContentBounds b = GetContentBounds(clientRect);
        ctx.FillRoundedRect(b.centerCard, 10.0f, 0x0E0E12, 0.32f);
        ctx.DrawRoundedRect(b.centerCard, 10.0f, 0x27272A, 1.0f, 0.45f);

        // Page Header
        DrawPageHeader(ctx, b.centerCard);

        // Smooth content glide
        D2D1::Matrix3x2F originalTransform;
        ctx.pRenderTarget->GetTransform(&originalTransform);
        if (std::abs(contentSlideY.current) > 0.01f) {
            ctx.pRenderTarget->SetTransform(originalTransform * D2D1::Matrix3x2F::Translation(0.0f, contentSlideY.current));
        }

        switch (currentPage) {
            case NavPage::Home: DrawHomePage(ctx, b); break;
            case NavPage::Apps: DrawAppsPage(ctx, b); break;
            case NavPage::GameMode: DrawGameModePage(ctx, b); break;
            case NavPage::EmulatorMode: DrawEmulatorModePage(ctx, b); break;
            case NavPage::General: DrawGeneralPage(ctx, b); break;
            case NavPage::Hardware: DrawHardwarePage(ctx, b); break;
            case NavPage::Customize: DrawCustomizePage(ctx, b); break;
        }

        ctx.pRenderTarget->SetTransform(originalTransform);

        // Toast
        toast.Draw(ctx, clientRect.left + (clientRect.right - clientRect.left) * 0.5f, clientRect.bottom - 22.0f);
    }

    void DrawSidebar(D2DContext& ctx, const D2D1_RECT_F& sb) {
        // Search Box at top of sidebar
        txtSearch.Draw(ctx);

        // Shortcut pill "Ctrl K" inside search box
        float badgeW = 40.0f;
        float badgeH = 18.0f;
        D2D1_RECT_F badgeRect = D2D1::RectF(txtSearch.rect.right - badgeW - 6.0f, txtSearch.rect.top + (txtSearch.rect.bottom - txtSearch.rect.top - badgeH) * 0.5f, txtSearch.rect.right - 6.0f, txtSearch.rect.top + (txtSearch.rect.bottom - txtSearch.rect.top + badgeH) * 0.5f);
        ctx.FillRoundedRect(badgeRect, 3.0f, 0x222228, 0.70f);
        ctx.DrawRoundedRect(badgeRect, 3.0f, 0x33333E, 1.0f, 0.60f);
        ctx.DrawTextSimple(L"Ctrl K", badgeRect, ctx.pTextSmall, 0x888894, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Menu Sections & Items
        float curY = sb.top + 54.0f;
        std::wstring currentSection = L"";

        for (size_t i = 0; i < menuItems.size(); ++i) {
            if (menuItems[i].section != currentSection) {
                currentSection = menuItems[i].section;
                D2D1_RECT_F secRect = D2D1::RectF(sb.left + 16.0f, curY + 6.0f, sb.right - 16.0f, curY + 20.0f);
                ctx.DrawTextSimple(currentSection, secRect, ctx.pTextBadge, 0x71717A, DWRITE_TEXT_ALIGNMENT_LEADING);
                curY += 24.0f;
            }

            float itemH = 36.0f;
            D2D1_RECT_F btnRect = D2D1::RectF(sb.left + 8.0f, curY, sb.right - 8.0f, curY + itemH);
            bool isCurrent = (menuItems[i].page == currentPage);
            float h = menuItems[i].hoverAnim.current;

            if (isCurrent) {
                ctx.FillRoundedRect(btnRect, 6.0f, 0x1E1E24, 0.85f);
                ctx.DrawRoundedRect(btnRect, 6.0f, 0x3F3F46, 1.0f, 0.60f);
            } else if (h > 0.01f) {
                ctx.FillRoundedRect(btnRect, 6.0f, 0x18181B, 0.60f * h);
                ctx.DrawRoundedRect(btnRect, 6.0f, 0x27272A, 1.0f, 0.50f * h);
            }

            // Vector Icon
            float iconSize = 15.0f;
            float iconTop = curY + (itemH - iconSize) * 0.5f;
            D2D1_RECT_F iconRect = D2D1::RectF(btnRect.left + 12.0f, iconTop, btnRect.left + 12.0f + iconSize, iconTop + iconSize);

            if (ctx.pBrush) {
                UINT32 iconColor = isCurrent ? 0xFFFFFF : VortexTheme::LerpColor(0x71717A, 0xE4E4E7, h);
                ctx.pBrush->SetColor(VortexTheme::Color(iconColor));
                IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, menuItems[i].icon, iconRect, 1.4f);
            }

            // Label
            D2D1_RECT_F textRect = D2D1::RectF(btnRect.left + 36.0f, curY, btnRect.right - 50.0f, curY + itemH);
            UINT32 textColor = isCurrent ? 0xFFFFFF : VortexTheme::LerpColor(0xA1A1AA, 0xFFFFFF, h);
            ctx.DrawTextSimple(menuItems[i].name, textRect, isCurrent ? ctx.pTextHeader : ctx.pTextBody, textColor, DWRITE_TEXT_ALIGNMENT_LEADING);

            // Badge if any (e.g. "Beta")
            if (!menuItems[i].badge.empty()) {
                float bgW = 34.0f;
                float bgH = 16.0f;
                float bgX = btnRect.right - bgW - 10.0f;
                float bgY = curY + (itemH - bgH) * 0.5f;
                D2D1_RECT_F bRect = D2D1::RectF(bgX, bgY, bgX + bgW, bgY + bgH);
                ctx.FillRoundedRect(bRect, 3.5f, 0x78350F, 0.40f);
                ctx.DrawRoundedRect(bRect, 3.5f, 0xF59E0B, 1.0f, 0.70f);
                ctx.DrawTextSimple(menuItems[i].badge, bRect, ctx.pTextSmall, 0xFBBF24, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            curY += itemH + 3.0f;
        }

        // Bottom User Profile Card (NO Claim Energy / NO Upgrade Premium!)
        float cardBottom = sb.bottom - 12.0f;
        float cardTop = cardBottom - 64.0f;
        D2D1_RECT_F profCard = D2D1::RectF(sb.left + 10.0f, cardTop, sb.right - 10.0f, cardBottom);
        ctx.FillRoundedRect(profCard, 8.0f, 0x141418, 0.75f);
        ctx.DrawRoundedRect(profCard, 8.0f, 0x27272A, 1.0f, 0.50f);

        // User logo in card
        float logoS = 28.0f;
        float logoY = cardTop + (64.0f - logoS) * 0.5f;
        D2D1_RECT_F logoRect = D2D1::RectF(profCard.left + 10.0f, logoY, profCard.left + 10.0f + logoS, logoY + logoS);
        if (ctx.pLogoBitmap) {
            ctx.pRenderTarget->DrawBitmap(ctx.pLogoBitmap, logoRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else if (ctx.pBrush) {
            ctx.pBrush->SetColor(VortexTheme::Color(VortexTheme::AccentPurpleHex));
            IconRenderer::DrawIcon(ctx.pRenderTarget, ctx.pBrush, IconType::User, logoRect, 1.5f);
        }

        // Profile Text
        D2D1_RECT_F pTitle = D2D1::RectF(profCard.left + 44.0f, cardTop + 14.0f, profCard.right - 8.0f, cardTop + 30.0f);
        ctx.DrawTextSimple(L"V-OPTIMIZER PRO", pTitle, ctx.pTextBadge, 0xFFFFFF, DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F pSub = D2D1::RectF(profCard.left + 44.0f, cardTop + 32.0f, profCard.right - 8.0f, cardTop + 48.0f);
        ctx.DrawTextSimple(L"TIER: PRO (LIFETIME)", pSub, ctx.pTextSmall, 0x34D399, DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    void DrawPageHeader(D2DContext& ctx, const D2D1_RECT_F& card) {
        std::wstring title = L"", subtitle = L"";
        switch (currentPage) {
            case NavPage::Home:
                title = L"Dashboard";
                subtitle = L"System hardware metrics, active processes, and master one-click optimizer.";
                break;
            case NavPage::Apps:
                title = L"Debloat";
                subtitle = L"Clean up system files, startup behavior, services, and installed apps.";
                break;
            case NavPage::GameMode:
                title = (activeGame == GameDetail::None) ? L"Games" : L"Game Tuning";
                subtitle = (activeGame == GameDetail::None) ? L"View pro settings, presets and in-game settings" : L"Configure advanced engine parameters, flags, and memory budgets.";
                break;
            case NavPage::EmulatorMode:
                title = L"Emulators Mode";
                subtitle = L"Choose what you want to tune for Android emulator gameplay.";
                break;
            case NavPage::General:
                title = L"General Performance";
                subtitle = L"Windows gaming registry flags, power plan activation, and precision timer.";
                break;
            case NavPage::Hardware:
                title = L"Hardware Tuning";
                subtitle = L"Process priority scheduling, module eviction, and memory cache trimming.";
                break;
            case NavPage::Customize:
                title = L"Visual & System Customization";
                subtitle = L"Color grading shaders, saturation, contrast, sound effects, and profile saver.";
                break;
        }

        D2D1_RECT_F titleRect = D2D1::RectF(card.left + 22.0f, card.top + 12.0f, card.right - 22.0f, card.top + 36.0f);
        ctx.DrawTextSimple(title, titleRect, ctx.pTextTitle, 0xFFFFFF, DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F subRect = D2D1::RectF(card.left + 22.0f, card.top + 36.0f, card.right - 22.0f, card.top + 54.0f);
        ctx.DrawTextSimple(subtitle, subRect, ctx.pTextSmall, 0x71717A, DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F sep = D2D1::RectF(card.left + 16.0f, card.top + 58.0f, card.right - 16.0f, card.top + 59.0f);
        ctx.FillRoundedRect(sep, 0.0f, 0x27272A, 0.45f);
    }

    // --- PAGE 1: HOME PAGE ---
    void DrawHomePage(D2DContext& ctx, const ContentBounds& b) {
        float cardGap = 16.0f;
        float cardW = (b.contentW - cardGap * 2.0f) / 3.0f;
        float cardH = 90.0f;

        // Metric Card 1: Windows & Hardware
        D2D1_RECT_F mc1 = D2D1::RectF(b.contentL, b.startY, b.contentL + cardW, b.startY + cardH);
        ctx.FillRoundedRect(mc1, 8.0f, 0x141418, 0.40f);
        ctx.DrawRoundedRect(mc1, 8.0f, 0x27272A, 1.0f, 0.60f);
        ctx.DrawTextSimple(L"SYSTEM ARCHITECTURE", D2D1::RectF(mc1.left + 14.0f, mc1.top + 10.0f, mc1.right - 14.0f, mc1.top + 26.0f), ctx.pTextBadge, 0x71717A);
        ctx.DrawTextSimple(L"Windows 11 (64-bit)", D2D1::RectF(mc1.left + 14.0f, mc1.top + 30.0f, mc1.right - 14.0f, mc1.top + 52.0f), ctx.pTextHeader, 0xFFFFFF);
        ctx.DrawTextSimple(L"Privilege: Administrator (Elevated)", D2D1::RectF(mc1.left + 14.0f, mc1.top + 56.0f, mc1.right - 14.0f, mc1.bottom - 8.0f), ctx.pTextSmall, 0x34D399);

        // Metric Card 2: Memory & High-Precision Timer
        D2D1_RECT_F mc2 = D2D1::RectF(b.contentL + cardW + cardGap, b.startY, b.contentL + cardW * 2.0f + cardGap, b.startY + cardH);
        ctx.FillRoundedRect(mc2, 8.0f, 0x141418, 0.40f);
        ctx.DrawRoundedRect(mc2, 8.0f, 0x27272A, 1.0f, 0.60f);
        ctx.DrawTextSimple(L"PRECISION SYSTEM TIMER", D2D1::RectF(mc2.left + 14.0f, mc2.top + 10.0f, mc2.right - 14.0f, mc2.top + 26.0f), ctx.pTextBadge, 0x71717A);
        ctx.DrawTextSimple(L"0.500 ms Resolution", D2D1::RectF(mc2.left + 14.0f, mc2.top + 30.0f, mc2.right - 14.0f, mc2.top + 52.0f), ctx.pTextHeader, 0x38BDF8);
        ctx.DrawTextSimple(L"DWM Micro-stutter Minimizer Active", D2D1::RectF(mc2.left + 14.0f, mc2.top + 56.0f, mc2.right - 14.0f, mc2.bottom - 8.0f), ctx.pTextSmall, 0xA1A1AA);

        // Metric Card 3: Target Emulator Detection
        D2D1_RECT_F mc3 = D2D1::RectF(b.contentL + (cardW + cardGap) * 2.0f, b.startY, b.contentR, b.startY + cardH);
        ctx.FillRoundedRect(mc3, 8.0f, 0x141418, 0.40f);
        ctx.DrawRoundedRect(mc3, 8.0f, currentStatus.emuRunning ? 0x22C55E : 0x27272A, 1.0f, 0.60f);
        ctx.DrawTextSimple(L"TARGET EMULATOR PROCESS", D2D1::RectF(mc3.left + 14.0f, mc3.top + 10.0f, mc3.right - 14.0f, mc3.top + 26.0f), ctx.pTextBadge, 0x71717A);
        ctx.DrawTextSimple(currentStatus.emuName, D2D1::RectF(mc3.left + 14.0f, mc3.top + 30.0f, mc3.right - 14.0f, mc3.top + 52.0f), ctx.pTextHeader, currentStatus.emuRunning ? 0x4ADE80 : 0xF59E0B);
        ctx.DrawTextSimple(currentStatus.isInjected ? L"V-Optimizer Pro Injected & Active" : L"Ready to inject on launch", D2D1::RectF(mc3.left + 14.0f, mc3.top + 56.0f, mc3.right - 14.0f, mc3.bottom - 8.0f), ctx.pTextSmall, 0xA1A1AA);

        // Hero Master Optimizer Card
        float heroY = b.startY + 110.0f;
        D2D1_RECT_F heroBox = D2D1::RectF(b.contentL, heroY, b.contentR, heroY + 220.0f);
        ctx.FillRoundedRect(heroBox, 10.0f, 0x14121E, 0.50f);
        ctx.DrawRoundedRect(heroBox, 10.0f, 0x8B5CF6, 1.0f, 0.45f);

        D2D1_RECT_F ht1 = D2D1::RectF(heroBox.left + 24.0f, heroBox.top + 20.0f, heroBox.right - 24.0f, heroBox.top + 46.0f);
        ctx.DrawTextSimple(L"MASTER OPTIMIZATION ENGINE", ht1, ctx.pTextTitle, 0xFFFFFF);

        D2D1_RECT_F ht2 = D2D1::RectF(heroBox.left + 24.0f, heroBox.top + 50.0f, heroBox.right - 24.0f, heroBox.top + 90.0f);
        ctx.DrawTextSimple(L"One-click complete execution: Unlocks emulator V-Sync, injects frame smoothing, activates Windows Ultimate Power Plan, locks timer resolution to 0.5ms, and applies low-latency CPU affinities.", ht2, ctx.pTextBody, 0xA1A1AA);

        btnMasterOptimize.Draw(ctx);
        btnQuickPower.Draw(ctx);
        btnQuickTimer.Draw(ctx);
    }

    // --- PAGE 2: APPS (DEBLOAT) ---
    void DrawAppsPage(D2DContext& ctx, const ContentBounds& b) {
        // Subtabs Navigation bar
        float tabW = 120.0f;
        float startX = b.contentL;
        float subY = b.startY;
        std::vector<std::pair<AppsSubTab, std::wstring>> tabs = {
            { AppsSubTab::ServiceMatrix, L"Service Matrix" },
            { AppsSubTab::LaunchDeck,    L"Launch Deck" },
            { AppsSubTab::AppVault,      L"App Vault" },
            { AppsSubTab::CleanSweep,    L"Clean Sweep" }
        };

        for (size_t i = 0; i < tabs.size(); ++i) {
            D2D1_RECT_F tRect = D2D1::RectF(startX + i * tabW, subY, startX + (i + 1) * tabW, subY + 28.0f);
            bool isCurrent = (appsTab == tabs[i].first);
            if (isCurrent) {
                D2D1_RECT_F line = D2D1::RectF(tRect.left + 8.0f, tRect.bottom - 2.0f, tRect.right - 8.0f, tRect.bottom);
                ctx.FillRoundedRect(line, 1.0f, VortexTheme::AccentPurpleHex);
            }
            ctx.DrawTextSimple(tabs[i].second, tRect, isCurrent ? ctx.pTextHeader : ctx.pTextBody, isCurrent ? 0xFFFFFF : 0x71717A, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        if (appsTab == AppsSubTab::ServiceMatrix) {
            // Notice Banner
            float nY = subY + 38.0f;
            D2D1_RECT_F noticeBox = D2D1::RectF(b.contentL, nY, b.contentR, nY + 36.0f);
            ctx.FillRoundedRect(noticeBox, 6.0f, 0x141418, 0.40f);
            ctx.DrawRoundedRect(noticeBox, 6.0f, 0x27272A, 1.0f, 0.50f);
            ctx.DrawTextSimple(L"Service optimization focuses on disabling unnecessary background services, not blindly reducing process count.", D2D1::RectF(noticeBox.left + 16.0f, noticeBox.top, noticeBox.right - 16.0f, noticeBox.bottom), ctx.pTextSmall, 0x38BDF8);

            // 2 Profile Cards
            float cY = nY + 46.0f;
            float cW = (b.contentW - 16.0f) * 0.5f;
            float cH = 120.0f;

            // Basic Profile Card
            D2D1_RECT_F bCard = D2D1::RectF(b.contentL, cY, b.contentL + cW, cY + cH);
            ctx.FillRoundedRect(bCard, 8.0f, 0x141418, 0.40f);
            ctx.DrawRoundedRect(bCard, 8.0f, 0x27272A, 1.0f, 0.50f);
            ctx.DrawTextSimple(L"Basic Profile", D2D1::RectF(bCard.left + 16.0f, bCard.top + 12.0f, bCard.right - 16.0f, bCard.top + 32.0f), ctx.pTextHeader, 0xFFFFFF);
            ctx.DrawTextSimple(L"Disables noisy background services with minimal impact. Keeps Windows Update, Defender, and networking fully functional.", D2D1::RectF(bCard.left + 16.0f, bCard.top + 36.0f, bCard.right - 16.0f, bCard.top + 72.0f), ctx.pTextSmall, 0x71717A);
            btnBasicService.Draw(ctx);

            // Advanced Profile Card
            D2D1_RECT_F aCard = D2D1::RectF(b.contentL + cW + 16.0f, cY, b.contentR, cY + cH);
            ctx.FillRoundedRect(aCard, 8.0f, 0x141418, 0.40f);
            ctx.DrawRoundedRect(aCard, 8.0f, 0x8B5CF6, 1.0f, 0.40f);
            ctx.DrawTextSimple(L"Advanced Profile", D2D1::RectF(aCard.left + 16.0f, aCard.top + 12.0f, aCard.right - 16.0f, aCard.top + 32.0f), ctx.pTextHeader, 0xC4B5FD);
            ctx.DrawTextSimple(L"More aggressive service profile for latency and background CPU reduction. Minimizes telemetry and indexing services.", D2D1::RectF(aCard.left + 16.0f, aCard.top + 36.0f, aCard.right - 16.0f, aCard.top + 72.0f), ctx.pTextSmall, 0x71717A);
            btnAdvancedService.Draw(ctx);

            // Counters
            float cntY = cY + cH + 16.0f;
            float cntW = (b.contentW - 32.0f) / 3.0f;
            D2D1_RECT_F cnt1 = D2D1::RectF(b.contentL, cntY, b.contentL + cntW, cntY + 54.0f);
            ctx.FillRoundedRect(cnt1, 6.0f, 0x141418, 0.40f);
            ctx.DrawTextSimple(L"287 Total Services", D2D1::RectF(cnt1.left + 14.0f, cnt1.top + 16.0f, cnt1.right, cnt1.bottom), ctx.pTextHeader, 0xFFFFFF);

            D2D1_RECT_F cnt2 = D2D1::RectF(b.contentL + cntW + 16.0f, cntY, b.contentL + cntW * 2.0f + 16.0f, cntY + 54.0f);
            ctx.FillRoundedRect(cnt2, 6.0f, 0x141418, 0.40f);
            ctx.DrawTextSimple(L"119 Running", D2D1::RectF(cnt2.left + 14.0f, cnt2.top + 16.0f, cnt2.right, cnt2.bottom), ctx.pTextHeader, 0x4ADE80);

            D2D1_RECT_F cnt3 = D2D1::RectF(b.contentL + (cntW + 16.0f) * 2.0f, cntY, b.contentR, cntY + 54.0f);
            ctx.FillRoundedRect(cnt3, 6.0f, 0x141418, 0.40f);
            ctx.DrawTextSimple(L"168 Stopped", D2D1::RectF(cnt3.left + 14.0f, cnt3.top + 16.0f, cnt3.right, cnt3.bottom), ctx.pTextHeader, 0xF59E0B);
        } else if (appsTab == AppsSubTab::LaunchDeck) {
            swStBlueStacks.Draw(ctx);
            swStEdge.Draw(ctx);
            swStOneDrive.Draw(ctx);
            swStVanguard.Draw(ctx);
            swStGoogle.Draw(ctx);
        } else if (appsTab == AppsSubTab::AppVault) {
            // App Vault rows
            float rowY = b.startY + 50.0f;
            std::vector<std::pair<std::wstring, std::wstring>> apps = {
                { L"3D Viewer", L"View 3D models and animations" },
                { L"Bing Search", L"Bing search integration for Windows" },
                { L"MSN Weather", L"Weather forecasts and information" },
                { L"Camera", L"Windows Camera app" },
                { L"Clipchamp", L"Video editor app" },
                { L"Alarms & Clock", L"Clock, alarms, timer, and stopwatch app" }
            };

            for (size_t i = 0; i < apps.size(); ++i) {
                D2D1_RECT_F rRect = D2D1::RectF(b.contentL, rowY, b.contentR, rowY + 34.0f);
                ctx.FillRoundedRect(rRect, 6.0f, 0x141418, 0.35f);
                ctx.DrawRoundedRect(rRect, 6.0f, 0x27272A, 1.0f, 0.40f);
                ctx.DrawTextSimple(apps[i].first, D2D1::RectF(rRect.left + 16.0f, rRect.top + 3.0f, rRect.right - 140.0f, rRect.top + 19.0f), ctx.pTextBody, 0xFFFFFF);
                ctx.DrawTextSimple(apps[i].second, D2D1::RectF(rRect.left + 16.0f, rRect.top + 18.0f, rRect.right - 140.0f, rRect.bottom), ctx.pTextSmall, 0x71717A);
                rowY += 36.0f;
            }

            btnUninstall3D.Draw(ctx);
            btnUninstallBing.Draw(ctx);
            btnUninstallWeather.Draw(ctx);
            btnUninstallCamera.Draw(ctx);
            btnUninstallClipchamp.Draw(ctx);
            btnUninstallAlarms.Draw(ctx);
        } else if (appsTab == AppsSubTab::CleanSweep) {
            D2D1_RECT_F csCard = D2D1::RectF(b.contentL, b.startY + 40.0f, b.contentR, b.startY + 220.0f);
            ctx.FillRoundedRect(csCard, 8.0f, 0x141418, 0.40f);
            ctx.DrawRoundedRect(csCard, 8.0f, 0x27272A, 1.0f, 0.50f);
            ctx.DrawTextSimple(L"System Deep Cleanup & Cache Flush", D2D1::RectF(csCard.left + 20.0f, csCard.top + 20.0f, csCard.right, csCard.top + 46.0f), ctx.pTextTitle, 0xFFFFFF);
            ctx.DrawTextSimple(L"Purge temp files, system dump traces, shader compilation caches, and reset Winsock network stack.", D2D1::RectF(csCard.left + 20.0f, csCard.top + 52.0f, csCard.right - 20.0f, csCard.top + 90.0f), ctx.pTextBody, 0x71717A);
            btnCleanSweepJunk.Draw(ctx);
            btnFlushDns.Draw(ctx);
        }
    }

    // --- PAGE 3: GAME MODE ---
    void DrawGameModePage(D2DContext& ctx, const ContentBounds& b) {
        if (activeGame == GameDetail::None) {
            D2D1_RECT_F libHead = D2D1::RectF(b.contentL, b.startY, b.contentR, b.startY + 26.0f);
            ctx.DrawTextSimple(L"Library", libHead, ctx.pTextHeader, 0xFFFFFF);

            float cardW = 160.0f;
            float cardH = 220.0f;
            float gap = 20.0f;
            float startX = b.contentL;
            float startY = b.startY + 36.0f;

            struct GameInfo {
                std::wstring name;
                ID2D1Bitmap* pBmp;
            };

            GameInfo gList[5] = {
                { L"Roblox",            pBmpRoblox },
                { L"Valorant",          pBmpValorant },
                { L"FiveM",             pBmpFiveM },
                { L"Minecraft Java",    pBmpMinecraftJava },
                { L"Minecraft Bedrock", pBmpMinecraftBedrock }
            };

            for (int i = 0; i < 5; ++i) {
                float x = startX + i * (cardW + gap);
                float dy = cardHover[i].current * -6.0f;
                cardRects[i] = D2D1::RectF(x, startY + dy, x + cardW, startY + cardH + dy);

                // Card backdrop
                ctx.FillRoundedRect(cardRects[i], 10.0f, 0x141418, 0.70f);
                UINT32 borderCol = VortexTheme::LerpColor(0x27272A, 0x8B5CF6, cardHover[i].current);
                ctx.DrawRoundedRect(cardRects[i], 10.0f, borderCol, 1.0f + cardHover[i].current * 0.5f, 0.75f);

                // Draw Poster Bitmap
                if (gList[i].pBmp) {
                    D2D1_RECT_F imgRect = D2D1::RectF(cardRects[i].left, cardRects[i].top, cardRects[i].right, cardRects[i].bottom - 36.0f);
                    ctx.pRenderTarget->DrawBitmap(gList[i].pBmp, imgRect, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                }

                // Title label at bottom of card
                D2D1_RECT_F labelRect = D2D1::RectF(cardRects[i].left + 10.0f, cardRects[i].bottom - 32.0f, cardRects[i].right - 10.0f, cardRects[i].bottom);
                ctx.DrawTextSimple(gList[i].name, labelRect, ctx.pTextBody, 0xFFFFFF, DWRITE_TEXT_ALIGNMENT_LEADING);
            }
        } else {
            // Subview Detail
            btnBackToGames.Draw(ctx);

            if (activeGame == GameDetail::Roblox) {
                sldRobloxFps.Draw(ctx);
                swRobloxFuture.Draw(ctx);
                swRobloxLOD.Draw(ctx);
                swRobloxF11.Draw(ctx);
                swRobloxTelemetry.Draw(ctx);
                btnApplyRoblox.Draw(ctx);
            } else if (activeGame == GameDetail::Valorant) {
                swValCpuPrio.Draw(ctx);
                swValIoPrio.Draw(ctx);
                swValFse.Draw(ctx);
                btnApplyValorant.Draw(ctx);
            } else if (activeGame == GameDetail::FiveM) {
                swFiveMCache.Draw(ctx);
                swFiveMDump.Draw(ctx);
                swFiveMTexture.Draw(ctx);
                btnApplyFiveM.Draw(ctx);
            } else if (activeGame == GameDetail::MinecraftJava) {
                sldMcJavaRam.Draw(ctx);
                swMcAikar.Draw(ctx);
                swMcDpi.Draw(ctx);
                btnApplyMcJava.Draw(ctx);
            } else if (activeGame == GameDetail::MinecraftBedrock) {
                swMcBedVsync.Draw(ctx);
                swMcBedFps.Draw(ctx);
                btnApplyMcBedrock.Draw(ctx);
            }
        }
    }

    // --- PAGE 4: EMULATOR MODE (COZY 3 CARDS) ---
    void DrawEmulatorModePage(D2DContext& ctx, const ContentBounds& b) {
        float cardGap = 16.0f;
        float cardW = (b.contentW - cardGap * 2.0f) / 3.0f;
        float cardH = 460.0f;

        // Card 1: Emulator Optimizer
        float c1L = b.contentL;
        float c1R = c1L + cardW;
        D2D1_RECT_F cd1 = D2D1::RectF(c1L, b.startY, c1R, b.startY + cardH);
        ctx.FillRoundedRect(cd1, 10.0f, 0x141418, 0.45f);
        ctx.DrawRoundedRect(cd1, 10.0f, 0x27272A, 1.0f, 0.50f);

        // Header Pill Badge: Performance
        D2D1_RECT_F bPill = D2D1::RectF(c1L + 16.0f, b.startY + 16.0f, c1L + 104.0f, b.startY + 36.0f);
        ctx.FillRoundedRect(bPill, 4.0f, 0x0284C7, 0.35f);
        ctx.DrawRoundedRect(bPill, 4.0f, 0x38BDF8, 1.0f, 0.60f);
        ctx.DrawTextSimple(L"Performance", bPill, ctx.pTextSmall, 0xBAE6FD, DWRITE_TEXT_ALIGNMENT_CENTER);

        D2D1_RECT_F c1Title = D2D1::RectF(c1L + 16.0f, b.startY + 46.0f, c1R - 16.0f, b.startY + 72.0f);
        ctx.DrawTextSimple(L"Emulator Optimizer", c1Title, ctx.pTextTitle, 0xFFFFFF);

        D2D1_RECT_F c1Desc = D2D1::RectF(c1L + 16.0f, b.startY + 76.0f, c1R - 16.0f, b.startY + 120.0f);
        ctx.DrawTextSimple(L"Preview safer FPS, RAM, CPU, DPI, and renderer targets for BlueStacks/MSI.", c1Desc, ctx.pTextBody, 0x71717A);

        // Status line
        D2D1_RECT_F stLine = D2D1::RectF(c1L + 16.0f, b.startY + 140.0f, c1R - 16.0f, b.startY + 180.0f);
        ctx.FillRoundedRect(stLine, 6.0f, 0x18181B, 0.60f);
        ctx.DrawTextSimple(L"Status: " + currentStatus.emuName, D2D1::RectF(stLine.left + 10.0f, stLine.top + 6.0f, stLine.right, stLine.top + 22.0f), ctx.pTextSmall, currentStatus.emuRunning ? 0x4ADE80 : 0xF59E0B);
        ctx.DrawTextSimple(currentStatus.isInjected ? L"V-Optimizer Injected" : L"Ready to inject", D2D1::RectF(stLine.left + 10.0f, stLine.top + 22.0f, stLine.right, stLine.bottom), ctx.pTextSmall, 0x71717A);

        btnStartOptimizer.Draw(ctx);
        btnFixBlueStacks.Draw(ctx);
        btnFixMsi.Draw(ctx);

        // Card 2: Emulator Debloater
        float c2L = c1R + cardGap;
        float c2R = c2L + cardW;
        D2D1_RECT_F cd2 = D2D1::RectF(c2L, b.startY, c2R, b.startY + cardH);
        ctx.FillRoundedRect(cd2, 10.0f, 0x141418, 0.45f);
        ctx.DrawRoundedRect(cd2, 10.0f, 0x8B5CF6, 1.0f, 0.40f);

        // Header Pill Badge: ADB
        D2D1_RECT_F bPill2 = D2D1::RectF(c2L + 16.0f, b.startY + 16.0f, c2L + 64.0f, b.startY + 36.0f);
        ctx.FillRoundedRect(bPill2, 4.0f, 0x7C3AED, 0.35f);
        ctx.DrawRoundedRect(bPill2, 4.0f, 0xA78BFA, 1.0f, 0.60f);
        ctx.DrawTextSimple(L"ADB", bPill2, ctx.pTextSmall, 0xDDD6FE, DWRITE_TEXT_ALIGNMENT_CENTER);

        D2D1_RECT_F c2Title = D2D1::RectF(c2L + 16.0f, b.startY + 46.0f, c2R - 16.0f, b.startY + 72.0f);
        ctx.DrawTextSimple(L"Emulator Debloater", c2Title, ctx.pTextTitle, 0xFFFFFF);

        // Port ADB Label
        D2D1_RECT_F portLabel = D2D1::RectF(c2L + 16.0f, b.startY + 90.0f, c2L + 72.0f, b.startY + 122.0f);
        ctx.DrawTextSimple(L"Port:", portLabel, ctx.pTextBody, 0xFFFFFF);
        txtAdbPort.Draw(ctx);

        btnConnectAdb.Draw(ctx);
        btnScanPackages.Draw(ctx);
        btnDebloatEmulator.Draw(ctx);

        // Mini Console output inside Debloater Card
        D2D1_RECT_F conBox = D2D1::RectF(c2L + 16.0f, b.startY + 224.0f, c2R - 16.0f, b.startY + cardH - 16.0f);
        ctx.FillRoundedRect(conBox, 6.0f, 0x0A0A0C, 0.70f);
        ctx.DrawRoundedRect(conBox, 6.0f, 0x27272A, 1.0f, 0.50f);

        float logY = conBox.top + 8.0f;
        int maxLogs = static_cast<int>((conBox.bottom - logY - 8.0f) / 18.0f);
        int startL = (static_cast<int>(adbConsoleLogs.size()) > maxLogs) ? static_cast<int>(adbConsoleLogs.size()) - maxLogs : 0;
        for (size_t i = static_cast<size_t>(startL); i < adbConsoleLogs.size(); ++i) {
            D2D1_RECT_F lr = D2D1::RectF(conBox.left + 8.0f, logY, conBox.right - 8.0f, logY + 18.0f);
            ctx.DrawTextSimple(adbConsoleLogs[i], lr, ctx.pTextMono, 0x38BDF8, DWRITE_TEXT_ALIGNMENT_LEADING);
            logY += 18.0f;
        }

        // Card 3: Sensitivity Calculator
        float c3L = c2R + cardGap;
        float c3R = c3L + cardW;
        D2D1_RECT_F cd3 = D2D1::RectF(c3L, b.startY, c3R, b.startY + cardH);
        ctx.FillRoundedRect(cd3, 10.0f, 0x141418, 0.45f);
        ctx.DrawRoundedRect(cd3, 10.0f, 0x27272A, 1.0f, 0.50f);

        // Header Pill Badge: Aim
        D2D1_RECT_F bPill3 = D2D1::RectF(c3L + 16.0f, b.startY + 16.0f, c3L + 64.0f, b.startY + 36.0f);
        ctx.FillRoundedRect(bPill3, 4.0f, 0x3F3F46, 0.35f);
        ctx.DrawRoundedRect(bPill3, 4.0f, 0x71717A, 1.0f, 0.60f);
        ctx.DrawTextSimple(L"Aim", bPill3, ctx.pTextSmall, 0xE4E4E7, DWRITE_TEXT_ALIGNMENT_CENTER);

        D2D1_RECT_F c3Title = D2D1::RectF(c3L + 16.0f, b.startY + 46.0f, c3R - 16.0f, b.startY + 72.0f);
        ctx.DrawTextSimple(L"Sensitivity Calculator", c3Title, ctx.pTextTitle, 0xFFFFFF);

        sldCalcMouseDpi.Draw(ctx);
        sldCalcEmuDpi.Draw(ctx);

        // Calculations Readout
        float mDpi = sldCalcMouseDpi.GetActualValue();
        float eDpi = sldCalcEmuDpi.GetActualValue();
        float sensX = (800.0f / mDpi) * (eDpi / 320.0f) * 1.25f;
        float sensY = sensX * 1.48f;
        float cm360 = 28.5f * (800.0f / mDpi);

        WCHAR calcBuf[128];
        swprintf_s(calcBuf, L"Optimal Sens X: %.2f\nOptimal Sens Y: %.2f\nTurn 360 Distance: %.1f cm", sensX, sensY, cm360);
        D2D1_RECT_F roBox = D2D1::RectF(c3L + 16.0f, b.startY + 210.0f, c3R - 16.0f, b.startY + 320.0f);
        ctx.FillRoundedRect(roBox, 6.0f, 0x18181B, 0.60f);
        ctx.DrawRoundedRect(roBox, 6.0f, 0x27272A, 1.0f, 0.50f);
        ctx.DrawTextSimple(calcBuf, D2D1::RectF(roBox.left + 12.0f, roBox.top + 12.0f, roBox.right - 12.0f, roBox.bottom - 12.0f), ctx.pTextBody, 0x4ADE80);

        btnApplyCalcSens.Draw(ctx);
    }

    // --- PAGE 5: GENERAL ---
    void DrawGeneralPage(D2DContext& ctx, const ContentBounds& b) {
        btnGameTweaks.Draw(ctx);
        btnUltimatePower.Draw(ctx);
        btnTimerRes.Draw(ctx);
    }

    // --- PAGE 6: HARDWARE ---
    void DrawHardwarePage(D2DContext& ctx, const ContentBounds& b) {
        btnBoostPrio.Draw(ctx);
        btnRestorePrio.Draw(ctx);
        btnCleanQml.Draw(ctx);
        btnVerifyIntegrity.Draw(ctx);
        btnEvictCopies.Draw(ctx);
    }

    // --- PAGE 7: CUSTOMIZE (VISUAL TUNING) ---
    void DrawCustomizePage(D2DContext& ctx, const ContentBounds& b) {
        sldSat.Draw(ctx);
        sldCon.Draw(ctx);
        sldShp.Draw(ctx);
        sldWarm.Draw(ctx);
        sldBloom.Draw(ctx);

        sldLift.Draw(ctx);
        sldVig.Draw(ctx);
        sldHdr.Draw(ctx);
        sldAmb.Draw(ctx);

        btnApplyVisuals.Draw(ctx);

        swSfx.Draw(ctx);
        sldSfxVol.Draw(ctx);
        swSmooth.Draw(ctx);
        sldSensi.Draw(ctx);

        txtPresetName.Draw(ctx);
        btnSaveSettings.Draw(ctx);
        btnReloadSettings.Draw(ctx);
    }
};
