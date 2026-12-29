# Run blender -b -t 4 -P tools/vehicles/bake_cabin.py -- geometry.bin src/vehicles/raceta/raceta_bake.h
# Native 48-byte vertices, forward/left/up in metres. No dependence on UV islands.
import sys,math,numpy as np
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
a=np.fromfile(sys.argv[-2],'<f4').reshape(-1,3,12)
a=a[(a[:,0,11]>-20)|(a[:,0,11]<=-40)]
assert np.any(a[:,0,11]==-40)
mesh=BVHTree.FromPolygons(a[:,:,:3].reshape(-1,3).tolist(),np.arange(len(a)*3).reshape(-1,3).tolist(),all_triangles=True)
# Transcribed diffuser footprints. Sample their undersides to avoid the trim.
lamps=[(12,y,1.39,.42,.42,0) for y in [-.77,.77]]+[(8.33,0,1.62,2,.46,0),(3.63,0,1.86,2,.46,1),(-.57,0,1.84,2,.46,1),(-5.08,0,1.87,2,.46,2)]
for y in [-1,1]:lamps.extend([(-5.21,1.79*y,1.91,.36,1,2),(-7.26,2.95*y,1.53,1,.8,2),(-12.03,.52*y,.67,.48,.25,3)])
sources=[(V((x,y,z)),[V((x+i*w,y+j*h,z)) for i,j in [(-.32,.23),(.32,-.23),(-.12,-.29),(.12,.29)]],k) for x,y,z,w,h,k in lamps]
def direct(p):
 s=[0.]*4
 for c,pts,k in sources:
  d=c-p
  if d.z<0 or d.length_squared>32:continue
  for q in pts:
   v=q-p;r=v.length
   if not mesh.ray_cast(p,v,r)[0]:s[k]+=.31*(1-r/6)**2/(.65+r*r)
 return s
N=(128,40,20)
vol=np.zeros((*N[::-1],4))
def pos(x,y,z):return V(((x-56)*.25,(y-20)*.25,(z-10)*.25))
for z,y,x in np.ndindex(vol.shape[:3]):vol[z,y,x]=direct(pos(x,y,z))
def sample(p):
 x,y,z=[round(t*4)+b for t,b in zip(p,(56,20,10))]
 return vol[z,y,x] if 0<=x<128 and 0<=y<40 and 0<=z<20 else np.zeros(4)
# One diffuse bounce from visible hit surfaces. Keep the four circuits independent.
out=vol.copy()
dirs=[V((math.cos(i*2.4)*math.sqrt(1-h*h),math.sin(i*2.4)*math.sqrt(1-h*h),h)) for i in range(16) for h in [(i+.5)/8-1]]
for z,y,x in np.ndindex(vol.shape[:3]):
 p=pos(x,y,z)
 for d in dirs:
  q,n,i,r=mesh.ray_cast(p,d,5)
  if q is not None:out[z,y,x]+=.34/len(dirs)*sample(q-d*.16)
# Local lat-long reflection probes, 64 x 32 each. Alpha stores open sky.
probes=[]
for origin in [(13,0,0),(1,0,.25),(-6,0,.3),(-12,0,-.45)]:
 for j,i in np.ndindex(32,64):
  b=((j+.5)/32-.5)*math.pi;t=((i+.5)/32-1)*math.pi
  d=V((math.cos(b)*math.cos(t),math.cos(b)*math.sin(t),math.sin(b)))
  q,n,k,r=mesh.ray_cast(V(origin),d,35)
  if q is None:probes.append([0,0,0,1]);continue
  lit=sample(q-d*.19).sum()
  v=1 if a[k,0,11]>=0 and 32<=int(a[k,0,11])%128<64 else .22*lit
  probes.append([v,v*.86,v*.67,0])
with open(sys.argv[-1],'w') as f:
 for buf in [out.reshape(-1,4),np.array(probes)]:
  for row in np.clip(np.sqrt(buf)*255,0,255).astype('u1').view('<u4').reshape(-1,16):
   f.write(','.join(hex(int(v)) for v in row)+',\n')
print(out.max(axis=(0,1,2)))
