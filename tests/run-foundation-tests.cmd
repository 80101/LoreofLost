@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0run-foundation-tests.ps1"
exit /b %errorlevel%
