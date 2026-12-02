import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
import {makeSpeakerNotesParagraphs} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const dir='C:/LoreofLost/tmp/technical-page5',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==4)throw Error('Expected four original slides');
const master=p.masters.add('AI selection master'),layout=p.layouts.add('AI selection');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const title=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:190,top:83,width:990,height:60},style:{typeface:'Yu Gothic',fontSize:'30pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,title,'敵AIの行動選択');
function txt(name,text,x,y,w,h,pt=17,bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:`${pt}pt`,bold,color,insets:0};return t;}
txt('Subtitle','緊急時の優先順位を固定し、通常時の狙いを評価値で選択',126,153,1040,38,20);
for(const x of [94,658]){await img(s,assets+'/body-frame.png','Body frame',x,229,529,396.75);await img(s,assets+'/heading-frame.png','Heading frame',x+9,189,315,105);}
txt('Panel heading','役割分担と選択の流れ',129,232,310,31,19,true,'#F6F3EB');
txt('Panel heading','実装コード：優先判定',693,232,330,31,19,true,'#F6F3EB');
function box(name,text,x,y,w,h,fill='#F3F1E8'){const n=s.shapes.add({name,geometry:'rect',position:{left:x,top:y,width:w,height:h},fill,line:{style:'solid',fill:'#A48951',width:1.2}});txt('Flow label',text,x+12,y+8,w-24,h-12,15.5,true);return n;}
const a=box('Emergency priority','ステートマシン：緊急条件で遷移\n① 陣地ダメージの危険なら帰還\n② 牽制攻撃が命中しそうなら回避',128,298,464,100,'#E9EDE4');
txt('Normal condition','緊急条件なし',145,404,180,26,14,false,'#526050');
txt('Reevaluation timing','再判断時',392,404,160,26,14,false,'#526050');
const b=box('Utility selection','Utility AI：実行可能な候補を採点\n距離、相手の隙、HP、資源状況を評価\nAIタイプの倍率を反映し、最高点を選択',128,438,464,100);
const c=box('Adopt intent','選択した状態を保持し、移動・攻撃へ',128,556,464,36,'#E9EDE4');
s.shapes.connect(a,b,{kind:'straight',fromSide:'bottom',toSide:'top',line:{style:'solid',fill:'#526050',width:1.5},tail:{type:'triangle'}});
s.shapes.connect(b,c,{kind:'straight',fromSide:'bottom',toSide:'top',line:{style:'solid',fill:'#526050',width:1.5},tail:{type:'triangle'}});
const code=[
'// 緊急条件が成立したら、その状態を返す',
'for (const TransitionRule& transition :',
'     kEmergencyTransitions)',
'{',
'    if (transition.condition(context))',
'        return { transition.next,',
'                 transition.reason, false };',
'}',
'// 緊急条件がなければ、採点結果を採用',
'return { utilityChoice, RuleId::UtilityChoice,',
'         utilityChoice == State::Poke };'
];
code.forEach((line,i)=>txt('Source code '+i,line,690,303+i*23,471,24,14,false,line.startsWith('//')?'#64805B':'#233C31'));
txt('Code source','AiStateMachine.cpp  48–54行（コメントを補足）',690,568,470,24,12.5,false,'#526050');
txt('Reason heading','採用理由',285,619,115,28,17,true);
txt('Selection rationale','緊急時の優先順位を明確にしながら、通常行動は条件の追加や\n評価値の調整で変えられる構成にしました。',405,619,690,63,16,false,'#526050');
s.speakerNotes.text=makeSpeakerNotesParagraphs({cues:[
'採用理由はゲーム内の危険回避を確実に優先しつつ、通常時の行動傾向を評価値で調整できること。FSMが行動の目的を表す状態と緊急遷移を管理し、Utility AIが通常時の候補を比較する。攻撃モーションの進行状態は別処理。',
'図の緊急優先順位は意味上の順位。実装の配列はQThreatが先だが、QThreatは!territoryDangerを条件に含むため、同時成立時は陣地からの帰還が優先される。',
'UpdateEnemyAIは通常攻撃の発射前動作、Q予告、Q硬直中は早期returnして動作を維持する。その後に緊急回避を扱い、通常判断は維持タイマーが切れたときに行う。',
'掲載コードはEvaluateの実際の実行文を使用し、改行とコメントのみ資料向けに変更。ソースファイル自体は変更していない。',
'通常選択の設定によりAiUtility::EvaluateBehaviorとEvaluateを切り替える。EvaluateBehaviorでは行動ごとの実行可否を確認し、状況評価やタイプ倍率を反映した点数を比較する。候補配列にはContestResourceもあるが、現行EvaluateBehaviorのdefaultでは選択不可。全候補が常に選べるとは説明しない。'
],sources:[
'C:/LoreofLost/gameplay/ai/AiStateMachine.cpp:11–35 緊急条件と遷移表、45–55 Evaluate。掲載実行文は48–54。',
'C:/LoreofLost/gameplay/ai/AiStateMachine.h: 状態、Context、Decision、現在状態の保持。',
'C:/LoreofLost/gameplay/ai/BattleAiConnection.cpp:197–202、229–321 緊急判定、動作固定、再判断、Utilityの選択と状態設定。',
'C:/LoreofLost/gameplay/ai/AiUtility.cpp:264–336 EvaluateBehaviorの実行可否、採点、最大値比較。'
]});
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<p.slides.items.length;i++){const b=await p.export({slide:p.slides.items[i],format:'png',scale:1});await fs.writeFile(dir+`/slide-${i+1}.png`,new Uint8Array(await b.arrayBuffer()));}
console.log('Five slides exported');

