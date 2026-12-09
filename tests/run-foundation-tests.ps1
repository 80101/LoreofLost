$ErrorActionPreference = 'Stop'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$installation = & $vswhere -latest -version '[17.0,18.0)' -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $installation) { throw 'Visual Studio 2022 C++ tools are required.' }
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force bld/foundation | Out-Null
    # @brief （概要）弓矢アイコンを連打した時の角度・回転時間をゲームなしで検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\TitleIconSpinTests.cpp /Fobld\foundation\ /Febld\foundation\title-icon-spin-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Title icon spin test compilation failed.' }
    & .\bld\foundation\title-icon-spin-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Title icon spin tests failed.' }
    # @brief （概要）ゲーム・GPUなしで三点照明の計算、無効時の復帰、HLSLとCPUの定数配置を検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT /Iexternal\directxtk\include /Iexternal\assimp\5.2.5\include tests\CharacterLightingTests.cpp system\rendering\CharacterLighting.cpp /Fobld\foundation\ /Febld\foundation\character-lighting-tests.exe /link /LIBPATH:external\directxtk\lib\x64\Release d3dcompiler.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Character lighting test compilation failed.' }
    & .\bld\foundation\character-lighting-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Character lighting tests failed.' }
    # @brief （概要）説明パネルの退避と配置維持を、ゲームや描画装置なしで検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\TutorialPanelLayoutTests.cpp /Fobld\foundation\ /Febld\foundation\tutorial-panel-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Tutorial panel layout test compilation failed.' }
    & .\bld\foundation\tutorial-panel-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Tutorial panel layout tests failed.' }
    # @brief （概要）共有寿命・JSONとバイナリ復元・条件不一致・破損復旧・補正点の一致をゲームなしで検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\BattleNavigationStoreTests.cpp /Fobld\foundation\ /Febld\foundation\battle-navigation-store-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Battle navigation storage test compilation failed.' }
    & .\bld\foundation\battle-navigation-store-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Battle navigation storage tests failed.' }
    # @brief （概要）壁内・範囲外クリックの補正と、近い壁でも接線方向へ進めることをゲームなしで検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\BattleMoveGoalTests.cpp /Fobld\foundation\ /Febld\foundation\move-goal-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Move goal test compilation failed.' }
    & .\bld\foundation\move-goal-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Move goal tests failed.' }
    # @brief （概要）壁クリックの事前接続・領域分類・候補削減・旧補正との一致をゲームなしで検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\BattleWallClickCacheTests.cpp /Fobld\foundation\ /Febld\foundation\wall-click-cache-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Wall click cache test compilation failed.' }
    & .\bld\foundation\wall-click-cache-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Wall click cache tests failed.' }
    New-Item -ItemType Directory -Force bld/foundation | Out-Null
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT /Iexternal\directxtk\include /Iexternal\assimp\5.2.5\include tests\MatchCombatRulesTests.cpp system\collision\Collision.cpp /Fobld\foundation\ /Febld\foundation\combat-tests.exe /link /LIBPATH:external\directxtk\lib\x64\Release DirectXTK.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
    & .\bld\foundation\combat-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Combat tests failed.' }
    # @brief （概要）Qの命中・取得・空振りの記録を、ゲームを起動せず検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\CombatFeedbackTests.cpp /Fobld\foundation\ /Febld\foundation\feedback-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Combat feedback test compilation failed.' }
    & .\bld\foundation\feedback-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Combat feedback tests failed.' }
    # @brief （概要）決着演出が暗転の画面提示を待つことを、ゲームを起動せず検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\BattleEndingTimelineTests.cpp /Fobld\foundation\ /Febld\foundation\ending-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Battle ending test compilation failed.' }
    & .\bld\foundation\ending-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Battle ending tests failed.' }
    # @brief （概要）ゲームを起動せず、秒読み・開戦・装飾の退場を60/120/144fps相当で検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\BattleCountdownTimelineTests.cpp /Fobld\foundation\ /Febld\foundation\countdown-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Battle countdown test compilation failed.' }
    & .\bld\foundation\countdown-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Battle countdown tests failed.' }
    # @brief （概要）ゲームも音声装置も起動せず、メニュー音の入力・優先順位・連打制限を検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\MenuAudioStateTests.cpp /Fobld\foundation\ /Febld\foundation\menu-audio-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Menu audio test compilation failed.' }
    & .\bld\foundation\menu-audio-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Menu audio tests failed.' }
    # @brief （概要）ゲーム・音声出力なしで二曲のPCM WAVとBGMの場面・音量遷移を検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\BgmTests.cpp /Fobld\foundation\ /Febld\foundation\bgm-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'BGM test compilation failed.' }
    & .\bld\foundation\bgm-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'BGM tests failed.' }
    # @brief （概要）ゲームを起動せず、一時停止と全体音量の保存・入力解放待ちを検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\GameMenuTests.cpp /Fobld\foundation\ /Febld\foundation\game-menu-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Game menu test compilation failed.' }
    & .\bld\foundation\game-menu-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Game menu tests failed.' }
    # @brief （概要）実践練習の段階進行・回避反撃・再練習をゲームなしで検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\BattlePracticeTests.cpp /Fobld\foundation\ /Febld\foundation\practice-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Battle practice test compilation failed.' }
    & .\bld\foundation\practice-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Battle practice tests failed.' }
    # @brief （概要）ゲーム画面を開かず、ぼかし用画像の透明度と奇数寸法の端を検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\UiSoftTextureTests.cpp ui\common\UiSoftTexture.cpp /Fobld\foundation\ /Febld\foundation\soft-texture-tests.exe /link d3d11.lib"
    if ($LASTEXITCODE -ne 0) { throw 'UI soft texture test compilation failed.' }
    & .\bld\foundation\soft-texture-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'UI soft texture tests failed.' }
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\RuntimePathsTests.cpp /Fobld\foundation\ /Febld\foundation\runtime-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Runtime path test compilation failed.' }
    & .\bld\foundation\runtime-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Runtime path tests failed.' }
    # @brief （概要）シーンと描画装置を作らず、共有状態と初回案内の保存形式を専用の一時保存先で検証する。
    & $env:ComSpec /d /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /utf-8 /DNOMINMAX /EHsc /MT tests\GameSessionTests.cpp gameplay\session\GameSession.cpp /Fobld\foundation\ /Febld\foundation\session-tests.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Game session test compilation failed.' }
    foreach ($mode in @('missing','existing','invalid')) {
        & .\bld\foundation\session-tests.exe $mode
        if ($LASTEXITCODE -ne 0) { throw "Game session tests failed: $mode" }
    }
} finally { Pop-Location }
