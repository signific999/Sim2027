"""Check direct visibility through native opaque geometry from neutral seat and two eye offsets."""
import numpy as np, sys, shlex
from pathlib import Path
import xml.etree.ElementTree as ET
d=Path(sys.argv[1])
seat=ET.parse("vehicles/Bavaria/Bavaria.veh").find(".//XMLOperatorPosition/Location")
eye=np.array([float(seat.findtext(k)) for k in "ZXY"])*[.3048,-.3048,.3048]
lines=iter((d/'index.txt').read_text().splitlines())
for _ in range(int(next(lines).split()[-1])):next(lines)
assert next(lines)=='0'
nodes=[shlex.split(next(lines)) for _ in range(int(next(lines)))]
V=np.fromfile(d/'geometry.bin',np.float32).reshape(-1,12)
batches=[list(map(int,next(lines).split())) for _ in range(int(next(lines)))]
tri=np.concatenate([V[a:a+n,:3] for mesh,j,g,a,n,_ in batches if not mesh and not g]).reshape(-1,3,3).astype(float)
a,b,c=tri.transpose(1,0,2)
e1=b-a;e2=c-a
dot=lambda x,y:np.sum(x*y,axis=1)
seen=0
for mesh,j,g,start,count,_ in batches:
 if j<0 or not nodes[j][2].startswith('Dashboard_Icon'):continue
 dest=V[start:start+count,:3].mean(axis=0)
 results=[]
 for delta in [0,.032,-.032]:
  o=eye+[0,delta,0]
  direction=dest-o
  p=np.cross(direction,e2)
  det=dot(e1,p)
  q=np.cross(o-a,e1)
  with np.errstate(invalid='ignore',divide='ignore'):
   u=dot(o-a,p)/det;v=dot(direction,q)/det;t=dot(e2,q)/det
  hits=t[(u>=0)&(v>=0)&(u+v<=1)&(t>0)&(t<.99999)]
  results.append(round((1-min(hits))*1000,2) if len(hits) else 0)
 print(nodes[j][2],results)
 assert not any(results), nodes[j][2]
 seen+=1
assert seen==10
