$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$installation = & $vswhere -latest -version '[17.0,18.0)' -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual Studio 2022 C++ tools are required.' }
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force bld/foundation | Out-Null
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT /Iexternal\directxtk\include /Iexternal\assimp\5.2.5\include tests\MatchCombatRulesTests.cpp system\collision.cpp /Fobld\foundation\ /Febld\foundation\combat-tests.exe /link /LIBPATH:external\directxtk\lib\x64\Release DirectXTK.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
    & .\bld\foundation\combat-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Combat tests failed.' }
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\RuntimePathsTests.cpp /Fobld\foundation\ /Febld\foundation\runtime-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Runtime path test compilation failed.' }
    & .\bld\foundation\runtime-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Runtime path tests failed.' }
} finally { Pop-Location }
