"""Verify native F-16 primary and LOD geometry after the Blender cook (run from repo root)."""
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
import numpy as np

file = Path("vehicles/F16/f-16.veh")
meshes = ET.parse(file).findall("MeshList/XMLMeshLOD")
assert meshes[3].attrib['Filename'] == 'F16-InteriorNear.fbx'
assert meshes[4].attrib['Filename'] == 'F16-InteriorMid.fbx'
assert meshes[3].get('ViewRange') == meshes[4].get('MinViewRange') == '30'
assert meshes[4].get('ViewRange') == '90'
out = subprocess.check_output(['build/Release/Sim2027.exe','--check-vehicle',str(file)], text=True)
assert '80 pivots, 87 sections, 32 groups, 60 textures, 2 normal maps' in out
cache = Path(re.search(r'cache "([^"]+)"', out)[1])
def batches(folder):
    data = np.fromfile(folder/'geometry.bin','<f4').reshape(-1,12)
    assert np.isfinite(data).all()
    result = {}
    for line in (folder/'index.txt').read_text().splitlines():
        fields=line.split()
        if len(fields)!=6 or not all(s.lstrip('-').isdigit() for s in fields):
            continue
        mesh,node,glass,i,n,c=map(int,fields)
        if n>0:
            result[mesh,node,glass,c]=data[i:i+n]
    return result
current=batches(cache)
added={(mesh,glass):len(batch)//3 for (mesh,node,glass,c),batch in current.items() if mesh in (2,3,4)}
assert added == {(2,1):92,(3,0):65218,(3,1):552,(4,0):120},added
static=current[(0,-1,0,0)]
paint=static[static[:,8]<-1]
assert len(paint)==10990*3
flags=paint[:,11].astype(int)
assert np.all((flags&32)!=0) and np.all((flags&8064)!=0)
assert np.all(paint[:,:3].min(0)>[4.74,-.49,.13]) and np.all(paint[:,:3].max(0)<[5.11,.18,.65])
assert sum(len(v)//3 for k,v in current.items() if k[0]==0)==144357
print('Loaded cockpit batches and triangle counts',added)
if len(sys.argv)>1:
    before=batches(Path(sys.argv[1]))
    original={k:v for k,v in before.items() if k[0] not in (2,3,4) and k!=(0,-1,0,0)}
    assert len(original)==84
    for key,batch in original.items():
        assert np.array_equal(batch[:,:6],current[key][:,:6]),key
    print('Positions and normals unchanged in 84 retained batches, including every moving part')
