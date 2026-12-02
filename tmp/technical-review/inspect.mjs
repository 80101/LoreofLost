import fs from 'node:fs/promises';
import {FileBlob,PresentationFile} from 'file:///C:/Program%20Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules/@oai/artifact-tool/dist/artifact_tool.mjs';
import {defineLayoutSlot,fillLayoutSlot,addSlideNumber} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/native_layout_slots.mjs';
import {makeSpeakerNotesParagraphs} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const dir='C:/LoreofLost/tmp/technical-review',assets='C:/LoreofLost/output/technical-presentation-assets';
const p=await PresentationFile.importPptx(await FileBlob.load(dir+'/original.pptx'));
if(p.slides.items.length!==9)throw Error('Expected nine original slides');

const info=[];
for(let i=0;i<p.slides.items.length;i++){
 const s=p.slides.items[i];
 const b=await p.export({slide:s,format:'png',scale:1});
 await fs.writeFile(dir+`/before-${i+1}.png`,new Uint8Array(await b.arrayBuffer()));
 info.push({page:i+1,shapes:s.shapes.items.map(x=>({name:x.name,id:x.id,text:x.text.toString(),position:x.position})),images:s.images.items.map(x=>({position:x.position})),notes:s.speakerNotes.text});
}
await fs.writeFile(dir+'/inspection.json',JSON.stringify(info,null,2));
console.log('Current nine slides inspected and rendered');
