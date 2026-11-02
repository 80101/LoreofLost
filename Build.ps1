param([ValidateSet('Debug','Release')][string]$Configuration = 'Release', [switch]$Rebuild)
$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Install Visual Studio 2022 with Desktop development with C++ and Windows SDK.' }
$installation = & $vswhere -latest -version '[17.0,18.0)' -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual Studio 2022 C++ tools were not found.' }
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
$msbuild = Join-Path $installation 'MSBuild\Current\Bin\MSBuild.exe'
$target = if ($Rebuild) { 'Rebuild' } else { 'Build' }
Push-Location $PSScriptRoot
try {
    & $env:ComSpec /d /c "`"$vcvars`" >nul && `"$msbuild`" LoreofLost.sln /t:$target /p:Configuration=$Configuration /p:Platform=x64 /m /v:minimal /nologo"
    if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)." }
} finally { Pop-Location }
