import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
import {makeSpeakerNotesParagraphs} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const dir='C:/LoreofLost/tmp/technical-page9',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==8)throw Error('Expected eight original slides');
const master=p.masters.add('Lessons and next steps master'),layout=p.layouts.add('Lessons and next steps');layout.setParentLayoutId(master.id);
async function img(owner,path,name,x,y,w,h){const b=await fs.readFile(path);owner.images.add({name,blob:b.buffer.slice(b.byteOffset,b.byteOffset+b.byteLength),contentType:'image/png',fit:'contain',position:{left:x,top:y,width:w,height:h}});}
await img(master,assets+'/background.png','Forest background',0,0,1280,720);
addSlideNumber(master,{position:{left:1138,top:21,width:86,height:35},style:{typeface:'Yu Gothic',fontSize:'18pt',color:'#233C31',alignment:'center',insets:0}});
const title=defineLayoutSlot(layout,{name:'Title',type:'title',index:0,position:{left:190,top:83,width:990,height:60},style:{typeface:'Yu Gothic',fontSize:'30pt',bold:true,color:'#233C31',insets:0}});
const s=p.slides.add({layoutId:layout.id});fillLayoutSlot(s,title,'制作を通じて得た学びと今後の課題');
function txt(name,text,x,y,w,h,pt=17,bold=false,color='#233C31'){const t=s.shapes.add({name,geometry:'textbox',position:{left:x,top:y,width:w,height:h},fill:'none',line:{style:'solid',fill:'none',width:0}});t.text=text;t.text.style={typeface:'Yu Gothic',fontSize:`${pt}pt`,bold,color,insets:0};return t;}
txt('Subtitle','体験を支える制御の設計から、調整と検証の仕組みへ',126,153,1040,38,20);
for(const x of [94,658]){await img(s,assets+'/body-frame.png','Body frame',x,229,529,396.75);await img(s,assets+'/heading-frame.png','Heading frame',x+9,189,315,105);}
txt('Panel heading','実装と改善から得た学び',129,232,330,31,18,true,'#F6F3EB');
txt('Panel heading','今後改善したい点',693,232,330,31,19,true,'#F6F3EB');
const lessons=[
['① 体験を制御条件へ落とし込む','観測遅延と判断維持を分け、\n体験の狙いを時間制御へ落とし込みました。'],
['② 判断の根拠を見える形にする','評価点と選択理由を表示し、行動の原因を\n条件や倍率から確認できる環境を整えました。'],
['③ 負荷の発生箇所を分けて改善する','補正と経路探索を切り分け、繰り返す検査を\n事前計算へ移す改善方法を学びました。']
];
const next=[
['① 読み合いの成立を検証する','行動選択率や勝利条件の達成率を集計し、\n相手に応じた立ち回りが生まれるか検証します。'],
['② 調整後の比較ケースを拡充する','同じ観測条件での比較ケースを増やし、\n倍率変更後も緊急判断や反撃条件を確認します。'],
['③ 同じ条件で処理時間を比較する','マップ・開始位置・クリック位置をそろえて\n反復測定し、平均・最大処理時間を比較します。']
];
for(let i=0;i<3;i++){const y=291+i*103;for(const [x,items,side] of [[129,lessons,'Learning'],[693,next,'Next step']]){txt('Panel heading',items[i][0],x,y,470,29,16.5,true);txt(side+' explanation '+i,items[i][1],x,y+34,470,69,15.5,false,'#526050');}}
txt('Policy heading','今後の方針',285,632,145,28,17,true);
txt('Development policy','目指す体験と実装を結び付け、挙動と計測結果を根拠に\n改善を続けます。',450,632,660,58,16,false,'#526050');
s.speakerNotes.text=makeSpeakerNotesParagraphs({cues:[
'このページの左列は今回の制作内容を振り返った学び、右列は今後行う改善と検証の方針。右列に記したプレイテスト、行動選択率・勝利条件達成率の集計、同条件での平均時間比較は、この資料内で既に完了した実績として扱わない。',
'観測遅延、判断維持、攻撃動作固定を別々に設計した経験を、体験の要件を具体的な制御条件へ落とし込む学びとして整理した。次の検証では数値だけで読み合いの成立を判断せず、プレイヤーが相手の傾向を把握して立ち回りを変えられるかを確認する。',
'AI評価点・選択理由・診断情報の可視化と個性倍率UIは実装済み。今後の比較ケースの拡充は、既存の検証やテストが無いという意味ではなく、倍率変更時の確認条件を増やし継続的に比較する方針。',
'壁クリック改善は移動先補正の事前計算とキャッシュ再利用。経路探索・短縮とは分けて計測できる。現状のUIは直近値と最大値を表示するため、同条件での反復測定・平均値の集計を今後の検証として挙げた。',
'学びは制作経験の総括案として文章化したものであり、外部評価や定量的な効果が確認されたと主張していない。'
],sources:[
'本資料5–7ページ：緊急遷移、通常採点、個性倍率、可視化と調整、観測遅延と判断維持。',
'C:/LoreofLost/gameplay/ai/BattleAiConnection.cpp:34–46、228–359 観測・動作固定・判断維持。',
'C:/LoreofLost/settings/BattleSettingsEditor.cpp:341–371 個性調整、468–500 評価点と診断、200–209 移動処理の直近・最大時間。',
'本資料8ページ、C:/LoreofLost/docs/WallClickOptimization.md：改善対象、キャッシュと事前計算、計測・比較機能。'
]});
await(await PresentationFile.exportPptx(p)).save(dir+'/candidate.pptx');
for(let i=0;i<p.slides.items.length;i++){const b=await p.export({slide:p.slides.items[i],format:'png',scale:1});await fs.writeFile(dir+`/slide-${i+1}.png`,new Uint8Array(await b.arrayBuffer()));}
console.log('Nine slides exported');
