import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
const dir='C:/LoreofLost/tmp/technical-page4',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==3)throw Error('Expected 3 slides');
const write=async(file,blob)=>fs.writeFile(file,new Uint8Array(await blob.arrayBuffer()));
for(let i=0;i<3;i++)await write(dir+`/before-${i+1}.png`,await p.export({slide:p.slides.items[i],format:'png',scale:1}));
function change(s,name,x,y,w,h,pt){const matches=s.shapes.items.filter(t=>t.name===name);if(!matches.length)throw Error('Missing '+name);for(const t of matches){t.position={left:x,top:y,width:w,height:h};if(pt)t.text.fontSize=pt*96/72;}}
let a=p.slides.items[0];
a.images.items[0].position={left:164,top:75,width:399,height:133};
a.images.items[1].position={left:709,top:232,width:443,height:260};
a.images.items[2].position={left:685,top:182,width:490,height:367.5};
change(a,'Panel heading',202,126,327,36,21);
change(a,'Title',185,222,490,82,43);
change(a,'Subtitle',190,337,470,85,22);
change(a,'Technical focus',192,453,455,102,17);
change(a,'Development environment',710,568,465,35,16);
change(a,'Author school',285,600,590,28,15);
change(a,'Author name',285,637,430,39,22);
for(let j=1;j<3;j++){
 const s=p.slides.items[j];change(s,'Title',190,83,990,60,30);
 const fy=j===1?204:237;
 for(let k=0;k<4;k++){const side=k>=2?1:0;const frame=k%2===0;s.images.items[k].position=frame?{left:94+side*564,top:fy,width:529,height:396.75}:{left:103+side*564,top:fy-18,width:315,height:105};}
 const heads=s.shapes.items.filter(t=>t.name==='Panel heading');if(j===2)heads[1].text='対応する技術的課題';heads.forEach((t,k)=>{t.position={left:129+k*564,top:fy+25,width:300,height:33};t.text.fontSize=19*96/72;});
 if(j===1){
  change(s,'Subtitle',126,149,1040,37,18);
  for(let i=0;i<6;i++)change(s,'Environment '+i,128,280+i*37,475,31,17);
  change(s,'Library label',128,519,470,28,16);change(s,'Libraries',128,550,474,28,15.5);
  for(const [name,y,h] of [['Scope heading game',280,29],['Scope game',318,61],['Scope heading movement',389,29],['Scope movement',426,61],['Scope heading tools',477,29],['Scope tools',514,61]])change(s,name,692,y,470,h,name.includes('heading')?17:16);
  change(s,'Asset scope',285,638,780,44,14.5);
 }else{
  change(s,'Subtitle',126,147,1040,40,21);change(s,'Concept definition',126,193,1030,35,16);
  for(let i=0;i<3;i++){const y=310+i*99;change(s,'Experience heading '+i,128,y,475,29,17);change(s,'Experience explanation '+i,128,y+36,475,60,16);change(s,'Challenge heading '+i,692,y,475,29,17);change(s,'Challenge explanation '+i,692,y+36,475,60,16);}
  change(s,'Development objective',285,646,790,38,14.5);
 }
}
const master=p.masters.add('Processing structure master');const layout=p.layouts.add('Processing structure');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const slot=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:190,top:83,width:990,height:60},style:{typeface:'Yu Gothic',fontSize:'30pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,slot,'処理の全体構成');
function txt(name,text,x,y,w,h,size='17pt',bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:size,color,bold,insets:0};return t;}
txt('Subtitle','BattleSceneが対戦状態を保持し、判断・実行・結果確定を接続',126,153,1045,38,'20pt');
txt('Player input route','プレイヤー入力：移動先・攻撃指示を、AIの行動選択を介さず実行処理へ渡す',128,214,1035,34,'16pt',false,'#526050');
function node(x,title,body){const n=s.shapes.add({name:title,geometry:'rect',position:{left:x,top:277,width:224,height:174},fill:'#F6F3EB',line:{style:'solid',fill:'#A48951',width:1.6}});txt('Panel heading',title,x+14,292,200,34,'20pt',true);txt('Node explanation',body,x+14,339,198,104,'15.5pt',false,'#354A3B');return n;}
const n1=node(116,'① 観測','位置・攻撃状態等を\n時刻付きで記録\n過去の観測を参照');
const n2=node(391,'② 行動選択','Utility AIで採点\n緊急条件を優先\n狙い・目的地を決定');
const n3=node(666,'③ 移動・攻撃','経路に沿って移動\n攻撃段階を更新\n発射時に矢を生成');
const n4=node(941,'④ 命中・確定','接触をイベント化\n命中時刻順に処理\nHP・資源数を反映');
for(const [from,to] of [[n1,n2],[n2,n3],[n3,n4]])s.shapes.connect(from,to,{kind:'straight',fromSide:'right',toSide:'left',line:{style:'solid',fill:'#526050',width:2},tail:{type:'triangle',width:'med',length:'med'}});
txt('Observation data','観測データ',320,252,142,25,'14pt',false,'#526050');
txt('Plan data','行動計画',598,252,120,25,'14pt',false,'#526050');
txt('Attack data','位置・発射情報',855,252,160,25,'14pt',false,'#526050');
const state=s.shapes.add({name:'Battle state feedback',geometry:'rect',position:{left:392,top:520,width:495,height:68},fill:'#E9EDE4',line:{style:'solid',fill:'#A48951',width:1.4}});
txt('Panel heading','更新された対戦状態を次の判断へ',409,529,460,28,'17pt',true);
txt('Feedback values','位置・攻撃状態・HP・資源数・勝敗',409,561,460,26,'15pt',false,'#526050');
s.shapes.connect(n4,state,{kind:'elbow',fromSide:'bottom',toSide:'right',line:{style:'solid',fill:'#526050',width:1.6},tail:{type:'triangle',width:'med',length:'med'}});
s.shapes.connect(state,n1,{kind:'elbow',fromSide:'left',toSide:'bottom',line:{style:'solid',fill:'#526050',width:1.6},tail:{type:'triangle',width:'med',length:'med'}});
txt('Diagram qualification','役割とデータの関係を示す図です。厳密な関数呼出順はノートを参照。',285,645,790,44,'14.5pt',false,'#526050');
s.speakerNotes.text='実装根拠：gameplay/battle/BattleMatchFlow.cppの対戦更新はProcessBattleCommands→UpdateSpacingMatch→UpdateBattleActors→UpdateBattleAttackRequests→ResolveCombatFrame。UpdateSpacingMatch内でQ進行・AI判断・Q発射等を処理するため、図は厳密な逐次呼出順ではなく責務とデータの関係を示す。観測履歴はgameplay/ai/BattleAiConnection.cpp、選択はAiUtility・AiStateMachine、通常矢とQの接触判定・CombatEventの時刻順確定はBattleCombat.cpp。HP等には現在値を参照するものもあり、対戦状態の全情報を遅延させる設計ではない。命中処理は資源世代も照合し、取得・HP0で決着を確定する。';
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<4;i++)await write(dir+`/slide-${i+1}.png`,await p.export({slide:p.slides.items[i],format:'png',scale:1}));
console.log('Four slides exported');

