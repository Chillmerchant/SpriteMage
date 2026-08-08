@echo off
REM Launch from repo root if dist is built, else from this folder (portable zip layout).
cd /d "%~dp0"
if exist "%~dp0dist\SpriteMage.exe" (
  cd /d "%~dp0dist"
  start "" "%~dp0dist\SpriteMage.exe"
  exit /b 0
)
if exist "%~dp0SpriteMage.exe" (
  start "" "%~dp0SpriteMage.exe"
  exit /b 0
)
echo SpriteMage.exe not found.
echo.
echo If you cloned the repo, run:  powershell -ExecutionPolicy Bypass -File build.ps1
echo Or download SpriteMage-Windows-Portable.zip from Releases and use Run-SpriteMage.bat inside it.
pause
exit /b 1
