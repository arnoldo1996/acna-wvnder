# WVNDER - ACNA Audio installer + portable package
#
# Usage:
#   .\scripts\package.ps1
#   .\scripts\package.ps1 -SkipBuild
#   .\scripts\package.ps1 -ZipOnly
#   .\scripts\package.ps1 -InstallInnoSetup

[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [switch]$ZipOnly,
    [switch]$InstallInnoSetup,
    [string]$Version = "1.0.0"
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$releaseDir = Join-Path $root "plugin\build\WVNDER_artefacts\Release"
$vst3Dir = Join-Path $releaseDir "VST3\WVNDER.vst3"
$standaloneExe = Join-Path $releaseDir "Standalone\WVNDER.exe"
$distDir = Join-Path $root "plugin\dist"
$issFile = Join-Path $root "plugin\installer\WVNDER.iss"

function Find-Iscc {
    $onPath = Get-Command iscc -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }

    $candidates = @(
        (Join-Path ${env:LOCALAPPDATA} "Programs\Inno Setup 6\ISCC.exe"),
        (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
        (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe")
    )

    foreach ($candidate in $candidates) {
        if (Test-Path $candidate) { return $candidate }
    }

    return $null
}

function New-PortableZip {
    $stage = Join-Path $distDir "WVNDER-$Version-portable"

    if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
    New-Item -ItemType Directory -Path (Join-Path $stage "VST3") -Force | Out-Null

    Copy-Item $vst3Dir (Join-Path $stage "VST3\WVNDER.vst3") -Recurse -Force
    Copy-Item $standaloneExe (Join-Path $stage "WVNDER.exe") -Force
    Copy-Item (Join-Path $root "README.md") $stage -Force

    @"
WVNDER $Version - portable package - ACNA Audio

1. Copy the folder  VST3\WVNDER.vst3  to:
   C:\Program Files\Common Files\VST3\WVNDER.vst3

2. Run WVNDER.exe for the standalone application.

User presets are stored in:
   Documents\ACNA Audio\WVNDER\Presets

No registry entries, no uninstaller.
"@ | Set-Content (Join-Path $stage "INSTALL.txt") -Encoding ASCII

    $zip = Join-Path $distDir "WVNDER-$Version-portable.zip"
    if (Test-Path $zip) { Remove-Item $zip -Force }

    Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip -CompressionLevel Optimal
    Remove-Item $stage -Recurse -Force
    return $zip
}

if (-not $SkipBuild) {
    & (Join-Path $PSScriptRoot "build.ps1")
}

if (-not (Test-Path $vst3Dir)) {
    throw "VST3 bundle not found at $vst3Dir. Run the Release build first."
}

if (-not (Test-Path $standaloneExe)) {
    throw "Standalone executable not found at $standaloneExe. Run the Release build first."
}

New-Item -ItemType Directory -Path $distDir -Force | Out-Null

$iscc = if ($ZipOnly) { $null } else { Find-Iscc }

if (-not $iscc -and $InstallInnoSetup -and -not $ZipOnly) {
    $winget = Get-Command winget -ErrorAction SilentlyContinue
    if ($winget) {
        Write-Host "Installing Inno Setup via winget..." -ForegroundColor Cyan
        & winget install --id JRSoftware.InnoSetup -e --silent `
            --accept-package-agreements --accept-source-agreements
        $iscc = Find-Iscc
    }
    else {
        Write-Warning "winget is not available. Install Inno Setup manually."
    }
}

if ($iscc) {
    Write-Host "Compiling installer with $iscc" -ForegroundColor Cyan
    & $iscc "/Qp" $issFile
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed with exit code $LASTEXITCODE" }
    Write-Host "Installer: $(Join-Path $distDir "WVNDER-Setup-$Version.exe")"
}
else {
    Write-Warning "Inno Setup not found; skipping .exe installer."
}

$zip = New-PortableZip
Write-Host "Portable:  $zip"
