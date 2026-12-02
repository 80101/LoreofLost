import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
import {makeSpeakerNotesParagraphs} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const dir='C:/LoreofLost/tmp/technical-page6',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==5)throw Error('Expected five original slides');
const master=p.masters.add('AI personality master'),layout=p.layouts.add('AI personality');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const title=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:190,top:83,width:990,height:60},style:{typeface:'Yu Gothic',fontSize:'30pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,title,'AIの個性と調整');
function txt(name,text,x,y,w,h,pt=17,bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:`${pt}pt`,bold,color,insets:0};return t;}
txt('Subtitle','同じ評価処理を共有し、6項目の倍率で行動傾向を調整',126,153,1040,38,20);
for(const x of [94,658]){await img(s,assets+'/body-frame.png','Body frame',x,229,529,396.75);await img(s,assets+'/heading-frame.png','Heading frame',x+9,189,315,105);}
txt('Panel heading','タイプ別の初期倍率',129,232,310,31,19,true,'#F6F3EB');
txt('Panel heading','評価への反映と調整',693,232,310,31,19,true,'#F6F3EB');
const values=[['項目','追撃型','資源型','迎撃型'],['攻め込み','1.4','0.7','0.6'],['追撃','1.6','0.5','0.5'],['資源優先','0.7','1.6','1.0'],['迎撃','0.7','0.9','1.6'],['安全優先','0.8','1.0','1.2'],['Q使用積極性','1.2','1.0','1.2']];
const table=s.tables.add({rows:7,columns:4,left:128,top:286,width:464,height:210,columnWidths:[152,104,104,104],values});
table.borders.assign({style:'solid',fill:'#B4AE96',width:0.6});
for(let r=0;r<7;r++){table.rows[r].height=30;for(let c=0;c<4;c++){const cell=table.getCell(r,c);cell.fill=r===0?'#E1E8DA':'#F6F3EB';cell.text.style={typeface:'Yu Gothic',fontSize:'14pt',color:'#233C31',bold:r===0,alignment:c===0?'left':'center',insets:4};}}
for(const [r,c] of [[1,1],[2,1],[3,2],[4,3]]){table.getCell(r,c).fill='#DCE7D2';table.getCell(r,c).text.bold=true;}
txt('Pursuit tendency','追撃型：接近し、下がる相手を追いやすい',129,529,468,26,14.5);
txt('Resource tendency','資源型：通常攻撃とQで資源取得を優先',129,553,468,26,14.5);
txt('Intercept tendency','迎撃型：相手の接近や攻撃後の隙を狙う',129,577,468,26,14.5);
const code=[
'// 相手の隙には迎撃倍率で攻撃を加点',
'if(counter || contest)',
'    score.value+=0.45f*b.intercept;',
'',
'// Q使用積極性が高いほどコストを下げる',
'const float qCost=0.18f/b.qUse;'
];
code.forEach((line,i)=>txt('Source code '+i,line,690,300+i*23,472,24,14,false,line.startsWith('//')?'#64805B':'#233C31'));
txt('Code source','AiUtility.cpp  310行／277行（コメントを補足）',690,445,475,24,12,false,'#526050');
txt('Panel heading','調整と確認の流れ',690,477,470,30,17,true);
const labels=['① ImGuiで倍率を変更（0.5～2.0倍）','② 評価点・選択理由と実際の挙動を確認','③ 「対戦設定を保存」で次回起動へ引継ぎ'];
labels.forEach((t,i)=>txt('Adjustment step '+i,t,690,516+i*27,474,28,14.5));
txt('Effect heading','体験への狙い',285,625,150,28,17,true);
txt('Design aim','行動傾向を手掛かりに、相手に合わせて立ち回りを変える\n読み合いを目指しました。',450,625,660,59,16,false,'#526050');
s.speakerNotes.text=makeSpeakerNotesParagraphs({cues:[
'表はBehaviorPresetが返す初期倍率であり、ユーザーが保存した現在値の実測表示ではない。列は追撃型0、資源型1、迎撃型2。項目順はengage、pursue、resource、intercept、safety、qUse。',
'6項目は同じ評価処理の入力。すべての行動の最終点へ一律に掛ける設計ではない。攻め込みと追撃は射程外からの接近に使い、迎撃は反撃時の攻撃加点にも使う。安全優先は撤退価値とQ中の反撃リスクに反映する。Q使用積極性は消費コストを下げ、発動条件を解除するものではない。',
'counterは攻撃の発射が相手の隙に間に合う状況、contestは相手が資源へ通常攻撃を準備している状況。掲載コードは異なる位置の実行文を抜粋。277行のqCostと310行の迎撃加点を説明順に並べ、コメントのみ資料用に補足した。ゲームのソースは変更しない。',
'ImGuiでは個性別の倍率を保持し、変更時に判断維持タイマーを0にして評価結果を無効化する。攻撃動作固定の制約を守った次の判断で反映する。個性切替は保存値を復元し、プリセット適用ボタンだけが値を上書きする。',
'倍率は有限な0.5～2.0へ制限。タイプごとの設定は対戦設定を保存すると次回起動で復元する。緊急の陣地帰還とQ回避は通常採点より優先される。'
],sources:[
'C:/LoreofLost/gameplay/ai/AiUtility.h:18–31 Behaviorの6項目とタイプ番号。',
'C:/LoreofLost/gameplay/ai/AiUtility.cpp:254–262 BehaviorPresetの初期値、264–336 EvaluateBehavior、277行Qコスト、310行迎撃の攻撃加点、338以降CanCounter。',
'C:/LoreofLost/settings/BattleSettingsEditor.cpp:341–371 個性別倍率UIと変更時の再判断、468–500 評価点表示、320–322 狙い表示、760以降保存ボタン。',
'C:/LoreofLost/settings/BattleSettings.h:187–189、BattleSettingsStorage.cpp:342–351と728–731 タイプ別の保存と復元。'
]});
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<p.slides.items.length;i++){const b=await p.export({slide:p.slides.items[i],format:'png',scale:1});await fs.writeFile(dir+`/slide-${i+1}.png`,new Uint8Array(await b.arrayBuffer()));}
console.log('Six slides exported');

