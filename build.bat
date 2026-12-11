@echo off
setlocal

set "ROOT_DIR=%~dp0"
if "%ROOT_DIR:~-1%"=="\" set "ROOT_DIR=%ROOT_DIR:~0,-1%"

set "MODE=%~1"
if "%MODE%"=="" set "MODE=all"

if /I not "%MODE%"=="all" if /I not "%MODE%"=="release" if /I not "%MODE%"=="debug" if /I not "%MODE%"=="check" (
    echo [ERROR] Unknown mode "%MODE%".
    echo Usage: build.bat [all ^| release ^| debug ^| check]
    exit /b 1
)

echo ============================================================================
echo  V-Optimizer Pro - Build Environment Check ^& Builder
echo ============================================================================
echo.

:: ----------------------------------------------------------------------------
:: 1. Check PowerShell availability
:: ----------------------------------------------------------------------------
echo [1/5] Checking PowerShell...
where powershell.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] powershell.exe not found in PATH. PowerShell is required to pack UI assets.
    exit /b 1
)
echo       OK - PowerShell found.

:: ----------------------------------------------------------------------------
:: 2. Locate Visual Studio / Build Tools + C++ Workload
:: ----------------------------------------------------------------------------
echo [2/5] Checking Visual Studio ^& C++ Build Tools...
set "VS_INSTALL_DIR="
set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"

if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VS_INSTALL_DIR=%%I"
    )
)

if defined VS_INSTALL_DIR (
    if exist "%VS_INSTALL_DIR%\VC\Auxiliary\Build\vcvars64.bat" (
        set "VCVARS=%VS_INSTALL_DIR%\VC\Auxiliary\Build\vcvars64.bat"
    )
)

:: Fallback probing if vswhere did not resolve vcvars64.bat
if not defined VCVARS (
    for %%P in (
        "%ProgramFiles%\Microsoft Visual Studio\18\Community"
        "%ProgramFiles%\Microsoft Visual Studio\18\Professional"
        "%ProgramFiles%\Microsoft Visual Studio\18\Enterprise"
        "%ProgramFiles%\Microsoft Visual Studio\18\BuildTools"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Community"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Professional"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Community"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Professional"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Enterprise"
        "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\BuildTools"
    ) do (
        if not defined VCVARS (
            if exist "%%~P\VC\Auxiliary\Build\vcvars64.bat" (
                set "VS_INSTALL_DIR=%%~P"
                set "VCVARS=%%~P\VC\Auxiliary\Build\vcvars64.bat"
            )
        )
    )
)

if not defined VCVARS (
    echo [ERROR] Visual Studio C++ Build Tools ^(vcvars64.bat^) not found!
    if exist "%VSWHERE%" (
        set "VS_ANY="
        for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -property installationPath`) do (
            set "VS_ANY=%%I"
        )
        if defined VS_ANY (
            echo         Visual Studio was found at: "%VS_ANY%"
            echo         However, the "Desktop development with C++" workload is missing.
            echo         Open Visual Studio Installer -^> Modify -^> install "Desktop development with C++".
            exit /b 1
        )
    )
    echo         Please install Visual Studio 2022/2026 or Build Tools for Visual Studio
    echo         with the "Desktop development with C++" ^(MSVC x64 + Windows SDK^) workload:
    echo         https://visualstudio.microsoft.com/downloads/
    exit /b 1
)

echo       OK - Found Visual Studio at: "%VS_INSTALL_DIR%"

:: ----------------------------------------------------------------------------
:: 3. Initialize x64 MSVC Developer Environment and verify C++ / MSBuild / SDK
:: ----------------------------------------------------------------------------
echo [3/5] Initializing x64 C++ developer environment...
call "%VCVARS%" >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Failed to initialize "%VCVARS%".
    exit /b 1
)

where cl.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] C++ compiler ^(cl.exe^) not found after loading vcvars64.bat.
    echo         Ensure MSVC v14x x64/x86 build tools are installed in Visual Studio Installer.
    exit /b 1
)

where msbuild.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] MSBuild ^(msbuild.exe^) not found in PATH.
    exit /b 1
)

where rc.exe >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Windows SDK Resource Compiler ^(rc.exe^) not found.
    echo         Install a Windows 10/11 SDK component in Visual Studio Installer.
    exit /b 1
)

for /f "usebackq delims=" %%V in (`powershell -NoProfile -Command "(Get-Command cl.exe).FileVersionInfo.ProductVersion"`) do set "CL_VER=%%V"
for /f "usebackq delims=" %%M in (`msbuild -version -nologo`) do set "MSBUILD_VER=%%M"

set "WIN_SDK=%WindowsSDKVersion%"
if "%WIN_SDK:~-1%"=="\" set "WIN_SDK=%WIN_SDK:~0,-1%"
if "%WIN_SDK%"=="" set "WIN_SDK=10.0.26100.0"

:: Detect installed MSBuild PlatformToolset (supports VS 2026 v145, VS 2022 v143, VS 2019 v142)
set "TOOLSET="
for /f "usebackq delims=" %%T in (`powershell -NoProfile -Command "$vs = '%VS_INSTALL_DIR%'; $roots = @('v180','v170','v160','v150'); foreach ($r in $roots) { $p = Join-Path $vs ('MSBuild\Microsoft\VC\' + $r + '\Platforms\x64\PlatformToolsets'); if (Test-Path $p) { $found = Get-ChildItem $p -Directory | Select-Object -ExpandProperty Name | Sort-Object -Descending | Select-Object -First 1; if ($found) { $found; break } } }"`) do (
    set "TOOLSET=%%T"
)
if not defined TOOLSET (
    if "%VCToolsVersion:~0,3%"=="14.5" set "TOOLSET=v145"
    if "%VCToolsVersion:~0,3%"=="14.4" set "TOOLSET=v143"
    if "%VCToolsVersion:~0,3%"=="14.3" set "TOOLSET=v143"
    if "%VCToolsVersion:~0,3%"=="14.2" set "TOOLSET=v142"
)
if not defined TOOLSET set "TOOLSET=v143"

echo       OK - cl.exe      : %CL_VER% ^(VCTools %VCToolsVersion%^)
echo       OK - msbuild.exe : %MSBUILD_VER%
echo       OK - Toolset     : %TOOLSET%
echo       OK - Windows SDK : %WIN_SDK%

if /I "%MODE%"=="check" (
    echo.
    echo [SUCCESS] All required build tools, Visual Studio, C++ compiler, and Windows SDK are ready.
    exit /b 0
)

:: ----------------------------------------------------------------------------
:: 4. Pack UI Assets into vortex_assets.pak
:: ----------------------------------------------------------------------------
echo.
echo [4/5] Packing and encrypting UI assets into vortex_assets.pak...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT_DIR%\pack_assets.ps1"
if errorlevel 1 (
    echo [ERROR] Asset packing failed!
    exit /b 1
)

:: ----------------------------------------------------------------------------
:: 5. Build Solution
:: ----------------------------------------------------------------------------
echo.
echo [5/5] Building VortexOptimizer.sln ^(Mode: %MODE%, Platform: x64, Toolset: %TOOLSET%^) ...

if /I "%MODE%"=="debug" goto :BuildDebug

echo       -^> Building Release^|x64...
msbuild "%ROOT_DIR%\VortexOptimizer.sln" /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=%TOOLSET% /p:WindowsTargetPlatformVersion=%WIN_SDK% /t:Rebuild /m /v:minimal
if errorlevel 1 (
    echo [ERROR] Release x64 build failed!
    exit /b 1
)
if exist "%ROOT_DIR%\bin\x64\Release\Assets" rmdir /S /Q "%ROOT_DIR%\bin\x64\Release\Assets"
if /I "%MODE%"=="release" goto :BuildDone

:BuildDebug
echo       -^> Building Debug^|x64...
msbuild "%ROOT_DIR%\VortexOptimizer.sln" /p:Configuration=Debug /p:Platform=x64 /p:PlatformToolset=%TOOLSET% /p:WindowsTargetPlatformVersion=%WIN_SDK% /t:Rebuild /m /v:minimal
if errorlevel 1 (
    echo [ERROR] Debug x64 build failed!
    exit /b 1
)
xcopy /E /I /Y "%ROOT_DIR%\VortexOptimizer\Assets" "%ROOT_DIR%\bin\x64\Debug\Assets\" >nul

:BuildDone
echo.
echo ============================================================================
echo  [SUCCESS] Build completed cleanly!
if /I not "%MODE%"=="debug" (
    echo  Release EXE : "%ROOT_DIR%\bin\x64\Release\V-Optimizer Pro.exe"
)
if /I not "%MODE%"=="release" (
    echo  Debug EXE   : "%ROOT_DIR%\bin\x64\Debug\VortexOptimizer.exe"
)
echo ============================================================================
exit /b 0
