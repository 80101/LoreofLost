@echo off
setlocal
cd /d "%~dp0"
if not exist "x64\SpacingPrototype\Release\SpacingPrototype.exe" (
  powershell -NoProfile -ExecutionPolicy Bypass -File "prototype\build.ps1"
  if errorlevel 1 (
    echo Build failed.
    pause
    exit /b 1
  )
)
start "" "x64\SpacingPrototype\Release\SpacingPrototype.exe"
