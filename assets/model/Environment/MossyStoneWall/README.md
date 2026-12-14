# Mossy Stone Wall — 壁制作向けテクスチャ

取得・利用条件確認日：2026年12月14日。

## 素材

- 素材名：Mossy Stone Wall
- 作者：Amal Kumar（配布ページのAuthor欄）
- 配布元：Poly Haven
- 素材ページ：https://polyhaven.com/a/mossy_stone_wall
- 解像度：2K（2048×2048）
- 形式：PNG、配布ファイルを未加工で保存

Poly Havenから取得した原本は、壁の形状へ貼るためのテクスチャセットです。
本プロジェクトで短い面取り壁`arena_mossy_wall.obj`（120×42×28、44三角形）を作成し、1対1の障害物へ接続しています。
`Source/create_arena_wall.py`でMayaから再生成できます。モデルの原点は下中央で、歩行判定には面取り前の外形を保守的に使います。

| ファイル種別 | 用途 |
|---|---|
| `diff` | 壁の基本色と苔の模様 |
| `nor_dx` | DirectX向けの接線空間法線マップ |
| `ao` | 石の隙間などの遮蔽情報 |
| `rough` | 表面の粗さ |
| `disp` | 表面の高さ・凹凸情報 |

`Textures/`に格納しています。現在のシェーダーが全マップを使用するという意味ではありません。組み込み時には対応を確認し、必要に応じて色調・解像度・形状への適用方法を調整します。
現在のゲーム描画では基本色`diff`だけを使用します。法線・粗さ・AO・高さマップは原本として保持しており、全マップを適用した描画ではありません。

## 出典と利用条件

公式素材ページは本素材をCC0として掲載しています。Poly Havenの公式ライセンス説明では、商用利用・改変・再配布・販売する製品への同梱を許容しています。この条件で、ゲームへ組み込んだ企業提出・販売にも使用できます。素材の利用にクレジットは必須ではありません。

- Poly Haven公式ライセンス：https://polyhaven.com/license
- CC0の概要：https://creativecommons.org/publicdomain/zero/1.0/
- CC0正式条文：https://creativecommons.org/publicdomain/zero/1.0/legalcode
- 同梱条文：`LICENSE-CC0-1.0.txt`（プロジェクトに保存済みのCC0条文をコピー）

CC0の対象は配布されている素材です。Poly Havenのロゴ・サイト本文・参考レンダリング画像をこのテクスチャと同じ条件で配布できるという意味ではありません。作者や配布元の推薦・提携を示す表現は避けてください。

任意のクレジット例：Mossy Stone Wall by Amal Kumar / Poly Haven, CC0.

## 取得・検査記録

公式APIで配布URL・サイズ・MD5を取得し、`dl.polyhaven.org`の配布ファイルだけを取得しています。公式のサイズとMD5に一致することを確認し、SHA-256も記録しています。実行ファイルやインストーラーは含みません。

`source.json`に実際の取得URL・ファイルサイズ・ハッシュ・作者情報を保存しています。
