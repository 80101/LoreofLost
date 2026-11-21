# コードの配置・命名・保持区分

工程7ではファイルの配置と参照だけを整理しています。ゲームルール、更新・描画順、保存形式、保存先、調整値、素材の識別名は変更しません。
全移動先は`SourceFileMoves.csv`で検索できます。

## 編集先

| 場所 | 担当 |
| --- | --- |
| `scene` | 各シーンの素材・寿命・描画入口 |
| `gameplay/battle`・`field` | 対戦・探索の実行処理と時間進行 |
| `gameplay/characters`・`projectiles`・`objects`・`world` | キャラクター、弾、共通オブジェクト、地形・建造物の基底 |
| `gameplay/ai` | 実際の判断・状態機械・守備AI |
| `gameplay/ai/evaluation` | 共通評価・診断データ・比較用候補制御。未使用コードとして扱わない |
| `gameplay/session`・`tutorial` | シーン間の状態、練習の段階進行 |
| `gameplay/effects`・`environment` | ヒットストップ・シェイク、森・斜面の環境表示 |
| `ui/battle`・`field`・`world`・`effects` | 対戦・探索UI、ワールド上のマーカーとHP、表示演出 |
| `ui/menu`・`common`・`cursor` | 共通メニュー、描画部品、画像カーソル |
| `settings` | 設定の型・既定値・読込・保存・編集画面 |
| `system/rendering`・`animation` | 描画・文字・モデル・アニメーションの基盤 |
| `system/audio`・`input` | 共通音声サービスと入力基盤 |
| `system/collision`・`navigation`・`math` | 当たり判定、探索基盤、座標計算 |
| `system/core`・`platform`・`resources`・`scene` | 共通型・時間、実行環境の保存先、素材共有、シーン管理 |
| `diagnostics` | 開発用の画面・計測・可視化 |
| `system/compatibility` | 旧DebugUIの委譲窓口 |
| `legacy` | 現在のシーンから利用が見つからない旧実装候補。削除・ビルド除外しない |
| `prototype` | 本番とは独立したSpacing Labとそのテスト |

## 命名の境界

- 自作ファイルは原則PascalCaseとし、includeは実在するファイル名の大文字・小文字に合わせます。
- `Camera`、`MeshManager`、`InputManager`、`SceneManager`、`CommonTypes`、`Collision`などの表記を統一しました。
- `AssimpPerse.*`はモデル読込の役割が分かる`AssimpLoader.*`、`fpscontrol.h`は`FrameLimiter.h`へ改名しました。
- 既存のクラス名・メソッド名・列挙値は維持しています。例えばファイルは`Player.h`でも公開型名は従来の`player`です。型名変更とファイル整理を同時に行いません。
- シーン登録キー、メッシュID、シェーダー名、音声ラベル、画像名は改名しません。
- 保存先の`LoreofLost`、`assets/SaveDate`、JSONキー・テキストの順序・バージョンも維持します。

## 現役・比較・互換・旧実装の区別

- `DirectWrite`は現在もRendererの初期化で使用します。古い名前を理由に除外しません。
- 旧AIの4方式は比較設定から実行できるため、判断ロジックと保存値を維持します。
- `AiSituationEvaluator`などの共通評価と`AiCandidateController`は比較・検証の役割で保持します。実際の通常判断へ置き換えません。
- `DebugUI`と`SceneManager`の状態取得窓口は互換APIとして保持します。独自の状態を再追加しません。
- `legacy`の対象・理由は`legacy/README.md`を参照してください。旧建造物・雑魚敵・UIを削除せず、従来のビルド条件を保ちます。
- 車モデルなどが残る読込・描画経路、旧飛翔体の型参照は維持します。見えないことだけを根拠に削除しません。
- 外部ライブラリの`external`、ライセンスの`third_party`、`system/imgui`、stb本体は配置と内容を維持します。
- `bld`・`output`・`Backups`・提出済みフォルダは削除しません。
- `docs/ai-baseline`の比較用スナップショット・チェックサムと過去の提出監査資料は、当時のパスを含めて維持します。

## Visual Studioと提出

本番プロジェクトは`LoreofLost.vcxproj`です。プロジェクトGUID・構成・リンク設定・出力名`LoreofLost.exe`は維持します。このPCにある旧`.vcxproj.user`は新しい名前へコピーし、元ファイルも残しています。ユーザー設定はGit管理しません。

`.h`と`.cpp`はともに「ソース ファイル」の同じ担当フォルダへ配置します。「ヘッダー ファイル」の専用階層は作りません。コンパイラー上の項目種別ClInclude/ClCompileは変更せず、表示だけをそろえます。

登録ファイルの追加後は`tools/Update-ProjectFilters.ps1`で表示を再生成できます。同じ入力なら同じ識別子と表示を生成します。

テストと提出用スクリプトも新パスへ追従しています。通常の提出作成は`packaging/Prepare-Submission.ps1`、旧方式の`Stage.ps1`は保持し、新しいソースフォルダを開発環境へ含めます。Prepareは未コミットで移動済みの古い登録パスを除き、現在実在するファイルを使います。提出済みのフォルダを自動更新することはありません。

## 確認方法

移動前後で、include以外の自作C++内容が一致すること、保存データのハッシュが一致すること、旧処理がビルド対象に残ること、プロジェクト登録とフィルターの項目が対応することを確認します。Debug・Releaseビルドと基礎・AI・試作のテストも行い、ゲーム画面は起動しません。

今回の試作テストは、このPCの既存PDBツールのバージョン問題を避けるため、検証プロセス内だけ`/Z7`・`/DEBUG:NONE`を指定して実行しています。試作のプロジェクト設定とビルドスクリプトの動作は変更していません。
