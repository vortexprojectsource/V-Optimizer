param(
    [string]$AssetsDir = "$PSScriptRoot\VortexOptimizer\Assets",
    [string]$OutPak    = "$PSScriptRoot\VortexOptimizer\vortex_assets.pak"
)

$ErrorActionPreference = 'Stop'
$basePath = (Resolve-Path $AssetsDir).Path
if (-not $basePath.EndsWith('\')) { $basePath += '\' }

$files = Get-ChildItem -Path $basePath -Recurse -File | Where-Object {
    $_.Extension -ne '.bak' -and $_.Name -ne 'installed_apps.json'
} | Sort-Object FullName

$ms = New-Object System.IO.MemoryStream
$bw = New-Object System.IO.BinaryWriter($ms, [System.Text.Encoding]::UTF8, $true)

$bw.Write([uint32]$files.Count)
foreach ($f in $files) {
    $rel = $f.FullName.Substring($basePath.Length).Replace('\', '/').ToLowerInvariant()
    $pathBytes = [System.Text.Encoding]::UTF8.GetBytes($rel)
    $dataBytes = [System.IO.File]::ReadAllBytes($f.FullName)
    $bw.Write([uint16]$pathBytes.Length)
    $bw.Write($pathBytes)
    $bw.Write([uint32]$dataBytes.Length)
    $bw.Write($dataBytes)
}
$bw.Flush()
$raw = $ms.ToArray()
$bw.Dispose()
$ms.Dispose()

Add-Type -TypeDefinition @"
using System;
public static class VpakCipher {
    public static void Transform(byte[] buf) {
        uint s = 0x9E3779B9u;
        for (int i = 0; i < buf.Length; i++) {
            s = (s * 1664525u + 1013904223u) ^ (uint)(i & 0xFF);
            byte k = (byte)(((s >> 16) ^ (s >> 8) ^ 0xA5u) & 0xFFu);
            buf[i] ^= k;
        }
    }
}
"@

[VpakCipher]::Transform($raw)
[System.IO.File]::WriteAllBytes($OutPak, $raw)
Write-Output "[PACK] Packed $($files.Count) assets ($([math]::Round($raw.Length / 1MB, 2)) MB encrypted) -> $OutPak"
