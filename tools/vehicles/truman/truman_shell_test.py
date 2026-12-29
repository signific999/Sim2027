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
names=['bridge','BridgeFloor','BridgeStructure','BridgeGlass','GalleryPort','GalleryStarboard','IslandWindows','IslandFrames']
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

# Walking collision ignores the legacy render triangles. Check the sightlines
# separately, including oblique intrusions across the two lower stair lanes.
legacy=geometry(['hull_2','Hangar-Walls','HangarOutfit','deck_c','Hangar-Deckhead'])
def clear_segment(a,b):
    d=V(b)-V(a)
    p=legacy.ray_cast(V(a),d.normalized(),d.length)[0]
    assert p is None,(a,b,p)
for h in (.12,.65,1.25,1.65,2.02):
    for offset in (-.48,0,.48):
        z=-18.18+h
        clear_segment((1.76,-6.1+offset,z),(-19.84,-6.1+offset,z))
        clear_segment((-19.84+offset,-6.1,z),(-19.84+offset,-9.02,z))
        clear_segment((-19.84,-9.02+offset,z),(-22,-9.02+offset,z))
        floors=[-30.675,-27.55,-24.43,-21.31,-18.18]
        for bottom,top in zip(floors,floors[1:]):
            mid=(bottom+top)/2
            for x,front,rear in [(-22.69,bottom,mid),(-21.31,top,mid)]:
                clear_segment((x+offset,-9.85,front+h),(x+offset,-12.97,rear+h))
            clear_segment((-23.18,-13.65+offset,mid+h),(-20.82,-13.65+offset,mid+h))
windows=geometry(['IslandWindows'])
for y in (-2,-1.6,-1.1,-.8,0,.6,1.2,1.7,1.9):
    assert windows.ray_cast(V((-7,y,-4.1)),V((1,0,0)),4)[0] is not None,y
print('Lower route and curved lookout glazing verified')


# The upper two legacy sheets were above walking height but cut through
# the landing light. Test the full cavity up to the next landing slab.
for x in (-23.1,-22.55,-22,-21.45,-20.9):
    for y in (-9.72,-9.02,-8.49):
        clear_segment((x,y,-21.12),(x,y,-18.34))
print('Landing light cavity clear')


# Protect every office aperture against a reintroduced liner or locker.
opaque=geometry(['bridge','BridgeStructure','WatchStation','island','IslandFrames'])
for p,d in [*((V((x,-3.6,1.78)),V((0,-1,0))) for x in (7.12,8.65,10.17)),
            *((V((x,-3.6,1.78)),V((0,1,0))) for x in (9.39,10.42)),
            *((V((10.35,y,1.78)),V((1,0,0))) for y in (-3.21,-4.92))]:
    pane=windows.ray_cast(p,d,3)
    assert pane[0] is not None,p
    assert opaque.ray_cast(p,d,pane[3])[0] is None,p
office=geometry(['island','IslandRoom5','bridge'])
for height in (.15,.9,1.65,2.01):
    for y in (-1.61,-1.2,-.8):
        p=V((-.95,y,-6.08+height))
        assert office.ray_cast(p,V((-1,0,0)),2.45)[0] is None,p
print('Seven starboard windows and lookout entrance clear')


# A whole face stays within the opaque rectangle when every UV lies
# inside it. Include a margin for bilinear filtering and lower mip levels.
import numpy as np
atlas=bpy.data.images['island_75_2048.png']
assert tuple(atlas.size)==(2048,2048)
pixels=np.empty(len(atlas.pixels),np.float32)
atlas.pixels.foreach_get(pixels)
assert pixels.reshape(2048,2048,4)[2048-1664:2048-1472,1152:1408,3].min()>.999
for name in ('IslandFrames','BridgeStructure','SignalLid','FlagHatch','FlightHatch','HangarHatch','GalleryPort','GalleryStarboard'):
    mesh=bpy.context.scene.objects[name].data
    uv=mesh.uv_layers[0].data
    count=0
    for f in mesh.polygons:
        if mesh.materials[f.material_index].name!='IslandShell':continue
        count+=1
        for k in f.loop_indices:
            u,v=uv[k].uv
            assert 1170<=u*2048<=1380 and 1566<=(1-v)*2048<=1604,(name,f.index,u,v)
    if name in ('IslandFrames','BridgeStructure'):assert count>100
    print('Opaque paint',name,count)


# Check the actual openings, including legacy art that has no collision.
from runpy import run_path
entries=run_path('tools/vehicles/truman/truman_aft.py')['aft_entries']
legacy=geometry(['bridge','island','island_details','island_details.001','island_details_2','AftFrames','IslandFrames']+
                ['AftPass'+str(i) for i in range(2,9)])
for i,base in enumerate([-15.169,-12.15,-9.13,-6.08,-2.72,0,2.66],2):
    for height in (.14,.74,1.26,1.66,2.0):
        h=base+.042+height
        for offset in (-.31,0,.31):
            clear_segment((1.76,-6.1+offset,h),(4.5,-6.1+offset,h))
            clear_segment((4.5+offset,-6.1,h),(4.5+offset,-24.45,h))
            clear_segment((-.74,-14.68+offset,h),(4.5,-14.68+offset,h))
            clear_segment((-.74,-12.49+offset,h),(4.5,-12.49+offset,h))
            for x,y in entries.get(i,[]):
                a,b=(4.5,7.25) if x>0 else (-.47,-2.36)
                clear_segment((a,y+offset,h),(b,y+offset,h))
            if i>=6:clear_segment((7.28+offset,-16.45,h),(7.28+offset,-26.5,h))
            if i>=7:
                clear_segment((7.28+offset,-26.5,h),(7.28+offset,-29.79,h))
                clear_segment((.15,-30.31+offset,h),(6.48,-30.31+offset,h))
                clear_segment((-2.38+offset,-18.9,h),((-.44 if i==7 else -.81)+offset,-27.5,h))
# Catch the old painted door leaf beside the angled flight-deck exit.
clear_segment((-2.35,-19.3,-14),(-1.87,-19.3,-14))
# The foremast base is above head height but must not pierce the liner.
ceiling=geometry(['AftPass8'])
for x in (1.695,4.232):
    origin=V((x,-14,4.60))
    hit=ceiling.ray_cast(origin,V((0,0,1)),.44)[0]
    assert hit is not None and hit.z<4.982,hit
print('Aft corridors, cross aisles, galleries and 13 exterior openings clear')
