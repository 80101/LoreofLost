param([ValidateSet('Debug','Release','Both')][string]$Configuration='Both')
$ErrorActionPreference='Stop'
$projectRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$installation=& $vswhere -latest -version '[17.0,18.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$installation) { throw 'Visual Studio 2022 C++ tools and Windows SDK are required.' }
$msbuild=Join-Path $installation 'MSBuild\Current\Bin\MSBuild.exe'
$configurations=if ($Configuration -eq 'Both') { @('Debug','Release') } else { @($Configuration) }
# @brief （概要）提出用ビルドの出力を通常開発用と分離し、PDB管理ツールへの依存を避ける。
# @details （詳細）Debugは最適化なし・調整UIあり。配布可能なReleaseライブラリと静的CRTを使う。
$oldCompiler=$env:_CL_
$oldLinker=$env:_LINK_
try {
    $env:_CL_='/Z7'
    $env:_LINK_='/DEBUG:NONE'
    foreach ($config in $configurations) {
        $buildRoot=Join-Path $projectRoot "bld\submission\$config"
        New-Item -ItemType Directory -Force $buildRoot | Out-Null
        & $msbuild (Join-Path $projectRoot 'LoreofLost.vcxproj') /t:Build "/p:Configuration=$config" /p:Platform=x64 /p:SubmissionBuild=true "/p:IntDir=$buildRoot\obj\" "/p:OutDir=$buildRoot\out\" /m /v:minimal /nologo
        if ($LASTEXITCODE -ne 0) { throw "$config build failed: $LASTEXITCODE" }
    }
} finally { $env:_CL_=$oldCompiler; $env:_LINK_=$oldLinker }
