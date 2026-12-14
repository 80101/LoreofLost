"""Create a short bevelled arena wall; texture source remains Poly Haven CC0.

Dimensions: 120 x 42 x 28 cm, origin at bottom center. Collision uses the
conservative outer box, so the small bevel cannot become a walk-through gap.
"""
import os
import maya.standalone
maya.standalone.initialize(name='python')
import maya.cmds as c
BASE=os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\','/')
c.file(new=True,force=True);c.loadPlugin('objExport',quiet=True)
obj=c.polyCube(name='ArenaMossyStoneWall',w=120,h=42,d=28,ch=False)[0]
c.setAttr(obj+'.translateY',21);c.makeIdentity(obj,apply=True,t=True,r=True,s=True)
c.polyBevel3(obj+'.e[*]',offset=1.8,segments=1,ch=False)
c.polySoftEdge(obj,a=30,ch=False)
c.select(obj)
c.file(BASE+'/arena_mossy_wall.obj',force=True,options='groups=0;ptgroups=0;materials=0;smoothing=1;normals=1',type='OBJexport',exportSelected=True)
with open(BASE+'/arena_mossy_wall.obj') as f:data=f.read()
data='mtllib arena_mossy_wall.mtl\nusemtl mossy_stone\n'+data
with open(BASE+'/arena_mossy_wall.obj','w') as f:f.write(data)
with open(BASE+'/arena_mossy_wall.mtl','w') as f:
    f.write('newmtl mossy_stone\nKa 0.23 0.25 0.20\nKd 0.82 0.86 0.74\nKs 0.04 0.04 0.03\nNs 8\nd 1\nillum 2\nmap_Kd mossy_stone_wall_diff_2k.png\n')
print('WALL_EXPORTED',c.polyEvaluate(obj,triangle=True),c.exactWorldBoundingBox(obj))
maya.standalone.uninitialize()
