@echo off
setlocal
set "SCRIPT_DIR=%~dp0"
where powershell.exe >nul 2>nul
if errorlevel 1 (
  echo PowerShell is required to run Setup.ps1. 1>&2
  exit /b 1
)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%Setup.ps1" %*
exit /b %errorlevel%
