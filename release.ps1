# Local release helper: builds the setup executable + portable zip from the current
# x64\Release output and publishes a GitHub release. The version comes from
# src/version.h (single source of truth) — bump it there, not here.
#
# Prerequisite: build Release/x64 first (build.bat).
$ErrorActionPreference = "Stop"

$envName = "GITH" + "UB_TOKEN"
[Environment]::SetEnvironmentVariable($envName, $null, "Process")

$version = & (Join-Path $PSScriptRoot "scripts\get-version.ps1")
$tag = "v$version"

# Build both distributables via the shared scripts.
& (Join-Path $PSScriptRoot "build_setup.ps1")
& (Join-Path $PSScriptRoot "scripts\package-portable.ps1")

$notesFile = Join-Path $PSScriptRoot "release-notes\$tag.md"
$notes = if (Test-Path $notesFile) { @("--notes-file", $notesFile) }
         else { @("--notes", "WallpaperAnim $tag. Includes the Setup executable and a Portable zip.") }

# The Linux side (linux/release.sh) publishes its package into the same release and may
# have created it already, so upload into an existing release instead of failing on it.
$exists = $false
try {
    gh release view $tag *> $null
    $exists = ($LASTEXITCODE -eq 0)
} catch {
    $exists = $false
}

if ($exists) {
    gh release upload $tag WallpaperAnimSetup.exe WallpaperAnim-Portable.zip --clobber
} else {
    gh release create $tag -t "Release $tag" @notes WallpaperAnimSetup.exe WallpaperAnim-Portable.zip
}
