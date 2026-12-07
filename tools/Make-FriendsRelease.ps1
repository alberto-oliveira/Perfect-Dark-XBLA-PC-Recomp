# Makes the friends release: the private ZIP of the modded build to send to friends
# (docs/friends-release.md). Run it through "Make Friends Release.bat".
#
#   1. builds the game (tools\Build-AndTest.ps1 -NoRun: configure/codegen only when needed;
#      it also refreshes the test copies, which does no harm)
#   2. runs tools\Make-Release.ps1 inside the compiler's environment (vcvars64), since the
#      launcher is compiled there too; it packs the mod pack (packaging\modpack.txt)
#   3. copies the ZIP to the share folder (F:\share), where the friends' copies are kept
#
# The result: out\release\Perfect-Dark-Mods-v<VERSION>.zip, and its copy in F:\share.
# PRIVATE: never upload it (the mod pack is made from the game's own models).
[CmdletBinding()]
param(
    # Passed on to Make-Release.ps1 (leaves the custom gun models out).
    [switch]$NoModPack,
    # Where the finished ZIP is copied; an empty value skips the copy.
    [string]$ShareDir = 'F:\share'
)

$ErrorActionPreference = 'Stop'
$vcvars = 'F:\Workspace\VisualStudio\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath $vcvars)) { throw "vcvars64.bat not found at $vcvars" }

Write-Host '> build the game'
& (Join-Path $PSScriptRoot 'Build-AndTest.ps1') -NoRun

Write-Host ''
Write-Host '> package the release'
$makeRelease = Join-Path $PSScriptRoot 'Make-Release.ps1'
$extra = if ($NoModPack) { ' -NoModPack' } else { '' }
& cmd.exe /c "call `"$vcvars`" >nul 2>nul && powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$makeRelease`"$extra"
if ($LASTEXITCODE -ne 0) { throw "Make-Release failed (exit code $LASTEXITCODE)." }

if ($ShareDir) {
    $version = ([System.IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\VERSION'))).Trim()
    $zip = Join-Path $PSScriptRoot "..\out\release\Perfect-Dark-Mods-v$version.zip"
    New-Item -ItemType Directory -Path $ShareDir -Force | Out-Null
    Copy-Item -LiteralPath $zip -Destination $ShareDir -Force
    Write-Host "Copied to $(Join-Path $ShareDir (Split-Path -Leaf $zip))"
}
