# WVNDER - ACNA Audio build helper
# Usage:
#   .\scripts\build.ps1
#   .\scripts\build.ps1 -Clean
#   .\scripts\build.ps1 -Config Debug

[CmdletBinding()]
param(
    [switch]$Clean,
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$BuildDir = "plugin\build"
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$buildPath = Join-Path $root $BuildDir

function Find-CMake {
    $onPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vsPath = & $vswhere -latest -products * -property installationPath
        if ($vsPath) {
            $bundled = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            if (Test-Path $bundled) { return $bundled }
        }
    }

    throw "cmake.exe not found. Install CMake or the Visual Studio C++ workload."
}

$cmake = Find-CMake

if ($Clean -and (Test-Path $buildPath)) {
    Write-Host "Removing $buildPath"
    Remove-Item $buildPath -Recurse -Force
}

Write-Host "Configuring WVNDER ($Config)..." -ForegroundColor Cyan
& $cmake -S (Join-Path $root "plugin") -B $buildPath -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

Write-Host "Building WVNDER..." -ForegroundColor Cyan
& $cmake --build $buildPath --config $Config --target WVNDER_VST3 WVNDER_Standalone --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

$release = Join-Path $buildPath "WVNDER_artefacts\$Config"
Write-Host ""
Write-Host "VST3:       $release\VST3\WVNDER.vst3"
Write-Host "Standalone: $release\Standalone\WVNDER.exe"
