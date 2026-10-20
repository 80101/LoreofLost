param(
    [switch]$Test,
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release'
)
$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$installation = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual Studio 2022 C++ tools are required.' }
$msbuild = Join-Path $installation 'MSBuild\Current\Bin\MSBuild.exe'
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
$project = Join-Path $PSScriptRoot 'SpacingPrototype.vcxproj'
# Initialize the matching compiler DLL search path before MSBuild as well as cl.
& $env:ComSpec /d /c "`"$vcvars`" >nul && `"$msbuild`" `"$project`" /m /nologo /p:Configuration=$Configuration /p:Platform=x64 /v:minimal"
if ($LASTEXITCODE -ne 0) { throw 'Prototype build failed.' }
if ($Test) {
    $testOutput = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\x64\SpacingPrototype\Tests'))
    New-Item -ItemType Directory -Force -Path $testOutput | Out-Null
    $source = Join-Path $PSScriptRoot 'SimulationTests.cpp'
    Push-Location $testOutput
    try {
        # Only compiler initialization and compilation run in cmd. No filesystem mutations cross shells.
        & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /EHsc /utf-8 /W4 `"$source`" /Fe:SimulationTests.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Simulation test compilation failed.' }
        & (Join-Path $testOutput 'SimulationTests.exe')
        if ($LASTEXITCODE -ne 0) { throw 'Simulation tests failed.' }
    } finally { Pop-Location }
}
Write-Host "Built: $([IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\x64\SpacingPrototype\$Configuration\SpacingPrototype.exe")))"
