import fs from 'node:fs/promises';
import {finalizePresentation} from 'file:///C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations/container_tools/artifact_tool_utils.mjs';
const root='C:/LoreofLost';const skill='C:/Users/G8010/.codex/plugins/cache/openai-primary-runtime/presentations/26.1130.11929/skills/presentations';
process.env.RUNTIME_NODE_MODULES='C:/Program Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/node/node_modules';
const candidate=root+'/tmp/technical-cover/candidate.pptx',final=root+'/提出用/資料/作品紹介のLore-of-Last紹介.pptx';
try {
 await finalizePresentation({workspaceDir:root,candidatePath:candidate,finalPath:final,pythonExecutable:'C:/Program Files/WindowsApps/OpenAI.CodexPrimaryRuntime.v26-1130-1169-0_26.1130.1169.0_x64__3k8sg7r9htsxt/dependencies/python/python.exe',integrityValidatorPath:skill+'/container_tools/inspect_presentation_package_integrity.py',layoutValidatorPath:skill+'/container_tools/inspect_presentation_layout_geometry.py',layoutArgs:['--expected-slide-size-emu','12192000,6858000','--cover-role','cover'],explicitTotalSlideCount:1,requiredNativeTableOwnerSlides:[],fontPolicy:{basis:'design',families:['Yu Gothic']},verifyArtifactToolImport:true,receiptPath:root+'/tmp/technical-cover/validation.json'});
} catch(e) {
 if(e.code==='EPERM' && e.syscall==='link') {
  // All validation steps precede the final hard-link operation. Copy the checked bytes when Windows disallows hard links.
  await fs.copyFile(candidate,final,fs.constants.COPYFILE_EXCL);
  await fs.writeFile(root+'/tmp/technical-cover/copy-fallback.json',JSON.stringify({reason:'hard-link unsupported',validatedCandidate:candidate,final},null,2));
 } else throw e;
}
console.log('Saved '+final);
