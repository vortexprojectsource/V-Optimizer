# V-Optimizer Pro

**V-Optimizer Pro** is a Windows x64 system optimizer, game tuner, and Android emulator booster built with native Win32 C++17, Microsoft Edge WebView2, and encrypted embedded UI assets (`vortex_assets.pak`), paired with a Vercel serverless HWID-locked license authentication server (`LicenseServer`).

---

## License Server & Account Registration

To register or manage user license accounts before logging into **V-Optimizer Pro**:

- **License Portal URL:** [`https://vxverifyauth.vercel.app`](https://vxverifyauth.vercel.app)
- **Admin Username:** `admin`
- **Admin Password:** `vortex2026`

> Sign in to the admin panel at `https://vxverifyauth.vercel.app` using the credentials above to create user accounts, bind/reset HWIDs, or manage active licenses. The desktop client authenticates against `https://vxverifyauth.vercel.app` and binds each license to the machine's `MachineGuid` HWID with an encrypted DPAPI local session cache.

---

## Features

- **Single-EXE Standalone Release:** UI assets (`HTML`/`CSS`/`JS`/icons) are encrypted into `vortex_assets.pak` and embedded alongside `WebView2Loader.dll` via `Resource.rc`, producing a standalone `V-Optimizer Pro.exe`.
- **System Audit & Live Telemetry:** Reads real-time Windows hardware/OS metrics (CPU, GPU/VRAM via DXGI, storage & TRIM status, battery/AC state, power schemes, active services, and startup apps).
- **Performance, Privacy & Power Tuning:**
  - Real Windows power plan switching & processor boost/ASPM configuration (`powrprof.lib`)
  - High-precision timer resolution (`NtSetTimerResolution`) & DNS flush
  - Service control, startup app toggling, and Windows Registry performance/privacy tweaks
  - System Restore Point creation before applying changes
- **Deep Clean Scanner:** Scans and cleans Windows temp, prefetch, crash dumps, browser/GPU shader caches, and Recycle Bin with real freed-byte reporting.
- **Apps Manager:** Scans installed Win32 and AppX packages (`scan_installed_apps`) and supports safe uninstallation.
- **Game Mode:** Game detection and tailored optimization profiles for **Roblox**, **Valorant**, **FiveM**, **Minecraft Java**, and **Minecraft Bedrock**.
- **Emulator Mode & V-Pro Engine:**
  - ADB connect/scan/debloat/tuning (`adb_connect`, `adb_tuning`, `adb_uninstall`, `adb_disable`)
  - Embedded x64 payload DLLs (`VortexEngine_x64.dll` & `VxVsync_x64.dll` in `PayloadData.h`) for DXGI / OpenGL / EGL swap-interval VSync uncap and post-processing shader controls
- **Cloud License & HWID Lock (`LicenseServer/`):** Zero-dependency Node.js/Vercel serverless backend with Upstash Redis / Vercel KV support and a web-based Admin Dashboard.

---

## Project Structure

```text
VortexOptimizerV1/
├── VortexOptimizer.sln              # Visual Studio Solution (x64 Debug / Release)
├── build.bat                        # Toolchain preflight checker & automated builder
├── pack_assets.ps1                  # Packs & encrypts UI assets -> vortex_assets.pak
├── README.md
├── VortexOptimizer/                 # Main C++17 Win32 + WebView2 application
│   ├── main.cpp                     # Application entry point & single-instance guard
│   ├── AppWindow.h                  # Native window host & WebView2 action bridge
│   ├── OptimizerEngine.h            # Power, timer, ADB, and payload engine
│   ├── SystemAudit.h                # Hardware, storage, services & installed-app audit
│   ├── RealtimeSystemQuery.h        # Live powercfg, registry & service queries
│   ├── CleanScanner.h               # Temp & shader cache scanner/cleaner
│   ├── LicenseAuth.h                # HTTPS license verification & DPAPI session store
│   ├── AntiCrack.h / skCrypter.h    # Runtime checks & compile-time string encryption
│   ├── WebViewHost.h / VpakLoader.h # WebView2 host & in-memory .pak resource loader
│   ├── PayloadCore/                 # VortexEngine_x64 payload DLL source & pack script
│   ├── PayloadVsync/                # VxVsync_x64 payload DLL source
│   ├── Payloads/                    # Prebuilt payload DLL binaries
│   ├── Assets/                      # WebView2 UI (index.html, app.js, style.css, icons)
│   └── Resource.rc                  # Embeds icon, vortex_assets.pak & WebView2Loader.dll
└── LicenseServer/                   # Vercel serverless auth API & admin dashboard
    ├── api/index.js
    ├── routes/ (verify.js, admin.js)
    ├── lib/ (db.js, licenseauth.js)
    ├── public/index.html
    └── vercel.json
```

---

## Build Instructions

### Prerequisites

- **OS:** Windows 10 / Windows 11 (x64)
- **IDE / Toolchain:** Visual Studio 2022 or Visual Studio 2026 (or Build Tools for Visual Studio) with:
  - **Desktop development with C++** (`Microsoft.VisualStudio.Component.VC.Tools.x86.x64`)
  - **Windows 10/11 SDK** (e.g. `10.0.26100.0`)
- **Runtime:** Microsoft Edge WebView2 Runtime (pre-installed on Windows 11 and modern Windows 10)

### Building with `build.bat`

`build.bat` automatically checks for PowerShell, Visual Studio / Build Tools, the C++ compiler (`cl.exe`), `msbuild.exe`, and the Windows SDK (`rc.exe`) before packing assets and compiling:

```bat
:: Check build tools & environment only (no compile)
build.bat check

:: Build Release x64 only (outputs bin\x64\Release\V-Optimizer Pro.exe)
build.bat release

:: Build Debug x64 only (outputs bin\x64\Debug\VortexOptimizer.exe)
build.bat debug

:: Build both Release and Debug x64
build.bat
```

Output binary for distribution:
- `bin\x64\Release\V-Optimizer Pro.exe` (Administrator elevation required via UAC manifest)

---

## Self-Hosting `LicenseServer` (Optional)

See [`LicenseServer/README.md`](LicenseServer/README.md) for instructions on deploying the license backend to Vercel with Upstash Redis / Vercel KV persistent storage and configuring `ADMIN_USER`, `ADMIN_PASS`, and `ADMIN_KEY`.
