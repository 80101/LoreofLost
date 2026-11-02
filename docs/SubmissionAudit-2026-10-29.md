# 企業提出用ZIPの調査結果

調査日: 2026-10-29。対象: C:\LoreofLost の現在の作業ツリー（直前の未使用コード整理を含む）。

## 判定

**現状のフォルダーをそのままZIPにして、第三者がビルド・実行できる提出物として送るのは不可。**

- 開発: このPCのVisual Studio 2022 / v143 / x64ではReleaseビルドに成功。別PCでは必要な開発コンポーネント・ライブラリの同梱が条件。独立したPCへの移動試験は未実施。
- 実行: Release EXEにもDebug版AssimpとDebug版VCランタイムの依存が残る。Visual Studioのない一般のPC向け実行物としては不適切。
- 相対パス: 大部分は相対指定だが、**実行ファイル基準ではなく作業フォルダー基準**。絶対パスも一部残る。
- 提出: ライセンス整理、不要物除外、起動・ビルド手順、配布用の配置が必要。

## 確認方法と証跡

- ソリューション、プロジェクト、ユーザー設定、起動コード、描画・素材読込・保存処理、ビルドスクリプトを確認。
- 本編のソースに直接書かれた assets / shader / sound パスを133件抽出。プロジェクト直下を基準に、全件のファイルまたはフォルダーが存在。
- プロジェクトに登録されたClCompile / ClInclude / FxCompileの参照先に欠落なし。
- OBJのmtllib、MTLのmap_Kdを追加確認し、参照先欠落を5件検出。
- dumpbinでDebug EXE、Release EXE、Assimp DLLの実際の依存DLLを確認。
- Release x64ビルド成功。最初の制限された実行環境ではC1902が発生したが、通常環境でVS開発用設定を読み込んだビルドは成功。プロジェクト自体が常にビルド不能という意味ではない。
- 直前の整理時にはDebugビルドと既存の戦闘基盤テストが成功。
- 証跡: output/submission-audit/release-build.log、release-dependencies.txt、assimp-dependencies.txt、asset-references.json。
- 別のクリーンなWindows、全プレイ経路、すべてのFBX内参照、素材の権利関係、セキュリティ全般の保証を行う検査ではない。

## 提出前に解消する問題

### 1. Releaseでも開発用DLLに依存する【最優先】

- system/AssimpPerse.cpp:11 が assimp-vc143-mtd.lib を無条件リンク。
- Debug/Release両方のEXEが assimp-vc143-mtd.dll を要求。
- 当該DLLの依存は MSVCP140D.dll / VCRUNTIME140D.dll / VCRUNTIME140_1D.dll / ucrtbased.dll。
- CarMove.vcxproj:133 のReleaseランタイム設定も MultiThreadedDebug（/MTd）。
- CarMove.vcxproj:80 のReleaseライブラリ検索先も DirectXTKのDebugフォルダー。

対処: Assimpを配布向けRelease構成で用意し、DirectXTK・本体も整合するRelease設定へ変更する。/MTまたは/MDの選択を依存ライブラリ全体で揃え、生成後のDLL依存を再検査する。Releaseというフォルダー名だけでは判断しない。

Debug版VC DLLをそのままZIPに追加する対応は避ける。MicrosoftはDebug版ライブラリを通常の再配布対象としていない。
参照: https://learn.microsoft.com/en-us/cpp/windows/preparing-a-test-machine-to-run-a-debug-executable?view=msvc-170

### 2. EXEと必要DLLの配置が揃っていない【最優先】

- EXEは x64/Debug または x64/Release に生成される。
- Assimp DLLはプロジェクト直下および external/assimp/5.2.5/bin にある。
- 調査時点で通常の x64/Debug と x64/Release に当該DLLはなく、自動コピーのビルド設定もない。
- Visual Studioからの起動や作業フォルダーに依存して偶然見つかる状態を、ダブルクリック起動の保証にはできない。

対処: 配布用フォルダーにEXEと必要な配布可能DLLを揃える。古い確認用EXEと取り違えないよう、ビルド後に配布用フォルダーを生成する。

### 3. 素材・シェーダーの読込が作業フォルダーに依存【最優先】

- main.cpp / Application.cpp / game.cppには本編起動時にEXE基準で素材ルートを決定する処理がない。
- 例: scene/TitleScene.cpp:16 の assets/texture/Title.png、system/DebugUI.cpp:41 のフォント、scene/WallScene.cpp:4049 の設定JSON。
- system/dx11helper.cpp:116 はHLSLをファイルからコンパイルする。実行用ZIPにも shader 配下が必要であり、ビルド生成物のCSOだけ入れても代わりにはならない。
- 起動場所が x64/Release なら、そこには assets と shader がなく読込に失敗しうる。

対処: EXEの場所を基準に素材ルートを解決する。暫定的な起動スクリプトで作業フォルダーを固定する場合も、企業向けの入口を一つにし、その入口でテストする。

### 4. モデルが参照するファイルが5件ない【要修正・影響確認】

| 参照元 | 見つからない参照先 |
|---|---|
| assets/model/enemy_ball/enemy_ball.mtl:13 | texture_diffuse.png |
| assets/model/enemy_ball2/enemy_ball2.mtl:13 | texture_diffuse.png |
| assets/model/nexus/nexus.mtl:13 | texture_diffuse.png |
| assets/model/tower/tower.mtl:15 | texture_diffuse.png |
| assets/model/obj/Arrrow.obj のmtllib | Arrrow.mtl |

これらのモデルはWallSceneのモデル一覧に含まれる。未使用マテリアルの参照である可能性もあるため、5件すべてが現在の表示不良を起こしているとは断定しない。参照の除去または不足素材の補完後、実際の描画を確認する。

### 5. ビルド可能な構成が実質x64中心【開発環境】

- x64にだけ外部ライブラリのIncludePath / LibraryPathとC++20設定がある。
- ソリューションにはx86も表示されるが、Win32側には同等の設定がなく、Assimpもx64用の構成しか確認できない。
- v143ツールセット、Windows SDK、C++デスクトップ開発環境が必要。
- このPCでのビルド成功は、開発ツール未導入PCで.slnを開けば動くという意味ではない。

対処: 提出対象をWindows x64と明示し、不要な構成を整理。対応するVisual Studio・SDK・ビルド方法をREADMEへ記載する。

### 6. Git由来のZIPでは外部ライブラリが欠落する【開発環境】

- external/directxtk/lib/x64/Debug/DirectXTK.lib はGit未追跡・ignore対象。
- external/assimp/5.2.5/bin/assimp-vc143-mtd.dll もGit未追跡・ignore対象。ただし同名DLLはルートにも存在。
- GitのDownload ZIPやgit archiveと、エクスプローラーでフォルダーを圧縮する操作では同梱物が違う。

対処: 配布用リストで必要ファイルを明示し、ZIPを展開した中身でビルドする。Gitの管理対象だけを無条件に提出物にしない。

### 7. 絶対パスが残る【移植性】

- system/DebugUI.cpp:48: C:\Windows\Fonts\meiryo.ttc。標準フォント読込失敗時の代替パス。Cドライブ以外のWindows、日本語フォント非搭載環境には適さない。
- tests/run-foundation-tests.cmd:4: Visual Studio 2022 Enterpriseのインストール先を固定。Community / Professional / 別ドライブ配置では失敗しうる。
- 本編の素材指定と外部ライブラリ検索先には、調査範囲で開発者のユーザーフォルダー固定パスは見つからなかった。

対処: 配布可能な日本語フォントを同梱し優先使用。開発ツールはvswhere等で検出する。フォントがない場合のエラーも整える。

### 8. 文字コード・日本語パスの検証不足【海外・別設定のPC】

- system / scene / gameobject のImGui以外のC++ソース・ヘッダーに、厳密なUTF-8として読めないファイルが123件ある。
- プロジェクトの /utf-8 指定は一部ファイルのみ。OS既定の文字コードに影響される可能性がある。
- dx11helper.cppはsetlocale("japanese")と固定長512文字の変換バッファを使う。

対処: 文字コードを確認して揃える。単に全ファイルへ/utf-8を追加するだけでは既存ファイルを壊すおそれがある。日本語・空白入りの展開先、長いパス、異なるシステムロケールで試す。

### 9. GPU初期化失敗への耐性【実行環境】

- system/renderer.cpp:71 はハードウェアD3D11デバイスを作成する。
- その失敗を確認する前にm_SwapChainを使用するため、非対応GPU・ドライバー不備等で正常なエラー表示にならず終了する可能性がある。
- 本編にWARPへの代替処理はない。全PCで動く保証にはできない。

対処: 必須GPU条件を記載し、初期化失敗を検知して説明を表示する。提出先と近い環境で検証する。

### 10. 保存先が展開フォルダー内【実行環境】

- scene/WallScene.cpp:4301,5230 は assets/SaveDate 内のJSONへ直接書き込む。
- ImGuiの設定も既定では作業フォルダーのimgui.ini。
- 書込禁止の場所やZIP内からの直接起動では保存ができない。設定ファイル更新は一時ファイルを経由する方式ではない。

対処: 展開してから起動する案内を付ける。ユーザーデータ保存先を分け、失敗時に分かるようにする。

### 11. 試作用ランチャーを本編と混同する危険【提出物】

- ルートの Play-SpacingPrototype.cmd は本編ではなく試作用EXEを起動する。
- EXEがなければPowerShellとVisual Studioを使ってビルドするため、実行専用PC向けの入口ではない。
- prototype/SpacingPrototype.vcxproj は ../main.cpp を使うが、現在のmain.cppはApplicationを呼び、当該プロジェクトにはApplication.cppがない。現行ソースからの試作版クリーンビルドにはリンク不整合があると判断できる（今回そのビルド自体は未実施）。
- 既存の試作EXEが動くことは、試作版ソースが今もビルドできる証拠にはならない。

対処: 本編提出物から試作ランチャーを外すか、用途を明示して別にする。

### 12. 丸ごとZIPは巨大・不要情報が混入【提出物】

調査時の非圧縮容量概算:

| フォルダー | MiB |
|---|---:|
| .vs | 5067 |
| assets | 631 |
| x64 | 609 |
| external | 544 |
| .git | 320 |
| bld | 130 |
| LoreofLost（入れ子の出力） | 119 |

.vs、.git、中間生成物、古い実行ファイル、調査ログ、tmp_pdf_ref、ポートフォリオ用出力は、通常の本編提出ZIPには不要。.gitの履歴やローカルキャッシュは個人環境の情報も含みうる。gitignoreは手動ZIPから除外してくれる機能ではない。

限定的な秘密鍵・典型的APIトークンのパターン検索では、対象テキストに一致なし。ただしGit履歴・バイナリを含む完全な秘密情報監査ではない。

### 13. 素材・フォント・ライブラリの利用条件の整理【提出前確認】

- assets/fontにNoto以外にもBeaufort、HGR系、HTOWERT等、多数のフォントがある。
- OFL.txtが1つ存在することだけでは、同フォルダーの全フォントの配布許可を示せない。
- Kenney素材、PrototypeMap、一部モーションには出典説明がある一方、すべての素材に対応した一覧にはなっていない。
- 外部ライブラリのライセンス本文をまとめた提出用ファイルは確認できなかった。

対処: 使用中の素材だけに絞り、各素材・フォント・ライブラリの出典と提出時の同梱条件を確認して一覧化する。本調査では各素材の再配布権を認定していない。

## 推奨する提出物

1. 実行用: 本編Release EXE、配布可能な依存DLL、必要なassets・shader、操作説明、動作条件、クレジット。ZIPを展開して入口から起動するだけの構成。
2. 開発用: .sln / .vcxproj、ソース、必要な外部ヘッダー・ライブラリ、素材、ビルド手順。キャッシュと古い生成物を除外。
3. 最終検証: 提出予定ZIPを別フォルダーに展開してビルドし、Visual StudioなしのWindows x64でも起動・タイトル→ゲーム・操作・終了・再起動・保存を確認する。

今回の作業は調査と検証用ファイルの作成であり、これらの配布対応は未適用。既存のソース整理変更はそのまま保持している。
