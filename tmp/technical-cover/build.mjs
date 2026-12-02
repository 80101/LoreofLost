import fs from 'node:fs/promises';
import {Presentation,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
const base='C:/LoreofLost/tmp/technical-cover';
const assets='C:/LoreofLost/output/technical-presentation-assets';
const p=Presentation.create({slideSize:{width:1280,height:720}});
const master=p.masters.add('Cover master');
const layout=p.layouts.add('Lore-of-Last cover');layout.setParentLayoutId(master.id);
const title=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:74,top:209,width:565,height:104},style:{typeface:'Yu Gothic',fontSize:'49pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});
async function img(path,name,x,y,w,h,owner=s){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
function txt(name,text,x,y,w,h,size,color='#233C31',bold=false){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:size,color,bold,insets:0};return t;}
await img(assets+'/background.png','Forest and stone background',0,0,1280,720,master);
await img(assets+'/heading-frame.png','Heading frame',61,64,438,142);
txt('Panel heading','技術解説・実装紹介',101,119,350,42,'23pt','#F5F0E4',true);
fillLayoutSlot(s,title,'Lore-of-Last');
txt('Subtitle','相手の狙いを読む駆け引きを\n支える設計と実装',78,332,535,94,'26pt','#233C31',true);
txt('Technical focus','敵AIの行動選択\n判断の可視化と調整\n移動処理の最適化',80,457,510,112,'19pt','#526050');
await img('C:/LoreofLost/output/portfolio-ai/gameplay.png','Gameplay screenshot',666,227,525,308);
await img(assets+'/body-frame.png','Gameplay frame',636,172,586,440);
txt('Development environment','C++ ／ DirectX 11　個人制作',676,609,510,37,'18pt','#526050');
txt('Author school','HAL大阪 ゲーム4年制学科',80,612,570,29,'16pt','#526050');
txt('Author name','岸 倭杜',80,645,550,43,'25pt','#233C31',true);
s.speakerNotes.text='本資料では、相手の狙いを読む駆け引きを支える設計と実装について説明します。\n背景・枠：本チャットで生成した画像。\nゲーム画面：C:/LoreofLost/output/portfolio-ai/gameplay.png（既存の実機キャプチャ）。';
await(await PresentationFile.exportPptx(p)).save(base+'/candidate.pptx');
const png=await p.export({slide:s,format:'png',scale:1.5});await fs.writeFile(base+'/cover.png',new Uint8Array(await png.arrayBuffer()));
console.log('Draft saved');

