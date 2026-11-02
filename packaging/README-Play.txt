LoreofLost - 実行用

1. ZIP全体を任意のフォルダーに展開してください。ZIP内から直接実行しないでください。
2. LoreofLost.exeをダブルクリックしてください。
3. タイトルでEnterを押し、画面の開始ボタンから対戦します。

操作: 右クリックで移動・通常攻撃、Qで牽制攻撃。画面内にも説明があります。
Escapeはマウスの固定解除／再固定です。終了はウィンドウの×またはAlt+F4です。

対応環境: Windows 10/11 x64、Direct3D 11対応GPUと適切なドライバー。
表示サイズ: 1280×720。Windows ARM上の互換動作、仮想環境は検証対象外です。
Visual Studioは不要です。配布版はVC開発用DLLに依存しません。
assets、shader、soundとassimp-vc143-mt.dllをEXEから分離しないでください。

設定保存先: %LOCALAPPDATA%\LoreofLost
初回起動時に同梱のassets\SaveDateから設定をコピーします。
設定を初期化したい場合はゲーム終了後、上記保存先のJSONを別の場所へ退避してください。
同梱の初期設定は変更されません。

検証用オプション:
  LoreofLost.exe --verify-installation  同梱ファイル・保存先の確認
  LoreofLost.exe --smoke-test           画面遷移・再読込・終了の自動確認
検証時は通常の設定とは別のValidationフォルダーを使います。

変更内容: CHANGES.txt
ライブラリ: third_party
素材の出典・提出前の確認事項: ASSET-REVIEW.txt
検証記録: VALIDATION.txt（最終ZIPに同梱）
