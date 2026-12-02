import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
import {makeSpeakerNotesParagraphs} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const dir='C:/LoreofLost/tmp/technical-page7',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==6)throw Error('Expected six original slides');
const master=p.masters.add('AI timing master'),layout=p.layouts.add('AI timing');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const title=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:190,top:83,width:990,height:60},style:{typeface:'Yu Gothic',fontSize:'30pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,title,'AIの反応と行動の一貫性');
function txt(name,text,x,y,w,h,pt=17,bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:`${pt}pt`,bold,color,insets:0};return t;}
txt('Subtitle','過去の観測で反応し、選んだ狙いと目的地を一定時間維持',126,153,1040,38,20);
for(const x of [94,658]){await img(s,assets+'/body-frame.png','Body frame',x,229,529,396.75);await img(s,assets+'/heading-frame.png','Heading frame',x+9,189,315,105);}
txt('Panel heading','観測と判断の時間軸',129,232,330,31,18,true,'#F6F3EB');
txt('Panel heading','実装コード：履歴と維持',693,232,330,31,18,true,'#F6F3EB');
function rect(name,x,y,w,h,fill,line='#A48951'){return s.shapes.add({name,geometry:'rect',position:{left:x,top:y,width:w,height:h},fill,line:{style:'solid',fill:line,width:1}});}
txt('Observation heading','観測遅延：どの時点の情報を使うか',129,292,465,29,16,true);
txt('Observation storage','時刻付き履歴（std::deque）',140,324,322,25,14,false,'#526050');
const samples=[156,232,308,384,460,536].map((x,i)=>rect('Observation sample '+i,x,359,8,8,i===2?'#233C31':'#BAC5B2','#526050'));
s.shapes.connect(samples[0],samples[5],{kind:'straight',fromSide:'right',toSide:'left',line:{style:'solid',fill:'#526050',width:1.4},tail:{type:'triangle'}});
const old=rect('Reaction target',308,348,1,2,'none','none'),now=rect('Current time',543,348,1,2,'none','none');
s.shapes.connect(now,old,{kind:'straight',fromSide:'left',toSide:'right',line:{style:'solid',fill:'#A48951',width:1.4},tail:{type:'triangle'}});
txt('Reaction interval','反応時間',382,322,150,25,14,false,'#7A663F');
txt('Past observation','過去を参照',263,377,160,26,14,true);
txt('Present label','現在',515,377,75,26,14);
txt('Observation selection','「現在 − 反応時間」以前の最新履歴を参照',140,400,454,24,13.5,false,'#526050');
txt('Commitment heading','判断維持：いつ狙いを選び直すか',129,433,465,28,16,true);
const bands=[['撤退を維持',140,168,'#E1E8DA'],['再判断',308,100,'#CFD9C3'],['攻撃を維持',408,168,'#E1E8DA']];
for(const [label,x,w,fill] of bands){rect('Intent band '+label,x,472,w,35,fill);txt('Intent band label',label,x+10,478,w-20,27,14.5,true);}
txt('Commitment duration','タイマー満了後に再判断\n3タイプの通常判断維持は最大0.20秒',140,514,450,43,13.5,false,'#526050');
txt('Commitment exceptions','緊急判断は維持に割込み。\n発射前動作やQの予告・硬直は固定。',140,559,452,39,12.5,false,'#526050');
const code=[
'// 「現在－反応時間」以前の履歴を選ぶ',
'while (m_aiObservations.size() > 1 &&',
'    m_aiObservations[1].time <=',
'        m_aiTime - m_spacingSettings.aiReaction)',
'    m_aiObservations.pop_front();',
'const AIObservation& observed =',
'    m_aiObservations.front();',
'',
'// 3タイプの通常判断維持は最大0.20秒',
'if (behaviorEnabled)',
'    m_aiIntentRemaining =',
'        (std::min)(m_aiIntentRemaining,0.20f);'
];
code.forEach((line,i)=>txt('Source code '+i,line,690,290+i*21,472,24,13.5,false,line.startsWith('//')?'#64805B':'#233C31'));
txt('Code source','BattleAiConnection.cpp  43–46行／359行\n実行文を抜粋し、改行・コメントを調整',690,557,472,39,11.5,false,'#526050');
txt('Purpose heading','実装の目的',285,632,145,28,17,true);
txt('Purpose explanation','即時反応と細かな狙いの変更を抑え、相手の行動を読んで\n対応できる余地をつくります。',450,632,660,58,16,false,'#526050');
s.speakerNotes.text=makeSpeakerNotesParagraphs({cues:[
'観測遅延と判断維持は独立した時間制御。前者は判断に使う入力の時刻、後者は行動の目的と目的地を更新する間隔を扱う。時間軸の帯は概念図であり、特定プレイの計測結果ではない。',
'AIObservationには位置、攻撃状態、Q方向や識別番号、資源情報などを時刻付きで保存する。次の履歴が現在時刻から反応時間を引いた時刻以前なら先頭を削除し、先頭を参照する。開始直後に十分な履歴がない場合は最も古い利用可能な履歴を使う。',
'プレイヤーHP、資源取得数などには現在値を読むものもある。全ての対戦情報を遅延させる構成ではない。',
'm_aiIntentRemainingを毎フレーム減算し、0以下のとき通常行動の採点と目的地決定を行う。3タイプではaiCommitmentに設定した値を最大0.20秒へ制限する。撤退時は攻撃クールダウン残り時間によってさらに短くなる場合がある。Q発動と回避は個別の維持時間を使う。',
'通常の判断維持中でもQ脅威なら回避し、陣地危険ならタイマーを0にして帰還へ切り替える。ただし通常攻撃の発射前動作、Qの予告、Q硬直中は先にreturnし、選択済みの動作と予告方向を保護する。Q回避後は相手Qの硬直を観測すると維持を解除する。',
'掲載コードは43–46行と359行の実行文を抜粋。意味を変えずに改行とコメントのみ資料向けに調整し、ゲームソースは変更しない。'
],sources:[
'C:/LoreofLost/gameplay/ai/BattleAiConnection.cpp:34–46 観測追加と履歴選択、35行タイマー減算。',
'C:/LoreofLost/gameplay/ai/BattleAiConnection.cpp:228–239 動作固定と陣地危険、284–298 回避の維持と通常再判断、353–359 通常維持時間の設定。',
'C:/LoreofLost/gameplay/ai/BattleAiConnection.cpp:363–444 再判断時の目的地更新と計画の実行への接続。',
'C:/LoreofLost/scene/BattleScene.h:181以降 AIObservation、319行 std::deque<AIObservation>。'
]});
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<p.slides.items.length;i++){const b=await p.export({slide:p.slides.items[i],format:'png',scale:1});await fs.writeFile(dir+`/slide-${i+1}.png`,new Uint8Array(await b.arrayBuffer()));}
console.log('Seven slides exported');

