@echo off
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Build.ps1" -Configuration Release
if errorlevel 1 (
  echo Build failed. See the messages above.
  pause
  exit /b 1
)
echo Built: x64\Release\LoreofLost.exe
pause
