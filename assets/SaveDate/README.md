# 同梱データ

- `settings/spacing_match_settings.json`：初回起動用の対戦設定。
- `settings/player_model_settings.json`：初回起動用のキャラクターモデル設定。
- `navigation/field_navigation.json` と `field_navigation.bin`：同じ生成時の固定地形ナビゲーションキャッシュ。

設定は初回起動時だけユーザーデータへコピーします。既存のユーザー設定は上書きしません。
プレイ中の設定と再生成キャッシュは `%LOCALAPPDATA%/LoreofLost` に保存します。

ナビゲーションはユーザーキャッシュを優先し、次にこの同梱キャッシュを検証します。
地形・マップ変換・身体サイズなどが一致しない場合や、ファイルが破損している場合は再生成します。
提出用データの更新時は、JSONとバイナリを必ず同じ生成時の組でコピーしてください。

このフォルダ全体は提出用の配置スクリプトでもコピーされます。
