"""@brief （概要）実際のフィールドOBJと既存テクスチャから真上視点の地図を生成する。
@details （詳細）モデルを変更した場合に再実行する。拡大率と配置の変更では再生成不要。
描画するXZ範囲はFieldSceneが同じOBJから計算し、アイコンとクリックの基準に使う。
"""
from pathlib import Path
import numpy as np
from PIL import Image

root = Path('assets/model/map/source')
vertices, uv, faces = [], [], []
for line in (root/'new_map_draw2.obj').read_text().splitlines():
    p = line.split()
    if not p: continue
    if p[0] == 'v': vertices.append(list(map(float, p[1:4])))
    elif p[0] == 'vt': uv.append(list(map(float, p[1:3])))
    elif p[0] == 'f':
        f = [tuple(int(x)-1 for x in q.split('/')[:2]) for q in p[1:]]
        faces += [(f[0],f[i],f[i+1]) for i in range(1,len(f)-1)]
v, uv = np.array(vertices), np.array(uv)
# @details （詳細）実行時のAssimpの左手座標系変換と同じくZを反転する。
v[:, 2] *= -1
tex = np.array(Image.open(root/'texture_diffuse.png').convert('RGB'))
n=1024
low, high = v.min(axis=0), v.max(axis=0)
xy=np.column_stack(((v[:,0]-low[0])/(high[0]-low[0])*(n-1),(high[2]-v[:,2])/(high[2]-low[2])*(n-1)))
out=np.zeros((n,n,3),dtype=np.uint8)
depth=np.full((n,n),-np.inf)
for f in faces:
    ix=[x[0] for x in f]; it=[x[1] for x in f]
    a,b,c=xy[ix]
    x0,y0=np.maximum(np.floor(np.min([a,b,c],axis=0)).astype(int),0)
    x1,y1=np.minimum(np.ceil(np.max([a,b,c],axis=0)).astype(int),n-1)
    den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
    if abs(den)<1e-7: continue
    yy,xx=np.mgrid[y0:y1+1,x0:x1+1]
    wa=((b[1]-c[1])*(xx-c[0])+(c[0]-b[0])*(yy-c[1]))/den
    wb=((c[1]-a[1])*(xx-c[0])+(a[0]-c[0])*(yy-c[1]))/den
    wc=1-wa-wb
    z=wa*v[ix[0],1]+wb*v[ix[1],1]+wc*v[ix[2],1]
    mask=(wa>=0)&(wb>=0)&(wc>=0)&(z>depth[y0:y1+1,x0:x1+1])
    u=wa*uv[it[0],0]+wb*uv[it[1],0]+wc*uv[it[2],0]
    w=wa*uv[it[0],1]+wb*uv[it[1],1]+wc*uv[it[2],1]
    tx=np.clip((u*tex.shape[1]).astype(int),0,tex.shape[1]-1)
    ty=np.clip(((1-w)*tex.shape[0]).astype(int),0,tex.shape[0]-1)
    out[y0:y1+1,x0:x1+1][mask]=tex[ty,tx][mask]
    depth[y0:y1+1,x0:x1+1][mask]=z[mask]
alpha = np.where(np.isfinite(depth), 255, 0).astype(np.uint8)
image = Image.fromarray(np.dstack((out, alpha)))
image.save('assets/texture/MiniMap_Field.png')
# @details （詳細）ゲームが使う金枠テーマの背景にも、位置が一致する同じ投影画像を出力する。
theme = Path('assets/UI/MiniMap')
theme.mkdir(parents=True, exist_ok=True)
image.save(theme/'map.png')
print('bounds',low.tolist(),high.tolist())
