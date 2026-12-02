import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
const dir='C:/LoreofLost/tmp/technical-page3',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==2)throw Error('Expected two existing slides');
const write=async(file,blob)=>fs.writeFile(file,new Uint8Array(await blob.arrayBuffer()));
for(let i=0;i<2;i++)await write(dir+`/before-${i+1}.png`,await p.export({slide:p.slides.items[i],format:'png',scale:1}));
const master=p.masters.add('Concept body master');const layout=p.layouts.add('Experience and technical challenges');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const slot=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:77,top:72,width:1070,height:64},style:{typeface:'Yu Gothic',fontSize:'32pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,slot,'コンセプトと技術的な課題');
function txt(name,text,x,y,w,h,size='18pt',bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{fill:'none',width:0,style:'solid'}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:size,color,bold,insets:0};return t;}
txt('Subtitle','相手の狙いを読み、有利な状況をつくる「スペーシング」',80,147,1120,40,'23pt',true);
txt('Concept definition','相手の狙いを予測し、移動や攻撃を選ぶことで、その読みを行動に移す体験を目指しました。',80,195,1110,35,'17pt',false,'#526050');
for(const x of [51,649]){await img(s,assets+'/body-frame.png','Content frame',x,236,574,430);await img(s,assets+'/heading-frame.png','Section frame',x+6,220,338,110);}
txt('Panel heading','目指すプレイヤー体験',88,263,300,35,'20pt',true,'#F5F0E4');
txt('Panel heading','実現に必要な技術的課題',686,263,315,35,'19pt',true,'#F5F0E4');
const left=[['① 相手の狙いを読む','動きや状況を手掛かりに、\n次に何を狙っているかを予測する。'],['② 読みを行動に移す','接近・後退・攻撃を選び、\n自分に有利な状況をつくる。'],['③ 相手に合わせて戦い方を変える','相手の行動傾向を捉え、\n自分の立ち回りを調整する。']];
const right=[['状況が行動に表れる判断','距離・攻撃の隙・資源状況を比較し、\n緊急条件を優先して行動を選択する。'],['反応・判断維持と移動の応答性','AIの即時反応や過度な判断変更を抑え、\nプレイヤーの移動指示には速やかに応答する。'],['行動傾向を調整・検証できる構成','評価倍率を調整できるようにし、\n評価値と実際の挙動を確認する。']];
for(let i=0;i<3;i++){const y=321+i*103;txt('Experience heading '+i,left[i][0],91,y,500,32,'18pt',true);txt('Experience explanation '+i,left[i][1],91,y+39,500,61,'17pt',false,'#526050');txt('Challenge heading '+i,right[i][0],689,y,500,32,'18pt',true);txt('Challenge explanation '+i,right[i][1],689,y+39,500,61,'17pt',false,'#526050');}
txt('Development objective','各体験に必要な条件を整理し、敵AI・調整環境・移動処理の設計へ落とし込みました。',89,667,1110,28,'16pt',false,'#526050');
s.speakerNotes.text='左の①〜③と右の技術的課題を対応させ、次ページ以降で設計・実装・検証の根拠を説明する。即時反応は敵AIの情報参照、移動指示への応答性はプレイヤー操作を指し、異なる目的で管理する。相手の傾向の調整と検証はUtility AIの評価倍率・ImGuiの表示機能に対応する。';
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<3;i++)await write(dir+`/slide-${i+1}.png`,await p.export({slide:p.slides.items[i],format:'png',scale:1}));
console.log('Three slides exported');
