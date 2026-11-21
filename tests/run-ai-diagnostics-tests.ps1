<# @brief （概要）判断候補の単体テストだけをビルド・実行する。ゲーム本体は起動しない。 #>
$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$installation = & $vswhere -latest -version '[17.0,18.0)' -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual Studio 2022 C++ tools are required.' }
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force bld/ai-diagnostics | Out-Null
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT /Iexternal\directxtk\include /Iexternal\assimp\5.2.5\include tests\AiDecisionDiagnosticsTests.cpp tests\AiPersonalitySelectorTests.cpp tests\AiLegacyUtilityTests.cpp gameplay\ai\evaluation\AiDecisionDiagnostics.cpp gameplay\ai\evaluation\AiSituationEvaluator.cpp gameplay\ai\evaluation\AiCandidateController.cpp gameplay\ai\evaluation\AiPersonalitySelector.cpp gameplay\ai\AiUtility.cpp gameplay\ai\AiTacticalEvaluator.cpp gameplay\ai\AiStateMachine.cpp /Fobld\ai-diagnostics\ /Febld\ai-diagnostics\diagnostics-tests.exe /link /LIBPATH:external\directxtk\lib\x64\Release DirectXTK.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Diagnostic tests did not compile.' }
    & .\bld\ai-diagnostics\diagnostics-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Diagnostic tests failed.' }
} finally { Pop-Location }
