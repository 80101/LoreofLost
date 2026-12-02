import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
import {makeSpeakerNotesParagraphs} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const dir='C:/LoreofLost/tmp/technical-page8',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==7)throw Error('Expected seven original slides');
const master=p.masters.add('Pathfinding master'),layout=p.layouts.add('Pathfinding');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const title=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:190,top:83,width:990,height:60},style:{typeface:'Yu Gothic',fontSize:'30pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,title,'経路探索と移動処理の改善');
function txt(name,text,x,y,w,h,pt=17,bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:`${pt}pt`,bold,color,insets:0};return t;}
txt('Subtitle','壁クリック時の移動先補正を事前計算で軽くし、A*で経路を生成',126,153,1040,38,19);
for(const x of [94,658]){await img(s,assets+'/body-frame.png','Body frame',x,229,529,396.75);await img(s,assets+'/heading-frame.png','Heading frame',x+9,189,315,105);}
txt('Panel heading','移動先の補正と経路生成',129,232,330,31,18,true,'#F6F3EB');
txt('Panel heading','実装コードと改善の要点',693,232,330,31,18,true,'#F6F3EB');
function box(name,title,body,y,fill='#F3F1E8'){const n=s.shapes.add({name,geometry:'rect',position:{left:136,top:y,width:448,height:65},fill,line:{style:'solid',fill:'#A48951',width:1.2}});txt('Panel heading',title,149,y+6,423,26,15.5,true);txt('Flow description',body,149,y+35,423,25,13.5,false,'#526050');return n;}
const a=box('Precomputation','ロード時：通行可能な領域を事前計算','安全なセル・隣接接続・連結領域を保持',288,'#E9EDE4');
const b=box('Goal correction','クリック時：壁内の移動先を補正','到達できる領域の候補を距離下限順に精査',368);
const c=box('A star route','A*：補正した移動先まで経路を探索','f = g + h が小さい候補から探索を進める',448);
const d=box('Path smoothing','経路短縮：直線で通れる区間を接続','身体半径で通行可否を確認し、SetPathへ',528);
for(const [from,to] of [[a,b],[b,c],[c,d]])s.shapes.connect(from,to,{kind:'straight',fromSide:'bottom',toSide:'top',line:{style:'solid',fill:'#526050',width:1.5},tail:{type:'triangle'}});
const code=[
'// A*：移動コスト＋目標までの推定距離',
'n->gCost = newG;',
'n->hCost = GetDistance(n, goal);',
'n->fCost = n->gCost + n->hCost;',
'',
'// 距離下限順に並べた候補を検査する',
'// 最良候補を改善できなければ終了',
'if(candidate.lowerBound>distance+.0001f)',
'    break;'
];
code.forEach((line,i)=>txt('Source code '+i,line,690,291+i*22,472,24,14,false,line.startsWith('//')?'#64805B':'#233C31'));
txt('Code source','AStar.cpp  105–107行\nBattleWallClickCache.h  93行（コメントを補足）',690,497,472,40,11.5,false,'#526050');
txt('Before optimization','改善前：クリックごとに全域の安全性を検査',690,545,475,25,14,false,'#526050');
txt('After optimization','改善後：安全接続と位置の確認結果を再利用',690,575,475,25,14,true);
txt('Validation heading','確認方法',285,632,145,28,17,true);
txt('Validation explanation','補正と経路探索・短縮の処理時間を別々に計測し、\n事前計算のON／OFFで比較できるようにしました。',450,632,660,58,16,false,'#526050');
s.speakerNotes.text=makeSpeakerNotesParagraphs({cues:[
'課題は壁クリック時の移動先補正で、毎回安全なセルや隣接区間を全域検査していたこと。A*自体の最適化によって改善したと説明しない。図はプレイヤーの移動処理の責務を示す。ロード時の事前計算は毎クリック実行する工程ではない。',
'PrepareWallClickCacheで各セル中心の床と身体を含む安全性、隣接接続、連結領域を生成する。地形・グリッド・身体半径が同一なら再利用し、変更時は入力前に再生成する。',
'通常の歩行可能なクリックは元の座標を使う。壁クリックでは現在位置から周囲3×3への実座標の安全接続を調べ、到達領域内の候補をクリック位置への距離下限順に並べる。候補数で固定的に打ち切らず、残りの候補が現在の最良距離を改善できない場合のみ終了する。',
'任意座標の安全判定結果はfloatのビット列をキーとして再利用する。65,536件に達した場合は新規登録のみ止め、クリック中の一括解放を避ける。候補の精密補正には従来と同じ通行条件を使う。',
'AStar::FindPathはオープンリストからfCostが最小のノードを線形走査で選ぶ。gCostは開始からの累積距離、hCostは目標までのXZユークリッド距離。経路復元後、SmoothPathが身体半径を考慮したIsLineWalkableで経路を短縮する。終点は床と身体の安全性を確認した実座標へ接続する。',
'掲載実行文はAStar.cpp105–107行とBattleWallClickCache.h93行の抜粋。改行とコメントのみ資料向けに調整し、ゲームソースは変更していない。',
'補正計算は同じ更新内で完了し、新しい入力待ち行列やフレーム分割は追加していない。ただし攻撃確定動作中の移動指示は既存の動作保護に従って実行が保留される。',
'処理時間の比較UIは補正と経路探索・短縮のlast/peak msを別々に表示する。呼び出しには追跡や配置も含まれる。この資料には実測改善値を掲載しておらず、一定のフレーム時間や改善率を保証しない。'
],sources:[
'C:/LoreofLost/system/navigation/AStar.cpp:8–130 同期A*、49–56 最小f候補、105–107 掲載コスト計算、132–139 距離。',
'C:/LoreofLost/gameplay/battle/BattleMovement.cpp:15–107 経路生成と実座標終点、110–153 経路短縮、228–276 キャッシュ構築、283–314 移動先補正。',
'C:/LoreofLost/gameplay/battle/BattleWallClickCache.h:Build、Prepare、Resolve、93行 距離下限による終了判定。',
'C:/LoreofLost/scene/BattleScene.cpp:1715 ロード時の構築、gameplay/battle/BattleMatchFlow.cpp:192 入力前の更新確認。',
'C:/LoreofLost/settings/BattleSettingsEditor.cpp:200付近 壁クリック処理時間とON/OFF比較、docs/WallClickOptimization.md 改善対象と検証上の範囲。'
]});
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<p.slides.items.length;i++){const b=await p.export({slide:p.slides.items[i],format:'png',scale:1});await fs.writeFile(dir+`/slide-${i+1}.png`,new Uint8Array(await b.arrayBuffer()));}
console.log('Eight slides exported');
