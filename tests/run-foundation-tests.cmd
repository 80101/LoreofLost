@echo off
setlocal
cd /d "%~dp0.."
if not defined VSCMD_VER call "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist bld\foundation mkdir bld\foundation
cl /nologo /std:c++20 /DNOMINMAX /EHsc /MTd /Iexternal\directxtk\include /Iexternal\assimp\5.2.5\include tests\MatchCombatRulesTests.cpp system\collision.cpp /Fobld\foundation\ /Febld\foundation\combat-tests.exe /link /LIBPATH:external\directxtk\lib\x64\Debug DirectXTK.lib
if errorlevel 1 exit /b 1
bld\foundation\combat-tests.exe
exit /b %errorlevel%
