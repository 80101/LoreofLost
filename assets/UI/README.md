# 対戦HUD用素材

画面上部に両者のHP（現在値 / 最大値）と資源（獲得数 / 勝利に必要な5個）を表示します。
初期サイズは元の75%。対戦設定の「HP・資源UIの大きさ」で50〜125%に即時調整できます。「対戦設定を保存」でサイズも保存されます。中央のVS表示はありません。
「自分UIの横位置・縦位置」「敵UIの横位置・縦位置」で、それぞれ独立して移動できます。値は初期位置からの移動量を画面サイズの割合で表し、横の正値は右、縦の正値は下です。パネルが画面外へ出ないよう表示位置を制限します。「対戦設定を保存」で4つの位置設定も保存し、再起動後に復元します。「UIの位置を初期位置に戻す」で位置だけをリセットできます。
木枠・緑と赤のHPバーには、次の無料素材を使用しています。

- 作者: Kenney Vleugels / Kenney
- 素材名: UI Pack (RPG Expansion)
- 公式配布元: https://kenney.nl/assets/ui-pack-rpg-expansion
- ライセンス: CC0 1.0 Universal
- ライセンスURL: https://creativecommons.org/publicdomain/zero/1.0/
- 取得日: 2026-10-22
- 同梱ライセンス原文: `Kenney-LICENSE.txt`

同梱ライセンスは個人・商用プロジェクトでの使用を認めており、就職作品のゲームへの組み込み・提出に使用できます。クレジット表記は必須ではありません。借用素材の出典を説明できるよう、この文書とライセンスを残してください。

採用ファイル（公式ZIPのPNGディレクトリから無加工で取得）:

- `panel_brown.png`: 木枠パネル。描画時に9分割して拡縮。
- `barGreen_horizontalMid.png`: 自分のHPバー。
- `barRed_horizontalMid.png`: 敵のHPバー。

資源のひし形・背景・文字配置はゲーム側で描画しています。HUDの描画は対戦設定ウィンドウの開閉に依存せず、操作入力を遮りません。最大HPは現在のキャラクターの値に追従し、再戦時は新しい対戦の値を表示します。

開始・勝敗画面の金色の枠には Kenney の「Fantasy UI Borders」の `PNG/Default/Panel/panel-000.png` を `arena_frame.png` として使用しています。ゲーム上では9分割して拡縮し、金色に着色します。

- 公式配布元: https://kenney.nl/assets/fantasy-ui-borders
- ライセンス: CC0 1.0 Universal（就職作品・商用作品に使用可能）
- 取得日: 2026-10-23
- 同梱ライセンス原文: `Kenney-Fantasy-UI-LICENSE.txt`
