param(
    [string]$Destination='提出用',
    [string]$SettingsSource=(Join-Path $env:LOCALAPPDATA 'LoreofLost')
)
$ErrorActionPreference='Stop'
$projectRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$target=[IO.Path]::GetFullPath((Join-Path $projectRoot $Destination))
if (!$target.StartsWith($projectRoot+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) { throw 'Destination must be inside the project.' }
$play=Join-Path $target '実行環境'
$source=Join-Path $target '開発環境'
foreach ($folder in @($play,$source)) {
    if ((Test-Path -LiteralPath $folder) -and (Get-ChildItem -LiteralPath $folder -Force | Select-Object -First 1)) { throw "Destination is not empty: $folder" }
}
$utf8=[Text.UTF8Encoding]::new($false)
function Write-Text([string]$path,[string[]]$lines) { [IO.File]::WriteAllLines($path,$lines,$utf8) }
function Copy-Relative([string]$relative,[string]$destination) {
    $from=Join-Path $projectRoot $relative
    $to=Join-Path $destination $relative
    New-Item -ItemType Directory -Force (Split-Path $to -Parent) | Out-Null
    Copy-Item -LiteralPath $from -Destination $to -Recurse
}
# @brief （概要）素材・依存ライブラリは現在のGit対象ファイルから開発用へコピーする。
# @details （詳細）コミット前の修正内容もコピーし、.git・ビルド中間物・提出先自身を含めない。
New-Item -ItemType Directory -Force $play,$source | Out-Null
if (Test-Path -LiteralPath (Join-Path $projectRoot '.git')) {
    Push-Location $projectRoot
    try { $files=@(& git -c core.quotepath=false ls-files --cached --others --exclude-standard) | Sort-Object -Unique }
    finally { Pop-Location }
} else {
    # @details （詳細）開発用ZIPにはGit履歴を含めないため、同梱のファイル一覧から再作成できるようにする。
    $files=[IO.File]::ReadAllLines((Join-Path $projectRoot 'source-files.txt'),[Text.Encoding]::UTF8)
}
# @details （詳細）未コミットの移動元はGit一覧に残るため、現在存在するファイルだけを同梱する。
$files=@($files | Where-Object { Test-Path -LiteralPath (Join-Path $projectRoot $_) -PathType Leaf })
foreach ($relative in $files) {
    if ($relative -match '^(提出用|submission|output|bld|Backups|\.git)/') { continue }
    Copy-Relative $relative $source
}
# @brief （概要）現在の保存値を提出版の初期設定にする。設定のない項目はコードの初期値を使う。
$settings=Join-Path $source 'assets\SaveDate\settings'
# @details （詳細）メニューの光演出と操作音の個別倍率も調整値として同梱する。選択履歴・練習の完了履歴はコピーしない。
$settingsNames=@('spacing_match_settings.json','player_model_settings.json','field_positions.txt','field_minimap.txt','field_hp_gauge_offsets.txt','field_objective_ui.txt','title_screen_settings.txt','field_backdrop_settings.json','field_attack_range.txt','field_guardian_ai.txt','control_mode.txt','imgui.ini','bgm_settings.txt','global_audio_settings.txt','menu_light_settings.txt','menu_audio_settings.txt')
foreach ($name in $settingsNames) {
    $from=Join-Path $SettingsSource $name
    if (Test-Path -LiteralPath $from) { Copy-Item -LiteralPath $from -Destination (Join-Path $settings $name) }
}
$profile='snapshot-'+(Get-Date -Format 'yyyyMMdd-HHmmss')
Write-Text (Join-Path $source 'submission-profile.txt') @("$profile-Development")
Copy-Item (Join-Path $PSScriptRoot 'README-Development.txt') (Join-Path $source 'README.txt')
# @details （詳細）Releaseは独立した調整窓を生成しないが、タイトル・HPバー等のゲームUIは利用する。
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$installation=& $vswhere -latest -version '[17.0,18.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$redistRoot=Join-Path $installation 'VC\Redist\MSVC'
$redist=Get-ChildItem -LiteralPath $redistRoot -Directory | Where-Object { $_.Name -match '^\d+\.\d+\.\d+$' } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
$crt=Join-Path $redist.FullName 'x64\Microsoft.VC143.CRT'
foreach ($config in @('Debug','Release')) {
    $runtime=Join-Path $play $config
    New-Item -ItemType Directory -Force $runtime | Out-Null
    foreach ($folder in @('assets','shader','sound','third_party')) {
        Copy-Item -LiteralPath (Join-Path $source $folder) -Destination (Join-Path $runtime $folder) -Recurse
    }
    $built=Join-Path $projectRoot "bld\submission\$config\out"
    Copy-Item -LiteralPath (Join-Path $built 'LoreofLost.exe') -Destination $runtime
    Copy-Item -LiteralPath (Join-Path $built 'assimp-vc143-mt.dll') -Destination $runtime
    # @details （詳細）Microsoftの再配布用CRTをアプリと同じ場所に置き、Debug CRTは配布しない。
    Get-ChildItem -LiteralPath $crt -Filter '*.dll' | Copy-Item -Destination $runtime
    # @details （詳細）開発用ZIPにも両構成の起動用EXEを置く。素材は開発フォルダ直下の共通データを使う。
    $developmentBin=Join-Path $source "x64\$config"
    New-Item -ItemType Directory -Force $developmentBin | Out-Null
    Copy-Item -LiteralPath (Join-Path $built 'LoreofLost.exe') -Destination $developmentBin
    Copy-Item -LiteralPath (Join-Path $built 'assimp-vc143-mt.dll') -Destination $developmentBin
    Get-ChildItem -LiteralPath $crt -Filter '*.dll' | Copy-Item -Destination $developmentBin
    Write-Text (Join-Path $runtime 'submission-profile.txt') @("$profile-$config")
    Copy-Item (Join-Path $PSScriptRoot 'README-Runtime.txt') (Join-Path $runtime 'README.txt')
    $manifest=Get-ChildItem -LiteralPath $runtime -Recurse -File | ForEach-Object { $_.FullName.Substring($runtime.Length+1).Replace('\','/') } | Sort-Object
    Write-Text (Join-Path $runtime 'runtime-files.txt') $manifest
}
Copy-Item (Join-Path $PSScriptRoot 'README-Runtime.txt') (Join-Path $play 'README.txt')
$sourceFiles=Get-ChildItem -LiteralPath $source -Recurse -File | ForEach-Object { $_.FullName.Substring($source.Length+1).Replace('\','/') } | Where-Object { $_ -notmatch '^(x64|bld)/' -and $_ -ne 'source-files.txt' } | Sort-Object
Write-Text (Join-Path $source 'source-files.txt') $sourceFiles
Write-Output "Prepared: $target"
