param([string]$Destination = 'submission/staging')
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$destinationPath = [IO.Path]::GetFullPath((Join-Path $root $Destination))
if (-not $destinationPath.StartsWith($root + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { throw 'Staging must be inside the workspace.' }
if (Test-Path -LiteralPath $destinationPath) { throw 'Choose a new staging directory; existing packages are not overwritten.' }
$runtime = Join-Path $destinationPath 'LoreofLost-Play'
$source = Join-Path $destinationPath 'LoreofLost-Source'
New-Item -ItemType Directory -Force $runtime,$source | Out-Null
function Copy-Relative([string]$relative, [string]$target) {
    $from = Join-Path $root $relative
    $to = Join-Path $target $relative
    New-Item -ItemType Directory -Force (Split-Path $to -Parent) | Out-Null
    Copy-Item -LiteralPath $from -Destination $to -Recurse
}
foreach ($folder in @('shader','sound','assets/texture','assets/UI','assets/SaveDate','assets/motion/Archer')) { Copy-Relative $folder $runtime }
foreach ($model in @('Archer','enemy_ball','enemy_ball2','nexus','obj','PrototypeMap','simples-arrow','tower')) { Copy-Relative "assets/model/$model" $runtime }
# タイトルの足元に置く岩は、元テクスチャを使わずこのモデルだけを読み込む。
Copy-Relative 'assets/model/Mesh/Rock_2.fbx' $runtime
# Root-level models and their textures are used by the existing mesh loader.
foreach ($file in Get-ChildItem (Join-Path $root 'assets/model') -File) { Copy-Relative ('assets/model/' + $file.Name) $runtime }
foreach ($font in @('NotoSansJP-Regular.otf','NotoSansJP-Black.otf','NotoSansJP-Bold.otf','NotoSansJP-Medium.otf','OFL.txt')) { Copy-Relative "assets/font/$font" $runtime }
Copy-Item (Join-Path $root 'x64/Release/LoreofLost.exe') $runtime
Copy-Item (Join-Path $root 'external/assimp/5.2.5-release/bin/assimp-vc143-mt.dll') $runtime
Copy-Relative 'third_party' $runtime
Copy-Item (Join-Path $PSScriptRoot 'README-Play.txt') (Join-Path $runtime 'README.txt')
Copy-Item (Join-Path $PSScriptRoot 'CHANGES.txt') $runtime
Copy-Item (Join-Path $PSScriptRoot 'ASSET-REVIEW.txt') $runtime
if (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'VALIDATION.txt')) { Copy-Item (Join-Path $PSScriptRoot 'VALIDATION.txt') $runtime }
$utf8 = [Text.UTF8Encoding]::new($false)
$runtimeFiles = Get-ChildItem $runtime -Recurse -File | ForEach-Object { $_.FullName.Substring($runtime.Length + 1).Replace('\','/') } | Sort-Object
[IO.File]::WriteAllLines((Join-Path $runtime 'runtime-files.txt'), [string[]]$runtimeFiles, $utf8)

foreach ($folder in @('assets','shader','sound','third_party')) { Copy-Item -LiteralPath (Join-Path $runtime $folder) -Destination (Join-Path $source $folder) -Recurse }
# @details （詳細）分類後の本番処理・旧処理・試作と再生成ツールも開発環境へ含める。
foreach ($folder in @('system','scene','gameplay','ui','settings','diagnostics','legacy','prototype','tests','packaging','tools','docs')) { Copy-Relative $folder $source }
foreach ($file in @('main.cpp','main.h','Application.cpp','Application.h','game.cpp','game.h','system/core/FrameLimiter.h','LoreofLost.sln','LoreofLost.vcxproj','LoreofLost.vcxproj.filters','Build.ps1','Build-Release.cmd','assimp-vc143-mtd.dll')) { Copy-Relative $file $source }
Copy-Relative 'external/directxtk/include' $source
foreach ($config in @('Debug','Release')) { Copy-Relative "external/directxtk/lib/x64/$config/DirectXTK.lib" $source }
Copy-Relative 'external/assimp/5.2.5/include' $source
Copy-Relative 'external/assimp/5.2.5/lib/assimp-vc143-mtd.lib' $source
Copy-Relative 'external/assimp/5.2.5-release/bin/assimp-vc143-mt.dll' $source
Copy-Relative 'external/assimp/5.2.5-release/lib/assimp-vc143-mt.lib' $source
Copy-Item (Join-Path $PSScriptRoot 'README-Source.txt') (Join-Path $source 'README.txt')
Copy-Item (Join-Path $PSScriptRoot 'CHANGES.txt') $source
Copy-Item (Join-Path $PSScriptRoot 'ASSET-REVIEW.txt') $source
if (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'VALIDATION.txt')) { Copy-Item (Join-Path $PSScriptRoot 'VALIDATION.txt') $source }
# Test files and source are included, but no caches, .git history, or old binaries.
Copy-Item (Join-Path $runtime 'runtime-files.txt') (Join-Path $source 'runtime-files-play-reference.txt')
Write-Output $destinationPath
