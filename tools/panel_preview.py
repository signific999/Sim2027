"""Orthographic CPU inspection of the isolated native cook. Angles in dial order by mesh ID."""
import numpy as np, sys, shlex
from pathlib import Path
from PIL import Image
d=Path(sys.argv[1])
lines=iter((d/'index.txt').read_text().splitlines())
textures=[]
for i in range(int(next(lines).split()[-1])):
 w,h,_=map(int,next(lines).split())
 textures.append(np.fromfile(d/f'paint{i}.rgba',np.uint8,count=w*h*4).reshape(h,w,4))
assert next(lines)=='0'
nodes=[shlex.split(next(lines)) for _ in range(int(next(lines)))]
batches=[next(lines) for _ in range(int(next(lines)))]
V=np.fromfile(d/'geometry.bin',np.float32).reshape(-1,12)
for title,angles,gear,icons in [('check',[0,0,-10,91],'N',range(1,11)),('drive',[45,115.077,109,45.5],'3',[1,7]),('hot',[90,240,227,0],'R',[2,3,4,5,6,7,8,9,10])]:
 canvas=np.full((536,1440,3),10,dtype=np.uint8)
 depth=np.full(canvas.shape[:2],100.)
 for row in batches:
  mesh,j,glass,a,n,_=map(int,row.split())
  name=nodes[j][2] if j>=0 else ''
  if name.startswith('Dashboard_') and int(name.split('#')[1]) not in icons:continue
  if name.startswith('DriveGear_') and not name.endswith(gear):continue
  if j>=0 and not name.startswith(('Dashboard_','DriveGear_','Needle_')):continue
  v=V[a:a+n].copy()
  if name.startswith('Needle_'):
   pivot=np.array(nodes[j][4:7],float)
   axis=np.array(nodes[j][-3:],float)
   p=v[:,:3]-pivot
   t=np.deg2rad(angles[int(name[-1])-1])
   v[:,:3]=pivot+p*np.cos(t)+np.cross(axis,p)*np.sin(t)+np.outer(p@axis,axis)*(1-np.cos(t))
  else:v=v[v[:,11]>=32]
  for tri in v.reshape(-1,3,12):
   k=int(tri[0,11])
   if k in [64,66]:continue
   x=(.543-tri[:,1])*4000;y=(.43-tri[:,2])*4000+112
   xx,yy=np.meshgrid(np.arange(max(0,int(x.min())),min(1440,int(x.max())+1)),np.arange(max(0,int(y.min())),min(536,int(y.max())+1)))
   if not xx.size:continue
   M=np.array([x,y,[1,1,1]])
   if abs(np.linalg.det(M))<1e-6:continue
   w=np.linalg.inv(M)@np.array([xx.ravel(),yy.ravel(),np.ones(xx.size)])
   ok=(w.min(0)>=0)&(tri[:,0]@w<depth[yy,xx].ravel())
   X,Y=xx.ravel()[ok],yy.ravel()[ok]
   depth[Y,X]=tri[:,0]@w[:,ok]
   if k<0:canvas[Y,X]=30;continue
   tex=textures[k%32]
   u,vv=tri[:,6:8].T@w[:,ok]
   canvas[Y,X]=tex[(vv*len(tex)).astype(int)%len(tex),(u*len(tex)).astype(int)%len(tex),:3]
 Image.fromarray(canvas).resize((1080,402)).save('panel-'+title+'.png')
