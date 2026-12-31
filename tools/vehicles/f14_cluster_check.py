"""Check the pilot and RIO inward rolls and matching native material channels after export."""
from pathlib import Path
import re
import subprocess
import sys
import bpy
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
from f14_gauges import gauges,frame,curve

root=Path('vehicles/F14B')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str((root/'f14b-fullinterior.fbx').resolve()))
objects=list(bpy.context.selected_objects)
enamel='Pilot cluster enamel'
cluster=[o for o in objects if o.active_material and o.active_material.name==enamel]
assert len(cluster)==27
triangles=sum(len(o.data.loop_triangles) for o in cluster)
assert triangles<=8500
assert not any(o.name.startswith(('Parentbevel.001_', 'ParentA1_bevel.001_', 'ParentA1p_fixings_')) for o in objects)
for i,(label,prefix,datum,offset,radius,*_) in enumerate(gauges):
    center,across,up,front=frame(i)
    segments,roll=curve(i)
    obj=next(o for o in cluster if o.name.startswith(prefix))
    pts=np.array([obj.matrix_world@v.co for v in obj.data.vertices])*100000-center
    x,y,depth=pts@across,pts@up,pts@front
    radial=np.hypot(x,y)
    assert depth.max()<.01 and abs(radial.min()-radius)<.01,label
    for angle in np.linspace(0,np.pi/2,4):
        r=radius+roll*(1-np.cos(angle))
        d=roll*(np.sin(angle)-1)
        assert np.count_nonzero((abs(radial-r)<.01)&(abs(depth-d)<.01))==segments,label
    print(label,'max projection (mm)',round(float(depth.max()),4))
bpy.ops.import_scene.fbx(filepath=str((root/'CockpitDetail.fbx').resolve()))
names={o.name for o in bpy.context.selected_objects}
assert {'CanopyHandle_Cylinder','Canopy latch bushing'} <= names
grip=bpy.data.objects['CanopyHandle_Cylinder']
points=np.array([grip.matrix_world@v.co for v in grip.data.vertices])*100000
assert np.allclose(points.min(0),[8080,-468,804],atol=.01)
assert np.allclose(points.max(0),[8180,-442,830],atol=.01)
assert not any(n.startswith(('Knurled cap','Toggle hardware')) for n in names)
for label,*_ in gauges:
    assert label not in names and label+' glass' in names
    assert not any(s.startswith(label+' lock') for s in names)
report=subprocess.check_output(['build/Release/Sim2027.exe','--check-vehicle',str(root/'F14Bv6.veh')],text=True)
cache=Path(re.search(r'cache "([^"]+)"',report)[1])
data=np.fromfile(cache/'geometry.bin','<f4').reshape(-1,12)
pbr=data[(data[:,8]<=-1)&(data[:,11]>=0)]
# All enamel parts must have alpha emission on the controlled channel,
# a nonzero tangent-normal slot and a separate packed ORM texture.
codes,counts=np.unique(pbr[:,11].astype(int),return_counts=True)
code,=[int(c) for c,n in zip(codes,counts) if n==triangles*3 and 32<=c%128<64]
color=(code&31)|((code>>15)<<5)
normal=((code>>7)&63)-1
orm,=set((-1-pbr[pbr[:,11]==code,8]).astype(int))
assert color!=orm and normal>=0
for key,slot,channels in [('paint',color,4),('normal',normal,2),('paint',orm,4)]:
    ext='rgba' if channels==4 else 'rg'
    pixels=np.fromfile(cache/f'{key}{slot}.{ext}',dtype=np.uint8,count=2048*2048*channels).reshape(-1,channels)
    assert np.ptp(pixels[:,:2],axis=0).min()>10
    if key=='paint' and slot==color:
        assert 0<np.mean(pixels[:,3]>0)<.02 and pixels[:,3].max()>150
print(triangles,'housing and knob triangles. Native paint, emission, normal and ORM verified.')
