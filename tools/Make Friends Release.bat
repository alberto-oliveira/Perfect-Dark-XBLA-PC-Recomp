@echo off
rem Builds the game and makes the private friends release ZIP (out\release\Perfect-Dark-Mods-v<VERSION>.zip).
rem See tools\Make-FriendsRelease.ps1 and docs\friends-release.md. -NoModPack leaves the gun models out.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Make-FriendsRelease.ps1" %*
pause
