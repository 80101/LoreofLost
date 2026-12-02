import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {makeSpeakerNotesParagraphs} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const dir='C:/LoreofLost/tmp/technical-review';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==9)throw Error('Expected nine slides');
function find(s,name,text){const m=s.shapes.items.filter(x=>x.name===name&&(text===undefined||x.text.toString()===text));if(m.length!==1)throw Error('Ambiguous '+name+' '+text);return m[0];}
function update(s,name,text,pt,bold=false,color='#526050',old){const t=find(s,name,old);t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:`${pt}pt`,bold,color,insets:0};return t;}
function position(t,left,top,width,height){t.position={left,top,width,height};return t;}
function add(s,name,text,x,y,w,h,pt,color='#526050',bold=false){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:`${pt}pt`,bold,color,insets:0};return t;}
const [cover,s2,s3,s4,s5,s6,s7,s8,s9]=p.slides.items;
// 2: explain the game's objective before the technical content, and clear frame margins.
position(update(s2,'Subtitle','1対1の読み合いを題材にしたトップダウン型3Dアクション\n勝利条件：相手のHPを0にする／資源を5個獲得する',17),126,146,1040,58);
position(find(s2,'Library label'),128,509,470,28);
position(find(s2,'Libraries'),128,539,474,28);
position(find(s2,'Scope heading tools'),692,486,470,29);
position(find(s2,'Scope tools'),692,523,470,48);
update(s2,'Asset scope','モデルや音源などの外部素材と、自身が実装したゲーム処理を区別して紹介します。',14);
// 3: avoid implying movement always interrupts a committed attack.
update(s3,'Challenge explanation 1','AIの即時反応や過度な判断変更を抑え、\n移動指示に伴う補正・経路生成の負荷を抑える。',15.5);
// 4: distinguish emergency selection from scoring, and delayed inputs from current state.
update(s4,'Node explanation','緊急条件を優先\n通常時に採点\n狙い・目的地を決定',15.5,false,'#354A3B','Utility AIで採点\n緊急条件を優先\n狙い・目的地を決定');
update(s4,'Feedback values','位置・攻撃状態・HP・資源数',15);
position(update(s4,'Diagram qualification','役割と主要データの関係を示す図です。\n位置・攻撃情報等は履歴を参照し、HP・取得資源数は現在値を使います。',13),285,632,825,51);
// 5: explicitly draw the emergency route around normal scoring.
const emergency=find(s5,'Emergency priority'),utility=find(s5,'Utility selection'),intent=find(s5,'Adopt intent');
for(const t of [emergency,utility,intent])t.position={...t.position,width:426};
const emergencyLabel=update(s5,'Flow label','ステートマシン：緊急条件で遷移\n① 陣地ダメージの危険なら帰還\n② Q（牽制攻撃）の危険なら回避',14.5,true,'#233C31','ステートマシン：緊急条件で遷移\n① 陣地ダメージの危険なら帰還\n② 牽制攻撃が命中しそうなら回避');
emergencyLabel.position={...emergencyLabel.position,width:402};
const utilityLabel=update(s5,'Flow label','Utility AI：実行可能な候補を採点\n距離・隙・HP・資源状況を評価\nタイプの倍率を反映し最高点を選択',14.5,true,'#233C31','Utility AI：実行可能な候補を採点\n距離、相手の隙、HP、資源状況を評価\nAIタイプの倍率を反映し、最高点を選択');
utilityLabel.position={...utilityLabel.position,width:402};
const intentLabel=update(s5,'Flow label','選択した状態を保持し、移動・攻撃へ',14.5,true,'#233C31','選択した状態を保持し、移動・攻撃へ');
intentLabel.position={...intentLabel.position,width:402};
for(const connector of s5.shapes.items.filter(x=>x.geometry==='connector'))connector.position={...connector.position,left:341};
position(update(s5,'Reevaluation timing','再判断時',13),385,404,120,26);
function anchor(s,name,x,y){return s.shapes.add({name,geometry:'rect',position:{left:x,top:y,width:1,height:1},fill:'none',line:{style:'solid',fill:'none',width:0}});}
const a=anchor(s5,'Emergency bypass top',580,347.5),b=anchor(s5,'Emergency bypass bottom',580,573.5);
for(const [from,to,fromSide,toSide,arrow] of [[emergency,a,'right','left',false],[a,b,'bottom','top',false],[b,intent,'left','right',true]])s5.shapes.connect(from,to,{kind:'straight',fromSide,toSide,line:{style:'solid',fill:'#7C693F',width:1.5},...(arrow?{tail:{type:'triangle'}}:{})});
add(s5,'Emergency branch label','成立',542,405,45,24,12.5,'#7C693F',true);
position(update(s5,'Normal condition','不成立',13),145,404,170,26);
position(update(s5,'Selection rationale','陣地帰還をQ回避より優先し、緊急時は通常採点を省略。\n通常時は評価条件や倍率を調整できる構成にしました。',15.5),405,619,705,63);
// 6: show multiplier units and explain the non-uniform use of the parameters.
s6.tables.items[0].getCell(0,0).value='項目（倍）';
update(s6,'Source code 0','// 反撃機会や資源取得の隙を狙う',14,false,'#64805B');
update(s6,'Source code 3','// 迎撃倍率は攻撃時の加点にも使用',14,false,'#64805B');
update(s6,'Adjustment step 2','③ 設定を保存し、次回起動時に引き継ぐ',14.5);
update(s6,'Effect heading','目指す体験',17,true,'#233C31');
position(find(s6,'Pursuit tendency'),129,524,468,25);
position(find(s6,'Resource tendency'),129,548,468,25);
position(find(s6,'Intercept tendency'),129,572,468,25);
// 7: account for startup history, and distinguish timer values from actual execution intervals.
update(s7,'Subtitle','相手の位置や攻撃情報を遅延させ、狙いと目的地の変更を抑制',19,false,'#233C31');
update(s7,'Observation storage','観測履歴（std::deque）',14);
position(find(s7,'Observation storage'),140,324,230,25);
update(s7,'Observation selection','「現在 − 反応時間」以前の最新履歴を参照※',13.5);
update(s7,'Commitment duration','タイマー満了後に通常行動を再判断\n維持タイマーは最大0.20秒（3タイプ）',13.5);
update(s7,'Commitment exceptions','緊急判断は判断維持より優先。\nただし発射前動作とQの予告・硬直は継続。',12.5);
update(s7,'Source code 8','// 3タイプの維持タイマーは最大0.20秒',13.5,false,'#64805B');
for(const t of s7.shapes.items.filter(x=>/^Source code \d+$/.test(x.name)))t.position={...t.position,top:t.position.top-6};
position(update(s7,'Code source','BattleAiConnection.cpp  43–46行／359行\n実行文を抜粋し、改行・コメントを調整\n※履歴不足時は利用可能な最古の履歴を参照',11),690,542,472,49);
// 8: limit the performance claim to wall-click goal correction.
update(s8,'Subtitle','壁クリックの移動先補正を事前計算で効率化し、A*で経路を生成',19,false,'#233C31');
update(s8,'Before optimization','改善前：壁クリックごとに全域を再検査',14);
// 9: distinguish inferred player experience from behavior counters and average/max latency.
update(s9,'Next step explanation 0','行動選択率や勝利条件の達成率に加え、\nプレイテストで立ち回りの変化を確認します。',15.5);
update(s9,'Next step explanation 2','マップ・開始位置・クリック位置をそろえて\n測定を繰り返し、平均値と最大値を比較します。',15.5);
// Append verification details without changing the existing source notes structure.
const additions={
2:'今回の照合：資源5個はBattleCombat.cpp380行、相手HP0による決着は同ファイルのHP反映後。概要の勝利条件を補足。ライブラリ欄の下端と右列の行間を調整。',
3:'今回の照合：移動指示は攻撃確定動作の制約を守るため、常に即時移動するとは説明しない。技術的課題を補正・経路生成の負荷軽減として表記。',
4:'今回の照合：UtilityContextのplayerHP・取得資源数などは現在値、位置・攻撃状態などはAIObservationを参照する。緊急優先と通常採点の説明順を修正。図は責務とデータの関係であり、厳密な更新順は既存ノートを参照。',
5:'今回の照合：通常採点を通らない緊急成立の経路を図へ追加。QThreatは!territoryDangerを含み、両危険がある場合は陣地帰還が優先。攻撃の発射前動作、Q予告・硬直の維持は通常の判断維持より先に扱う。',
6:'今回の照合：初期倍率18値はAiUtility::BehaviorPresetと一致。倍率は一律の最終点乗算ではなく、接近価値・反撃加点・Q消費などへ別々に反映される。',
7:'今回の照合：開始直後の履歴不足時は最古の利用可能な履歴を使う。0.20秒は通常維持タイマーの上限であり、攻撃確定動作等を含めた実際の再判断間隔の保証ではない。',
8:'今回の照合：全域の再検査が問題になるのは壁クリック時。歩行可能な床クリックはその座標を使う。効率化は移動先補正であり、A*探索本体や経路短縮の変更による効果ではない。',
9:'今回の照合：右列は今後の計画であり、既に行動選択率や同条件の平均処理時間が計測・評価済みとは主張しない。プレイヤーの対応はプレイテストで確認する。'
};
// Retain every existing cue and source, and restore the native section formatting.
for(const [n,note] of Object.entries(additions)){
 const s=p.slides.items[Number(n)-1];
 const current=s.speakerNotes.text;
 if(typeof current!=='string')throw Error('Unexpected notes format');
 const lines=current.split(/\r?\n/),sourceIndex=lines.indexOf('Sources');
 if(lines[0]==='Notes'&&sourceIndex>=0)s.speakerNotes.text=makeSpeakerNotesParagraphs({cues:lines.slice(1,sourceIndex).filter(x=>x.trim()),sources:[...lines.slice(sourceIndex+1).filter(x=>x.trim()),note]});
 else s.speakerNotes.text=makeSpeakerNotesParagraphs({sources:[current,note]});
}
await fs.writeFile(dir+'/review-details.json',JSON.stringify(additions,null,2));
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<9;i++){
 const s=p.slides.items[i];
 const blob=await p.export({slide:s,format:'png',scale:1});
 await fs.writeFile(dir+`/after-${i+1}.png`,new Uint8Array(await blob.arrayBuffer()));
 const layout=await s.export({format:'layout'});
 await fs.writeFile(dir+`/after-${i+1}.layout.json`,await layout.text());
}
console.log('Nine slides reviewed and exported');
