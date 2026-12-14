"""Create a game-ready skinned export without changing the editable source scene.

Rigid parts receive one joint weight; merge reduces the render subsets to
the five material groups. Model shape and opening animation are preserved.
"""
import os,json
import maya.standalone
maya.standalone.initialize(name='python')
import maya.cmds as c
import maya.mel as mel
BASE=os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\','/')
c.workspace(BASE,openWorkspace=True)
c.file(BASE+'/healing_flower.ma',open=True,force=True)
c.loadPlugin('fbxmaya',quiet=True)
c.currentTime(1)
c.select(clear=True)
root=c.joint(name='FlowerRigidRoot',position=(0,0,0))
c.parent(root,'FlowerSkeleton')
meshes=c.listRelatives('HealingFlower_ASSET',allDescendents=True,type='mesh',fullPath=True)
transforms=list(dict.fromkeys(c.listRelatives(meshes,parent=True,fullPath=True)))
for obj in transforms:
    if c.ls(c.listHistory(obj),type='skinCluster'):continue
    parents=c.listRelatives(obj,parent=True,fullPath=True) or []
    joint=parents[0] if parents and c.nodeType(parents[0])=='joint' else root
    c.skinCluster(joint,obj,toSelectedBones=True,maximumInfluences=1,normalizeWeights=1)
combined=c.polyUniteSkinned(transforms,ch=False,mergeUVSets=1)[0]
c.rename(combined,'HealingFlower_GameMesh')
# The existing vertex-lighting shader multiplies the diffuse color by texture.
for mat in c.ls(type='blinn'):
    c.setAttr(mat+'.diffuse',1)
    c.setAttr(mat+'.ambientColor',.22,.22,.22,type='double3')
for f in c.ls(type='file'):
    p=c.getAttr(f+'.fileTextureName')
    if os.path.basename(p).startswith(('ivory_','leaf_','nectar_','petal_','stem_')):
        c.setAttr(f+'.fileTextureName','Textures/'+os.path.basename(p),type='string')
c.select(['HealingFlower_GameMesh','FlowerSkeleton'],replace=True)
mel.eval('FBXResetExport; FBXExportBakeComplexAnimation -v true; FBXExportBakeComplexStart -v 1; FBXExportBakeComplexEnd -v 61; FBXExportSkins -v true; FBXExportShapes -v false; FBXExportCameras -v false; FBXExportLights -v false; FBXExportInputConnections -v false;')
mel.eval('FBXExport -f "'+BASE+'/Exports/healing_flower_game.fbx" -s;')
print('GAME_FLOWER_EXPORTED')
maya.standalone.uninitialize()
