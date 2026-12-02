import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
const dir='C:/LoreofLost/tmp/technical-page2',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==1)throw Error('Expected only existing cover');
const write=async(file,blob)=>fs.writeFile(file,new Uint8Array(await blob.arrayBuffer()));
await write(dir+'/cover-before.png',await p.export({slide:p.slides.items[0],format:'png',scale:1}));
const master=p.masters.add('Technical body master');const layout=p.layouts.add('Overview and scope');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const slot=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:77,top:72,width:1040,height:64},style:{typeface:'Yu Gothic',fontSize:'32pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,slot,'作品概要・開発範囲');
function txt(name,text,x,y,w,h,size='18pt',bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{fill:'none',width:0,style:'solid'}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:size,color,bold,insets:0};return t;}
txt('Subtitle','1対1の読み合いを題材にしたトップダウン型3Dアクション',80,146,1100,37,'20pt',false,'#526050');
for(const x of [51,649]){await img(s,assets+'/body-frame.png','Content frame',x,201,574,430);await img(s,assets+'/heading-frame.png','Section frame',x+6,185,338,110);}
txt('Panel heading','制作環境',88,228,270,35,'22pt',true,'#F5F0E4');
txt('Panel heading','担当した設計・実装',686,228,295,35,'21pt',true,'#F5F0E4');
const rows=['制作形態：1人（個人制作）','対象環境：Windows x64','開発言語：C++20','描画API：DirectX 11','開発環境：Visual Studio 2022','ツールセット：MSVC v143'];
rows.forEach((t,i)=>txt('Environment '+i,t,91,290+i*39,495,34,'18pt'));
txt('Library label','主な利用ライブラリ',91,544,490,28,'16pt',true);
txt('Libraries','DirectXTK、Assimp、Dear ImGui',91,575,505,27,'16pt',false,'#526050');
txt('Scope heading game','ゲーム固有の設計・実装',689,290,485,30,'18pt',true);
txt('Scope game','勝利条件、攻撃・資源獲得の処理、\n敵AIの行動選択',689,330,480,63,'17pt',false,'#526050');
txt('Scope heading movement','移動処理の改善',689,390,485,30,'18pt',true);
txt('Scope movement','移動先補正、A*による経路生成、\n壁クリック時の応答改善',689,429,480,63,'17pt',false,'#526050');
txt('Scope heading tools','調整・検証環境',689,495,485,30,'18pt',true);
txt('Scope tools','ImGuiでの評価値表示・倍率調整、\n移動処理の実行時間の計測',689,534,480,63,'17pt',false,'#526050');
txt('Asset scope','モデル・音源等は外部素材を利用し、ゲーム固有の処理と区別して紹介します。',90,655,1105,30,'16pt',false,'#526050');
s.speakerNotes.text='制作情報：LoreofLost.vcxproj（C++20、v143）、packaging/README-Development.txt（Visual Studio 2022、Windows x64）、third_party/README.txt（DirectXTK、Assimp、Dear ImGui）。担当範囲は本会話で確認した制作内容と現行実装に基づく。個々の外部素材の出典は各素材のクレジットを参照。';
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<p.slides.items.length;i++)await write(dir+`/slide-${i+1}.png`,await p.export({slide:p.slides.items[i],format:'png',scale:1}));
console.log('Two slides exported');

