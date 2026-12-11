param(
    [switch]$SkipCompile
)
$ErrorActionPreference = "Stop"

$coreDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$projDir = Split-Path -Parent $coreDir
$vsyncDir = Join-Path $projDir "PayloadVsync"
$payloadDir = Join-Path $projDir "Payloads"
$outCoreDll = Join-Path $payloadDir "VortexEngine_x64.dll"
$outVsyncDll = Join-Path $payloadDir "VxVsync_x64.dll"
$payloadHeader = Join-Path $projDir "PayloadData.h"
$coreCpp = Join-Path $coreDir "DllMain.cpp"
$vsyncCpp = Join-Path $vsyncDir "DllMain.cpp"
$objDir = Join-Path $env:TEMP "VortexEngineObj"

if (-not $SkipCompile) {
    $vcvarsCandidates = @(
        "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat",
        "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    )
    $vcvars = $vcvarsCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $vcvars) { throw "Could not locate vcvars64.bat" }

    New-Item -ItemType Directory -Force -Path $objDir | Out-Null
    Push-Location $objDir
    try {
        cmd /c "`"$vcvars`" && cl.exe /nologo /std:c++17 /O2 /MT /W3 /EHsc /LD `"$coreCpp`" /Fe`"$outCoreDll`" /link /IMPLIB:VortexEngine_x64.lib && cl.exe /nologo /std:c++17 /O2 /MT /W3 /EHsc /LD `"$vsyncCpp`" user32.lib /Fe`"$outVsyncDll`" /link /IMPLIB:VxVsync_x64.lib"
        if ($LASTEXITCODE -ne 0) { throw "Payload compile failed ($LASTEXITCODE)" }
    } finally {
        Pop-Location
    }
}

if (-not (Test-Path $outCoreDll)) { throw "Missing compiled DLL: $outCoreDll" }
if (-not (Test-Path $outVsyncDll)) { throw "Missing compiled DLL: $outVsyncDll" }

python -c @"
import pathlib
core_bytes = pathlib.Path(r'$outCoreDll').read_bytes()
vsync_bytes = pathlib.Path(r'$outVsyncDll').read_bytes()
hdr_path = pathlib.Path(r'$payloadHeader')
orig = hdr_path.read_text(encoding='utf-8')
marker = '// g_PayloadOpt:'
idx = orig.find(marker)
if idx == -1:
    raise RuntimeError('Could not find g_PayloadOpt marker in PayloadData.h')
opt_tail = orig[idx:]

def fmt_array(comment, size_name, arr_name, data):
    out = [
        f'// {comment}: {len(data)} bytes\n',
        f'const unsigned int {size_name} = {len(data)};\n',
        f'const unsigned char {arr_name}[] = {{\n',
    ]
    for off in range(0, len(data), 16):
        chunk = data[off:off+16]
        out.append('    ' + ', '.join(f'0x{b:02x}' for b in chunk) + ',\n')
    out.append('};\n\n')
    return ''.join(out)

header = '#pragma once\n\n'
header += fmt_array('g_PayloadCore', 'g_PayloadCore_size', 'g_PayloadCore_data', core_bytes)
header += fmt_array('g_PayloadExclusive', 'g_PayloadExclusive_size', 'g_PayloadExclusive_data', vsync_bytes)
hdr_path.write_text(header + opt_tail, encoding='utf-8')
print(f'Updated PayloadData.h: g_PayloadCore={len(core_bytes)} bytes, g_PayloadExclusive={len(vsync_bytes)} bytes.')
"@
