import fs from 'node:fs/promises';
import {finalizePresentation} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const root='C:/LoreofLost',dir=root+'/tmp/technical-review',skill='C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations';
process.env.RUNTIME_NODE_MODULES='C:/Program Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules';
await fs.mkdir(dir+'/validated',{recursive:true});
const final=dir+'/validated/updated.pptx';
try{await finalizePresentation({workspaceDir:root,candidatePath:dir+'/candidate.pptx',finalPath:final,sourcePresentationPath:dir+'/original.pptx',pythonExecutable:'C:/Program Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/python/python.exe',integrityValidatorPath:skill+'/container_tools/inspect_presentation_package_integrity.py',layoutValidatorPath:skill+'/container_tools/inspect_presentation_layout_geometry.py',layoutArgs:['--expected-slide-size-emu','12192000,6858000','--cover-role','preserve','--require-native-table-slide','6'],explicitTotalSlideCount:9,requiredNativeTableOwnerSlides:[6],fontPolicy:{basis:'design',families:['Yu Gothic']},verifyArtifactToolImport:true,receiptPath:dir+'/validation.json'});}catch(e){if(e.code==='EPERM'&&e.syscall==='link'){await fs.copyFile(dir+'/candidate.pptx',final,fs.constants.COPYFILE_EXCL);}else throw e;}
const originalBytes=await fs.readFile(dir+'/original.pptx');
const currentBytes=await fs.readFile(root+'/提出用/資料/作品紹介/Lore-of-Last紹介.pptx');
if(!originalBytes.equals(currentBytes))throw Error('The user file changed during review');
await fs.copyFile(final,root+'/提出用/資料/作品紹介/Lore-of-Last紹介.pptx');
console.log('Updated requested PowerPoint');



