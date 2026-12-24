# Fails when x64\Release is not something a clean Windows machine can run.
# Shared by build_setup.ps1 and package-portable.ps1.
$ErrorActionPreference = "Stop"
$releaseDir = Join-Path $PSScriptRoot "..\x64\Release"

foreach ($file in @("WallpaperAnimWinUI.exe", "yt-dlp.exe", "assets\sample.mp4")) {
    if (-not (Test-Path (Join-Path $releaseDir $file))) {
        throw "x64\Release\$file is missing. Build Release/x64 first (yt-dlp.exe must be next to the project)."
    }
}

# The import table stores DLL names as plain ASCII. See the hybrid CRT note in the vcxproj.
$exe = (Resolve-Path (Join-Path $releaseDir "WallpaperAnimWinUI.exe")).Path
$text = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($exe))
foreach ($dll in @("VCRUNTIME140", "MSVCP140")) {
    if ($text.IndexOf("$dll.dll", [System.StringComparison]::OrdinalIgnoreCase) -ge 0) {
        throw "WallpaperAnimWinUI.exe depends on $dll.dll, which the package does not ship."
    }
}
Write-Host "Payload check passed."
