"""Build the original A-design flower using Maya 2025. Run with mayapy.

Petals use ordinary skin joints, not a render-only deformation. Units: cm.
Preview ground is a reference to the project's existing arena texture.
"""
import os, math, json, struct, zlib
import numpy as np
import maya.standalone
maya.standalone.initialize(name='python')
import maya.cmds as c
import maya.mel as mel
import maya.api.OpenMaya as om

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
c.file(new=True, force=True)
c.currentUnit(linear='cm', time='ntsc')
c.workspace(BASE, openWorkspace=True)
c.loadPlugin('fbxmaya', quiet=True)
c.loadPlugin('objExport', quiet=True)

def png(path, a):
    h,w,_=a.shape
    def chunk(t,d): return struct.pack('!I',len(d))+t+d+struct.pack('!I',zlib.crc32(t+d)&0xffffffff)
    raw=b''.join(b'\0'+row.tobytes() for row in a.astype(np.uint8))
    with open(path,'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('!2I5B',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))

def material(name, low, high, texture=True):
    shader=c.shadingNode('blinn',asShader=True,name=name)
    sg=c.sets(renderable=True,noSurfaceShader=True,empty=True,name=name+'_SG')
    c.connectAttr(shader+'.outColor',sg+'.surfaceShader')
    c.setAttr(shader+'.specularColor',.16,.14,.09,type='double3')
    c.setAttr(shader+'.eccentricity',.55)
    if texture:
        y,x=np.mgrid[0:256,0:256]/255.
        veins=(.5+.5*np.cos((x-.5)*math.pi*18 + np.sin(y*9)*.2))**18
        k=np.clip(y*.6+.2+veins*.08+np.sin(x*49+y*31)*.015,0,1)
        arr=(np.array(low)[None,None,:]*(1-k[:,:,None])+np.array(high)[None,None,:]*k[:,:,None])*255
        path=BASE+'/Textures/'+name+'.png';png(path,arr)
        file=c.shadingNode('file',asTexture=True,name=name+'_file')
        c.setAttr(file+'.fileTextureName',path,type='string')
        c.connectAttr(file+'.outColor',shader+'.color')
    else:c.setAttr(shader+'.color',*low,type='double3')
    return sg

cream=material('ivory_petal',(.65,.66,.32),(1,.94,.70))
green=material('leaf_green',(.055,.12,.025),(.27,.40,.08))
back=material('petal_back',(.27,.39,.08),(.67,.75,.35))
gold=material('nectar_gold',(.51,.22,.018),(1,.69,.12))
stemmat=material('stem_green',(.10,.20,.035),(.31,.40,.07))
veinmat=material('leaf_veins',(.28,.38,.07),(.28,.38,.07),False)
root=c.group(empty=True,name='HealingFlower_ASSET')
geo=c.group(empty=True,name='FlowerGeometry',parent=root)
rig=c.group(empty=True,name='FlowerSkeleton',parent=root)
ctrl=c.group(empty=True,name='flower_CTRL',parent=root)
c.addAttr(ctrl,ln='open',at='double',min=0,max=1,dv=0,keyable=True)
c.addAttr(ctrl,ln='description',dt='string')
c.setAttr(ctrl+'.description','0 = bud; 0.5 = half-open; 1 = full bloom. Frame 1/31/61.',type='string')

def assign(obj,mat): c.sets(obj,e=True,forceElement=mat)
def sphere(name,pos,scale,mat):
    obj=c.polySphere(name=name,sx=12,sy=8,r=1,ch=False)[0]
    c.setAttr(obj+'.translate',*pos);c.setAttr(obj+'.scale',*scale)
    c.makeIdentity(obj,apply=True,t=True,r=True,s=True)
    c.parent(obj,geo);assign(obj,mat);return obj

stem=c.polyCylinder(name='Short_sturdy_stem',r=3.7,h=17,sx=12,sy=3,ch=False)[0]
c.setAttr(stem+'.translateY',8.5);c.parent(stem,geo);assign(stem,stemmat)
sphere('Grounded_root_collar',(0,1.8,0),(8,2.3,8),stemmat)
sphere('Golden_nectar_cup',(0,21.0,0),(7.0,4.0,7.0),gold)
sphere('Nectar_heart',(0,23.2,0),(4.9,3.8,4.9),gold)

def blade(name,length,width,mat,under,n=16,m=8,leaf=False):
    pts=[];uv=[]
    for side in range(2):
        for i in range(n+1):
            u=i/n
            w=.25+width*(math.sin(math.pi*u)**.72)
            for j in range(m+1):
                v=j/m*2-1
                y=5*math.sin(math.pi*u)-3*u*u+2.2*v*v*math.sin(math.pi*u)
                if leaf:y=2.5*math.sin(math.pi*u)-5*u*u+1.5*abs(v)
                pts.append((v*w,y-(.65 if side else 0),length*u))
                uv.append((j/m,u))
    faces=[];N=(n+1)*(m+1)
    for side in range(2):
        for i in range(n):
            for j in range(m):
                a=side*N+i*(m+1)+j
                face=[a,a+m+1,a+m+2,a+1]
                faces.append(face if side==0 else face[::-1])
    edge=list(range(m+1))+[i*(m+1)+m for i in range(1,n+1)]+[n*(m+1)+j for j in range(m-1,-1,-1)]+[i*(m+1) for i in range(n-1,0,-1)]
    for a,b in zip(edge,edge[1:]+edge[:1]):faces.append([a,b,b+N,a+N])
    fn=om.MFnMesh();fn.create([om.MPoint(*p) for p in pts],[len(f) for f in faces],[v for f in faces for v in f])
    shape=fn.fullPathName();obj=c.rename(c.listRelatives(shape,parent=True)[0],name)
    fn=om.MFnMesh(om.MSelectionList().add(c.listRelatives(obj,shapes=True,fullPath=True)[0]).getDagPath(0))
    fn.setUVs([p[0] for p in uv],[p[1] for p in uv]);fn.assignUVs([len(f) for f in faces],[v for f in faces for v in f])
    assign(obj,mat)
    c.sets(obj+'.f[%d:%d]'%(n*m,len(faces)-1),e=True,forceElement=under)
    c.polySoftEdge(obj,a=100,ch=False);c.parent(obj,geo)
    return obj,pts

for i in range(7):
    obj,_=blade('Basal_leaf_%02d'%i,24+(i%3)*2,6.6,green,green,n=12,m=6,leaf=True)
    c.setAttr(obj+'.translate',0,5,0);c.setAttr(obj+'.rotateY',i*360/7+18)

for i in range(6):
    yaw=i*60
    a=math.radians(yaw)
    obj,pts=blade('Ivory_petal_%02d'%i,30,11.5,cream,back)
    c.setAttr(obj+'.translate',math.sin(a)*5.5,18,math.cos(a)*5.5)
    c.setAttr(obj+'.rotateY',yaw)
    c.makeIdentity(obj,apply=True,t=True,r=True,s=True)
    base=c.group(empty=True,name='Petal_%02d_basis'%i,parent=rig)
    c.setAttr(base+'.translate',math.sin(a)*5.5,18,math.cos(a)*5.5);c.setAttr(base+'.rotateY',yaw)
    c.select(clear=True);joints=[]
    for j in range(4):
        joint=c.joint(name='Petal_%02d_J%d'%(i,j),position=(0,0,0 if j==0 else 10),relative=True)
        joints.append(joint)
    c.parent(joints[0],base,relative=True)
    skin=c.skinCluster(joints,obj,toSelectedBones=True,maximumInfluences=2,normalizeWeights=1,name='Petal_%02d_skin'%i)[0]
    for k,p in enumerate(pts):
        t=min(p[2]/10,2.999999);j=int(t);f=t-j
        c.skinPercent(skin,obj+'.vtx[%d]'%k,transformValue=[(joints[j],1-f),(joints[j+1],f)],zeroRemainingInfluences=True)
    for joint,angle in zip(joints,[-65,-27,-36,0]):
        for opening in (0,.5,1):
            c.setAttr(ctrl+'.open',opening);c.setAttr(joint+'.rotateX',angle*(1-opening))
            c.setDrivenKeyframe(joint+'.rotateX',currentDriver=ctrl+'.open',inTangentType='linear',outTangentType='linear')
    # The sepal follows the base joint, while retaining its own editable mesh.
    sep,_=blade('Green_sepal_%02d'%i,18,4.0,back,green,n=10,m=6)
    c.parent(sep,joints[0],relative=True);c.setAttr(sep+'.translateY',-1.3)

for i in range(12):
    a=i*math.tau/12;r=4.8
    st=c.polyCylinder(name='Stamen_%02d'%i,r=.28,h=5.5,sx=6,ch=False)[0]
    c.setAttr(st+'.translate',math.sin(a)*r,25,math.cos(a)*r);assign(st,gold);c.parent(st,geo)
    sphere('Gold_anther_%02d'%i,(math.sin(a)*r,27.8,math.cos(a)*r),(.85,.65,.85),gold)

for frame,value in [(1,0),(31,.5),(61,1)]:c.setKeyframe(ctrl,attribute='open',time=frame,value=value)
c.keyTangent(ctrl,attribute='open',inTangentType='linear',outTangentType='linear')
c.playbackOptions(min=1,max=61);c.currentTime(1)

# Preview-only objects are outside the exported asset hierarchy.
preview=c.group(empty=True,name='PREVIEW_ONLY')
ground=c.polyPlane(name='Arena_reference_ground',w=360,h=360,sx=1,sy=1,ch=False)[0]
c.setAttr(ground+'.translateY',-.65);c.parent(ground,preview)
gmat=c.shadingNode('lambert',asShader=True,name='Preview_ground_material')
gsg=c.sets(renderable=True,noSurfaceShader=True,empty=True,name='Preview_ground_SG');c.connectAttr(gmat+'.outColor',gsg+'.surfaceShader');assign(ground,gsg)
gf=c.shadingNode('file',asTexture=True,name='Existing_arena_texture_reference')
c.setAttr(gf+'.fileTextureName','C:/LoreofLost/assets/model/PrototypeMap/arena_ground_blended.png',type='string');c.connectAttr(gf+'.outColor',gmat+'.color')
key=c.directionalLight(name='Preview_warm_key',rotation=(-55,-35,0),intensity=1.15,rgb=(1,.94,.78))
c.setAttr(key+'.useDepthMapShadows',True);c.setAttr(key+'.dmapResolution',2048);c.setAttr(key+'.dmapFilterSize',4)
c.parent(c.listRelatives(key,parent=True)[0],preview)
fill=c.ambientLight(name='Preview_soft_fill',intensity=.80,rgb=(.91,.94,1));c.setAttr(fill+'.ambientShade',0);c.parent(c.listRelatives(fill,parent=True)[0],preview)
camera,shape=c.camera(name='Gameplay_angle_camera',verticalFilmAperture=.945,horizontalFilmAperture=1.68)
# 58 degrees down, matching (0,400,-250); 45 degree vertical field of view.
c.setAttr(shape+'.focalLength',28.975)
c.setAttr(camera+'.translate',0,152,-85)
aim=c.spaceLocator()[0];c.setAttr(aim+'.translateY',16)
c.delete(c.aimConstraint(aim,camera,aimVector=(0,0,-1),upVector=(0,1,0),worldUpType='vector',worldUpVector=(0,1,0)));c.delete(aim)
c.parent(camera,preview)
for camshape in c.ls(type='camera'):c.setAttr(camshape+'.renderable',camshape==shape)
c.setAttr('defaultRenderGlobals.currentRenderer','mayaSoftware',type='string')
c.setAttr('defaultRenderGlobals.imageFormat',32)
c.setAttr('defaultResolution.deviceAspectRatio',16/9)
c.setAttr('defaultRenderQuality.edgeAntiAliasing',1)
c.setAttr('defaultRenderQuality.shadingSamples',2)
c.setAttr('defaultRenderQuality.maxShadingSamples',8)

validation={'maya_version':c.about(version=True),'units':'cm','animation_fps':30,'frames':[1,31,61],'states':{}}
for state,frame in [('bud',1),('half_open',31),('full_bloom',61)]:
    c.currentTime(frame);c.refresh(force=True)
    validation['states'][state]={'bounds':c.exactWorldBoundingBox(root)}
    c.select(root,replace=True)
    c.file(BASE+'/Exports/healing_flower_'+state+'.obj',force=True,options='groups=1;ptgroups=1;materials=1;smoothing=1;normals=1',type='OBJexport',exportSelected=True)
    c.setAttr('defaultRenderGlobals.imageFilePrefix',BASE+'/Previews/flower_'+state,type='string')
    result=c.render(camera,x=1280,y=720)
    validation['states'][state]['render']=result

c.currentTime(1);c.select(root,replace=True)
for file in c.ls(type='file'):
    path=c.getAttr(file+'.fileTextureName')
    if path.startswith(BASE+'/Textures/'):
        c.setAttr(file+'.fileTextureName','Textures/'+os.path.basename(path),type='string')
mel.eval('FBXResetExport; FBXExportBakeComplexAnimation -v true; FBXExportBakeComplexStart -v 1; FBXExportBakeComplexEnd -v 61; FBXExportSkins -v true; FBXExportShapes -v false; FBXExportCameras -v false; FBXExportLights -v false; FBXExportInputConnections -v false;')
mel.eval('FBXExport -f "'+BASE+'/Exports/healing_flower_opening.fbx" -s;')
validation['mesh_count']=len(c.listRelatives(root,allDescendents=True,type='mesh') or [])
validation['skin_count']=len(c.ls(type='skinCluster'))
validation['triangles']=c.polyEvaluate(c.listRelatives(root,allDescendents=True,type='mesh'),triangle=True)
c.select(ctrl,replace=True)
c.file(rename=BASE+'/healing_flower.ma');c.file(save=True,type='mayaAscii',force=True)
with open(BASE+'/Source/validation.json','w') as f:json.dump(validation,f,indent=2)
for state in ('bud','half_open','full_bloom'):
    path=BASE+'/Exports/healing_flower_'+state+'.mtl'
    if os.path.isfile(path):
        with open(path) as f:contents=f.read()
        # Maya's OBJ writer emits basename-only texture paths and black Kd
        # for file-connected materials. Make the portable interchange explicit.
        blocks=[]
        for block in contents.split('newmtl '):
            if not block.strip() or block.startswith('Preview_ground_SG'):continue
            lines=[]
            for line in block.splitlines():
                if line.startswith('map_Kd '):line='map_Kd ../Textures/'+os.path.basename(line[7:])
                if line.startswith('Kd '):line='Kd 1.00 1.00 1.00'
                lines.append(line)
            blocks.append('newmtl '+'\n'.join(lines)+'\n')
        contents=''.join(blocks)
        with open(path,'w') as f:f.write(contents)
# OBJexport copies connected textures next to the OBJ, including an unused
# preview material. MTL paths above use the single authoritative Textures copy.
for name in ('arena_ground_blended','ivory_petal','leaf_green','nectar_gold','petal_back','stem_green'):
    copied=BASE+'/Exports/'+name+'.png'
    if os.path.isfile(copied):os.remove(copied)
print('FLOWER_BUILD_COMPLETE',json.dumps(validation))
maya.standalone.uninitialize()
