"""Run from the simulator source root. Dimensions 192 x 144 x 36, 20 cm spacing.
blender -b -P tools/bake_raceta_hull.py -- geometry.bin src/vehicles/raceta/hull_bake.h"""
import sys
import numpy as np
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
a=np.fromfile(sys.argv[-2],'<f4').reshape(-1,3,12)
assert np.any(a[:,0,11]==-40)
mesh=BVHTree.FromPolygons(a[:,:,:3].reshape(-1,3).tolist(),np.arange(len(a)*3).reshape(-1,3).tolist(),all_triangles=True)
# Small shielded reflector pairs on shoulder, fin, root and dorsal fairings.
spots=[]
for s in [-1,1]:
    for x,y,z,u,v,w,power in [(-11,2.9,2.66,1,.35,-.28,6),(-7,7,1.95,.55,1,-.25,9),
            (-6,11,.62,-.7,1,.55,5),(1,2.8,2.7,1,-.05,-.2,6),(12,3,1.62,1,0,-.5,6),
            (-9,5.6,1.96,-1,0,-.22,6),(6,4.25,1.36,.9,.28,-.4,7),(-1,1.55,2.54,-1,0,-.2,4)]:
        spots.append((V((x,s*y,z)),V((u,s*v,w)).normalized(),power))
# Resolve the four authored wash lights from the same definition as the lens pass.
from pathlib import Path
import math,xml.etree.ElementTree as ET
lights=[]
for lamp,axis,power in spots:
    lights.append((lamp,axis,power,.42,.92,10.0))
for e in ET.parse("vehicles/Raceta/Raceta.veh").findall("./Lights/AircraftLight[@Circuit='Hull']"):
    vec=lambda key:V(tuple(map(float,e.get(key).split())))
    edge=math.cos(math.radians(float(e.get("Beam"))))
    lights.append((vec("At"),vec("Axis").normalized(),float(e.get("Power")),edge,edge+.25*(1-edge),float(e.get("Range"))))
# Radiance near the skin, including vertical fins and overhangs. Sample the
# nearest triangle and extend across the filter footprint on both sides.
data=np.zeros((36,144,192),dtype=np.uint8)
for z,y,x in np.ndindex(data.shape):
    q=V((x*.2-16,y*.2-14.4,z*.2-3.6))
    p,n,_,dist=mesh.find_nearest(q,.39)
    if p is None:continue
    # The two faces of the folded tip are closer than a voxel. Store the
    # incoming irradiance there and apply the actual face normal at render time.
    wing=max(0,min(1,(abs(q.y)-8.3)/1.05))
    amount=0
    for lamp,axis,power,lo,hi,reach in lights:
        d=lamp-p.lerp(q,wing);length=d.length
        if length>reach:continue
        d.normalize()
        t=min(1,max(0,(-axis.dot(d)-lo)/(hi-lo)))
        if t==0:continue
        incidence=max(0,n.dot(d))
        if wing<1 and mesh.ray_cast(p+d*.032,d,max(.01,length-.04))[0] is not None:incidence=0
        amount+=power*t*t*(3-2*t)*((1-wing)*incidence+wing)*(1-(length/reach)**2)**2/(1+length**2)
    data[z,y,x]=round(255*math.sqrt(min(1,amount)))
# Pack equal runs to keep the generated source small.
v=data.ravel()
indices=np.flatnonzero(np.r_[True,v[1:]!=v[:-1],True])
runs=[(int(j-i)<<8)|int(v[i]) for i,j in zip(indices,indices[1:])]
print(len(runs),len(v),np.count_nonzero(v))
with open(sys.argv[-1],"w") as f:
    for i in range(0,len(runs),16):f.write(",".join(hex(u) for u in runs[i:i+16])+",\n")
