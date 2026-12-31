"""CPU-only orthographic mesh review. Run with background Blender and cache folder argument."""
import numpy as np,sys
from pathlib import Path
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
import xml.etree.ElementTree as ET
d=Path(sys.argv[-1])
lines=iter((d/'index.txt').read_text().splitlines())
dims=[list(map(int,next(lines).split())) for _ in range(int(next(lines).split()[-1]))]
for _ in range(int(next(lines))):next(lines)
for _ in range(int(next(lines))):next(lines)
batches=[list(map(int,next(lines).split())) for _ in range(int(next(lines)))]
a=np.fromfile(d/'geometry.bin','<f4').reshape(-1,12)
a=np.concatenate([a[j:j+n] for mesh,_,glass,j,n,_ in batches if not glass and mesh!=1]).reshape(-1,3,12)
lights=ET.parse('vehicles/Raceta/Raceta.veh').findall('Lights/AircraftLight')
w,h=440,248
for idx,look,width in [(9,(.87,.69,.43),1.06),(1,(-1,.35,.24),.53),(10,(1,.54,-.53),.78),(49,(.72,.65,-.38),1.12),(46,(.34,.79,.45),.65),(4,(.05,0,1),4.4),(7,(.65,.8,.35),.96),(17,(-1,.08,.06),1.9)]:
 lamp=lights[idx]
 point=lambda k:V(list(map(float,lamp.get(k,lamp.get('At')).split())))
 center=(point('At')+point('End'))*.5
 if idx==4:center.y=10.97
 if idx==49:center.z+=.125
 if idx==17:center.z-=.28
 n=V(look).normalized();x=V((0,0,1)).cross(n).normalized();y=n.cross(x)
 p=a[:,:,:3]
 select=np.all((p.min(1)<np.array(center)+width)&(p.max(1)>np.array(center)-width),axis=1)
 tri=a[select].astype(float)
 bvh=BVHTree.FromPolygons(tri[:,:,:3].reshape(-1,3).tolist(),np.arange(len(tri)*3).reshape(-1,3).tolist(),all_triangles=True)
 result=[]
 for row in range(h):
  start=center+n*width*.69+y*((h/2-row)*width/w)
  for col in range(w):
   hit,_,k,_=bvh.ray_cast(start+x*((col-w/2)*width/w),-n,width*1.4)
   if hit is not None:result.append((row,col,k,*hit))
 hits=np.array(result)
 r,c,k=hits[:,:3].astype(int).T
 f=tri[k];origin=f[:,0,:3]
 u=f[:,1,:3]-origin;v=f[:,2,:3]-origin
 d1=hits[:,3:]-origin
 normal=np.cross(u,v);dot=lambda i,j:np.sum(i*j,axis=1)
 den=np.maximum(dot(normal,normal),1e-20)
 U=dot(np.cross(d1,v),normal)/den;W=dot(np.cross(u,d1),normal)/den
 attr=np.einsum('ij,ijk->ik',np.stack([1-U-W,U,W],1),f)
 code=f[:,0,11].astype(int);rgb=attr[:,8:11].copy()
 for m in np.unique(code[code>=0]):
  slot=(m&31)+((m>>15)<<5);mask=code==m
  tw,th,_=dims[slot];tex=np.memmap(d/f'paint{slot}.rgba',dtype=np.uint8,mode='r',shape=(th,tw,4))
  uv=attr[mask,6:8]%1
  rgb[mask]=(tex[(uv[:,1]*th).astype(int),(uv[:,0]*tw).astype(int),:3]/255.)**2.2
 N=attr[:,3:6]
 N*=np.where(N@np.array(n)>0,1,-1)[:,None]
 light=np.array((n+.5*y-.55*x).normalized())
 diffuse=np.maximum(0,N@light)
 spec=np.maximum(0,N@np.array((n+V(light)).normalized()))**48
 color=rgb*(.34+diffuse[:,None]*.78)+spec[:,None]*.18
 for active in (0,1):
  lit=color.copy()
  if active:
   for s in np.unique(code[code<=-100]):
    lamp=lights[-100-s]
    lit[code==s]+=np.fromstring(lamp.get('RGB'),sep=' ')*(1 if lamp.get('Circuit')=='Formation' else 1.44)
  out=np.full((h,w,3),[17,22,29],dtype=np.uint8)
  out[r,c]=(np.clip(lit,0,1)**(1/2.2)*255).astype(np.uint8)
  Path(f'build/{idx}-{active}.rgb').write_bytes(out.tobytes())
 print(idx,len(hits),np.sum(code==-100-idx))
