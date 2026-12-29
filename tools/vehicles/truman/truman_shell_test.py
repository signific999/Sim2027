"""Run in background Blender on build/TrumanSource.blend after the VR export."""
from pathlib import Path
import bpy
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree

def geometry(names):
    vertices=[];polygons=[]
    for name in names:
        o=bpy.context.scene.objects[name]
        base=len(vertices)
        vertices.extend((o.matrix_world@v.co-V((9.14,-9,10.4604)))*3.87096 for v in o.data.vertices)
        polygons.extend(tuple(base+i for i in f.vertices) for f in o.data.polygons)
    return BVHTree.FromPolygons(vertices,polygons)

def check_views(tree):
    result={}
    for label,axis,sign in [('bow',1,1),('stern',1,-1),('port',0,-1),('starboard',0,1),('overhead',2,1)]:
        d=V();d[axis]=-sign
        w,h=((180,40) if axis==1 else (105,40) if axis==0 else (180,105))
        mask=set()
        for i in range(w):
            for j in range(h):
                p=V((i*.1-5.95,j*.1-6.55,j*.1-.55))
                if axis==0:p.y=i*.1-6.55
                p[axis]=(5 if axis==2 else 14 if axis==0 else 6.55)*sign
                if tree.ray_cast(p,d,(6 if axis==2 else 28 if axis==0 else 13.1))[0] is not None:
                    mask.add((i,j))
        result[label]=mask
    return result

assert bpy.app.background and 'bridge_interior' in bpy.context.scene.objects
original=geometry(['bridge'])
masks=check_views(original)
bpy.ops.wm.open_mainfile(filepath=str(Path.cwd()/'vehicles/Truman/Bridge.blend'))
names=['bridge','BridgeFloor','BridgeStructure','BridgeGlass','GalleryPort','GalleryStarboard']
updated=geometry(names)
for k,v in check_views(updated).items():
    retained=len(v & masks[k])/len(masks[k])
    extra=len(v-masks[k])/len(masks[k])
    print('Extra coverage',k,round(100*extra,2),'%',flush=True)
    print('Source coverage',k,round(100*retained,2),'%',flush=True)
    assert retained>.985 and extra<.025,(k,retained,extra)
# Check the actual outboard pane endpoints against the old window faces.
glass=bpy.context.scene.objects['BridgeGlass']
for v in glass.data.vertices:
    p=(glass.matrix_world@v.co-V((9.14,-9,10.4604)))*3.87096
    assert original.find_nearest(p)[3]<.003,p
# Opaque closure across every pane, including the last millimetres at mitres.
hood=geometry(['BridgeStructure'])
samples=0
for f in glass.data.polygons:
    a,b=[(glass.matrix_world@glass.data.vertices[i].co-V((9.14,-9,10.4604)))*3.87096
         for i in f.vertices[2:]]
    outward=V((0,0,1)).cross(b-a).normalized()
    for j in range(41):
        p=a.lerp(b,.001+.998*j/40)
        for z in (2.323,2.36,2.398,2.416):
            p.z=z
            assert hood.ray_cast(p+outward*.32,-outward,.24)[0] is not None,p
            samples+=1
print('Opaque header samples',samples)
# Probe the independent port and starboard apertures including the sliding
# door lights. A surrounding wall cannot stand in for a missing glass face.
fixed=geometry(['BridgeGlass'])
for side,x,y1,y2,door,cy in [(-1,-4.77,-.486,1.923,'GalleryPort',1.14),
                             (1,8.93,-2.341,1.921,'GalleryStarboard',-.46)]:
    leaf=bpy.context.scene.objects[door]
    windows=[f for f in leaf.data.polygons if leaf.data.materials[f.material_index].name=='Glass_Bridge']
    assert len(windows)==1
    doorGlass=BVHTree.FromPolygons([(leaf.matrix_world@v.co-V((9.14,-9,10.4604)))*3.87096 for v in leaf.data.vertices],
                                   [windows[0].vertices[:]])
    count=0
    for j in range(1,201):
        y=y1+(y2-y1)*j/201
        for k in range(1,41):
            z=1.343+.96*k/41
            p=V((x-side*.24,y,z));d=V((side,0,0))
            assert updated.ray_cast(p,d,.92)[0] is not None,(door,p)
            if abs(y-cy)>.501:
                assert fixed.ray_cast(p,d,.92)[0] is not None,(door,p)
            elif abs(y-cy)<.42 and z<1.9:
                assert doorGlass.ray_cast(p,d,.92)[0] is not None,(door,p)
            count+=1
    print(door,'side aperture samples',count)
# Compare actual slab heights across the whole bridge including the gallery.
slabs=geometry(names[:2])
for z,sign in [(2.405,1),(.15,-1)]:
    n=0
    for i in range(172):
        for j in range(97):
            x,y=i*.1-5.35,j*.1-6.15
            if .23<x<3.29 and y< -5.38:continue
            p=V((x,y,z));d=V((0,0,sign))
            a=original.ray_cast(p,d,.18)[0]
            if a is None or abs(a.z-(2.419 if sign>0 else 0))>.004:continue
            b=slabs.ray_cast(p,d,.18)[0]
            assert b is not None and abs(a.z-b.z)<.005,(p,a,b)
            n+=1
    print('Slab samples',z,n,flush=True)
    assert n>4000
# Match the in-engine walking route. Check all the fittings that have no collider.
path=[(-4,1.14),(-5.074,1.14),(-5.074,2.10),(-4.26,3.108),(8.44,3.108),
      (9.22,2.11),(9.22,-.46),(8,-.46)]
obstacles=geometry(names[:4]+['island','island_details','island_details.001','island_details_2','BridgeFittings','WatchStation'])
for a,b in zip(path,path[1:]):
    d=V((*b,0))-V((*a,0))
    for j in range(1,86):
        p=V((*a,j*.02))
        hit=obstacles.ray_cast(p,d.normalized(),d.length)
        assert hit[0] is None,(p,hit[0])
print('Gallery clear to 1.70 m')
