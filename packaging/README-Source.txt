LoreofLost - 開発用（本編のみ）

必要環境:
Windows x64、Visual Studio 2022（Community / Professional / Enterprise）
「C++によるデスクトップ開発」、MSVC v143、Windows 10/11 SDKを導入してください。

ビルド:
1. ZIP全体を展開します。
2. Build-Release.cmdを実行するか、LoreofLost.slnを開きRelease / x64でビルドします。
3. x64\Release\LoreofLost.exeを実行します。

PowerShellから: powershell -NoProfile -ExecutionPolicy Bypass -File .\Build.ps1 -Configuration Release
Debugビルド: 同じコマンドのReleaseをDebugへ変更。
戦闘基盤テスト: tests\run-foundation-tests.cmd

通常のビルドにネット接続は不要です。必要な外部ヘッダー・ライブラリを同梱しています。
本編の提出対象はx64のみです。試作版や古い実行ファイルは同梱していません。
ソース文字コードはUTF-8です。
Debug用EXEは開発確認用です。配布にはRelease版を使ってください。
本体のデバッグ情報はDebugビルド時に生成されます。
外部DirectXTKのPDBは同梱していないためLNK4099警告が出ますが、ビルドは成功します。

Release Assimpは公式v5.2.5から生成。FBX/OBJ/X読込、有効な内部zlib、静的CRTを使用。
再生成手順・出典・ライセンスはthird_partyとpackaging\Rebuild-Assimp.ps1を参照してください。

起動・保存先の説明はpackaging\README-Play.txtを参照。
配布用の再作成: Releaseビルド後にpackaging\Stage.ps1を実行して検証してください。
提出前にASSET-REVIEW.txtの素材の利用条件を確認してください。
