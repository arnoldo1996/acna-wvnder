# WVNDER - copy the built VST3 into the shared VST3 folder.
# Run from an elevated PowerShell prompt.

param(
    [string]$Destination = "C:\Program Files\Common Files\VST3"
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root "plugin\build\WVNDER_artefacts\Release\VST3\WVNDER.vst3"
$target = Join-Path $Destination "WVNDER.vst3"

if (-not (Test-Path $source)) {
    throw "WVNDER.vst3 was not found at '$source'. Build the Release target first."
}

New-Item -ItemType Directory -Force -Path $Destination | Out-Null

if (Test-Path $target) { Remove-Item -Recurse -Force $target }
Copy-Item -Recurse -Force $source $Destination

Write-Host "Installed WVNDER.vst3"
Write-Host "  from: $source"
Write-Host "  to:   $target"
Write-Host ""
Write-Host "Rescan plugins in your DAW if it does not appear automatically."
