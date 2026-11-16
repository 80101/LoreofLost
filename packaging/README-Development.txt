Lore-of-Last 開発環境

ZIPをすべて展開してから使用してください。
Visual Studio 2022の「C++によるデスクトップ開発」、MSVC v143、Windows SDKが必要です。
LoreofLost.slnを開き、プラットフォームはx64を選択します。
必要な素材、ヘッダー、LIB、DLLはこのフォルダに同梱しています。
ビルド済みの提出用Debug・Releaseも x64/Debug、x64/Release に同梱しています。
それぞれのLoreofLost.exeを起動できます。EXEだけを別の場所へ移動しないでください。

提出版と同じ構成のビルド（Debug・Release両方）：
powershell -NoProfile -ExecutionPolicy Bypass -File .\packaging\Build-Submission.ps1
Debugだけ：上記の末尾へ -Configuration Debug
Releaseだけ：上記の末尾へ -Configuration Release
出力：bld/submission/Debug/out、bld/submission/Release/out
ゲームの素材はこのソースフォルダから読み込みます。

提出用Debugは最適化なし・調整UIありですが、配布可能なReleaseライブラリとCRTを使用します。
Visual Studio上で通常のDebug構成をビルドする場合は開発用Debugライブラリを使います。
PDBツールのバージョン不整合がある環境では、上記の提出用ビルドを使用してください。

現在の調整値はassets/SaveDate/settingsに反映済みです。
初回起動時は %LOCALAPPDATA%/LoreofLost/Submission/ の専用フォルダへコピーします。
ReleaseでもタイトルやHPバーなどのゲームUIは描画します。F1の調整窓は無効です。

提出フォルダを再作成する場合は、空の保存先を指定します：
powershell -NoProfile -ExecutionPolicy Bypass -File .\packaging\Prepare-Submission.ps1 -Destination 提出用2
現在のPCの調整値を使う場合は -SettingsSource に保存フォルダを指定してください。
コミット・プッシュ・自動起動は行いません。
