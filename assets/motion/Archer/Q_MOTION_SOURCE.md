# Qスキルのアニメーション

## 2026-10-26: より大きなQモーション

- ファイル: `Shooting Arrow Q.fbx`
- 配布元・作者: Adobe Mixamo
- モーション名: Shooting Arrow（Shooting With Bow And Arrow）
- 公式ページ: https://www.mixamo.com/#/?page=1&query=Shooting+Arrow
- 対象モデル: Erika Archer With Bow Arrow（既存のプレイヤー・敵モデルと同じ）
- Mixamo上の調整: Energy Level 100、Shoot Angle 50、Overdrive 100、Character Arm-Space 50、Trim 0〜100%、Mirror OFF
- 出力設定: FBX Binary、Without Skin、30 FPS、Keyframe Reduction none
- 取得ファイルのSHA-256: `4C9D5766A56339FCE8B1429125298F8CA8F39449D340526F2FDD8083792E4C06`
- ゲーム内ではプレイヤーと敵のQのため動作に使用。読み込めない場合は従来の `Standing Aim Overdraw.fbx` に切り替える。発射後の反動は従来どおり `Standing Aim Recoil.fbx` を使用。
- 取得素材の約42/75フレーム（正規化位置0.56）を、弓を引き切って放つ直前として使用する。Qのため時間は変更せず、その時刻までに0〜0.56を再生して矢を生成する。残りの0.56〜1.0は再生せず、発射時に最後の姿勢を確定して反動モーションへ最大0.06秒で補間する。従来モーションにフォールバックした場合は素材全体を使用する。
- Qの発射後だけ、既存の `Standing Aim Recoil.fbx` の約10/21フレームから再生する。冒頭の弓を引き直す区間を省き、残りを従来のQ硬直時間に同期させる。通常攻撃で同じ反動素材を使う場合は0フレームから再生し、挙動を変えない。

利用条件は下記のAdobe公式FAQとMixamo追加利用条件を参照。Adobe IDで無料取得でき、ゲームへの組み込みを含む商用利用がロイヤリティ不要で認められています。就職作品として企業に提出するゲームへの組み込みに適合します。FBXそのものを独立した素材として再配布する用途ではありません。

## 今回取得した素材

- ファイル: `Standing Aim Overdraw.fbx`
- 配布元・作者: Adobe Mixamo
- モーション名: Standing Aim Overdraw
- 配布ページの説明: Charging Bow For Powershot
- 公式ページ: https://www.mixamo.com/#/?page=1&query=Standing+Aim+Overdraw
- 取得日: 2026-10-22
- 対象モデル: Erika Archer With Bow Arrow
- 出力設定: FBX Binary、Without Skin、30 FPS、Keyframe Reduction none
- 長さ: 約3.767秒、52ボーンのアニメーション

## 利用条件

Adobe公式FAQにて、Adobe IDがあれば無料で利用でき、キャラクターとアニメーションを個人・商用・非営利のゲーム制作などにロイヤリティ不要で使用できることを確認しました。ゲームに組み込んで就職作品として提出する目的に適合します。CC0素材ではなく、Adobe/Mixamoの利用条件に従う素材です。

- 公式FAQ: https://helpx.adobe.com/creative-cloud/faq/mixamo-faq.html
- Mixamo追加利用条件: https://wwwimages2.adobe.com/content/dam/cc/en/legal/servicetou/Mixamo-Addl-Terms-en_US-20210623.pdf

## ゲーム内での使用

- 自分・敵ともにQのため中は新しいOverdrawモーションを再生。
- 発射後の硬直には既存の `Standing Aim Recoil.fbx` を使用。
- 向きはQの照準方向に合わせ、モデルの横方向のルート移動は除去。
- 発動時に確定したため時間と、発射時に確定した硬直時間の進行率に同期。対戦設定を変えると次の該当フェーズから反映。
- 対戦設定の「Qのためアニメーション再生速度」（0.1〜4倍）と「Qの矢の発射タイミング」（0〜100%）でため動作と発射時点を調整できる。実際の発射までの時間は「基準ため時間 × 発射割合 ÷ 再生速度」。初期値は1倍・100%で従来と同じ。0%は即発射。
- 発射時点でため動作から反動へ切り替わる。「Qの反動アニメーション再生速度」（0.1〜4倍）で反動速度を調整でき、実際の硬直時間は「基準硬直時間 ÷ 反動再生速度」となる。反動はその硬直時間内で全体を再生し、反動終了と硬直解除を同期する。1倍では従来と同じ。発射時に確定した時間を硬直終了まで維持する。ダメージ・Q再使用時間・通常攻撃の待ち時間は変更しない。
- 反動再生速度も「対戦設定を保存」の対象で、次回起動時に復元される。古い設定ファイルに項目がない場合は1倍となる。
- 再生速度・発射タイミングは両者共通で次のQから反映。「対戦設定を保存」で保存され、再起動時に復元する。発動中のQは開始時に確定した値を維持する。
- ため／硬直が0秒の設定では、そのフェーズのモーションは省略される。

Assimp 5.2.5で取得FBXの読み込みと、52チャンネルすべてが既存モデルのボーン名に一致することを検証済み。ゲーム内の見た目は起動して確認してください。
