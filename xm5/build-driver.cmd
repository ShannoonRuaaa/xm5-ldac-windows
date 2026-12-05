@echo off
call "%~dp0..\tools\vsenv.cmd" || exit /b 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-driver.ps1"
exit /b %errorlevel%
