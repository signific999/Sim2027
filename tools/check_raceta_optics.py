"""CPU regression on the installed fixture definition and native geometry cache."""
from pathlib import Path
import sys, shlex, xml.etree.ElementTree as ET
import numpy as np
d=Path(sys.argv[1])
lights=ET.parse("vehicles/Raceta/Raceta.veh").findall("Lights/AircraftLight")
rows=iter((d/"index.txt").read_text().splitlines())
for i in range(int(next(rows).split()[-1])): next(rows)
for i in range(int(next(rows))): next(rows)
nodes=[shlex.split(next(rows)) for i in range(int(next(rows)))]
batches=[list(map(int,next(rows).split())) for i in range(int(next(rows)))]
verts=np.fromfile(d/"geometry.bin","<f4").reshape(-1,12)
assert len(lights)==62
face_counts=[0,0,0]
worst=0
for i,f in enumerate(lights):
    if f.get('ShareEmitter'):continue
    if not f.get('CoverDiameter'):
        assert f.get('Node') in ('WingLeft','WingRight')
        continue
    hit=[]
    for mesh,node,glass,start,count,_ in batches:
        batch=verts[start:start+count]
        mask=batch[:,11]==-100-i
        if not mask.any():continue
        owner=nodes[node][2] if node>=0 else None
        assert not glass and owner==f.get('Node'),(i,owner,f.get('Node'))
        hit.append(batch[mask,:3].reshape(-1,3,3))
        face_counts[mesh]+=int(mask.sum()//3)
    assert hit,i
    tri=np.concatenate(hit).astype(float)
    a,b,c=tri.transpose(1,0,2)
    def distance(p):
        # Triangle plane inside the face or closest point on one of its edges.
        def edge(x,y):
            v=y-x
            h=np.clip(((p-x)*v).sum(1)/np.maximum(1e-18,(v*v).sum(1)),0,1)
            return np.linalg.norm(p-x-v*h[:,None],axis=1)
        n=np.cross(b-a,c-a)
        n/=np.maximum(1e-18,np.linalg.norm(n,axis=1)[:,None])
        inside=np.logical_and.reduce([((np.cross(y-x,p-x)*n).sum(1)>=-1e-10) for x,y in [(a,b),(b,c),(c,a)]])
        return np.where(inside,abs(((p-a)*n).sum(1)),np.minimum.reduce([edge(a,b),edge(b,c),edge(c,a)])).min()
    q=np.fromstring(f.get('At'),sep=' ')
    t=np.fromstring(f.get('End',f.get('At')),sep=' ')
    gap=max(distance(q+(t-q)*u) for u in np.linspace(0,1,9))
    worst=max(worst,gap)
    print(i,f.get('Circuit'),len(tri),round(1000*gap,2),'mm')
print('Face totals',face_counts,'Max deviation',round(1000*worst,2),'mm')
assert face_counts[0]==166 and face_counts[1]==0 and face_counts[2]>0,face_counts
assert worst<.015,worst
