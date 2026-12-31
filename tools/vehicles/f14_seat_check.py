"""Run with factory-startup Blender from Sim2027 root after the cockpit cook."""
import bpy
import numpy as np
import xml.etree.ElementTree as ET
from pathlib import Path
import subprocess,re

directory=Path('vehicles/F14B')
source=directory/'F14Bv6.veh'
layers=ET.parse(source).findall('MeshList/XMLMeshLOD')
primary=layers[0]
assert primary.get('Filename')=='f14b-fullinterior.fbx'
proxy=next(x for x in layers if x.get('Filename')=='CockpitDistant.fbx')
assert primary.get('ViewRange')==proxy.get('MinViewRange')=='90'
bpy.ops.wm.read_factory_settings(use_empty=True)
def load(filename):
    bpy.ops.import_scene.fbx(filepath=str((directory/filename).resolve()))
    return [o for o in bpy.context.selected_objects if o.type=='MESH']

body=load(primary.get('Filename'))
seats=[o for o in body if o.name.startswith('GRU7A ')]
assert len(seats)==10 and len(body)==712
assert not any(o.name.startswith(('ParentCPT-Seat','ParentL-bottom-eject-handle','Parentobject.007_',
                                   'Parentdisk.004_','Parentbox.001_','Parentobject.003_')) for o in body)
triangles=[]
for role in ['Pilot','RIO']:
    parts=[o for o in seats if role in o.name]
    assert len(parts)==5
    assert all(o.active_material and o.active_material.name.startswith('Tomcat GRU7A') for o in parts)
    a=np.array([tuple(o.matrix_world@v.co) for o in parts for v in o.data.vertices])*100
    assert np.isfinite(a).all()
    triangles.append(sum(len(o.data.loop_triangles) for o in parts))
    if role=='Pilot':
        pilot=a
    else:
        assert np.allclose(a.min(0)-pilot.min(0),[-1.572,0,.0536],atol=.00002)
        assert np.allclose(a.max(0)-pilot.max(0),[-1.572,0,.0536],atol=.00002)
    print(role,triangles[-1],a.min(0),a.max(0))
assert triangles[0]==triangles[1]
detail=load('CockpitDetail.fbx')
assert not any(o.name.startswith(('GRU7A','Shoulder webbing','Quilt','Lap strap','Lumbar pad','Headbox pad',
                                  'Hose rib','Guide lip','Breathing hose','Seat channel')) for o in detail)
assert len(load('CockpitDistant.fbx'))==1
report=subprocess.check_output(['build/Release/Sim2027.exe','--check-vehicle',str(source)],text=True)
folder=Path(re.search(r'cache "([^"]+)"',report)[1])
lines=(folder/'index.txt').read_text().splitlines()
i=1+int(lines[0].split()[2])
for _ in range(2):
    i+=1+int(lines[i])
data=np.fromfile(folder/'geometry.bin','<f4').reshape(-1,12)
for line in lines[i+1:i+1+int(lines[i])]:
    mesh,node,glass,start,count,_=map(int,line.split())
    if mesh==0 and node==-1 and not glass:
        static=data[start:start+count]
        break
# Isolate the new seat material by its complete triangle count and check both stations.
values,counts=np.unique(static[:,11],return_counts=True)
ids=values[counts==3*sum(triangles)]
assert len(ids)==1
points=static[static[:,11]==ids[0],:3]
assert np.isfinite(points).all()
assert (points[:,0]>6.4).sum()==3*triangles[0]
scale=float(primary.get('MeshScale'))*.3048
for actual,expected in [(points[points[:,0]>6.4],pilot),(points[points[:,0]<6.4],a)]:
    for extent in (np.min,np.max):
        assert np.allclose(extent(actual,axis=0),extent(expected,axis=0)*scale,atol=.0001)
print('Both seat assemblies reached the native primary mesh. No seat overlays.')
