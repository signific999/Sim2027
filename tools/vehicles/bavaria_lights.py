"""Run in Blender on the editable Bavaria_Sport.blend from the project root."""
import bpy
from pathlib import Path
from math import pi, cos, sin
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree
import xml.etree.ElementTree as ET

if not bpy.app.background:
    raise RuntimeError('Use background Blender on the Bavaria source')
folder = Path('vehicles/Bavaria').resolve()
work = Path('build/bavaria-optics').resolve()
work.mkdir(exist_ok=True, parents=True)
scene = bpy.context.scene
body = scene.objects['Bavaria_Sport-3_Body_LOD0']
materials = bpy.data.materials
objects = [o for o in scene.objects if o.visible_get() and o.type == 'MESH']


def finish(name, rgb, roughness, metal=0., original=None):
    mat = materials.get(name) or materials.get(original or '') or materials.new(name)
    mat.name = name
    mat.diffuse_color = (*rgb, 1)
    mat.use_nodes = True
    surface = next(n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    for field, value in [('Base Color', (*rgb, 1)), ('Metallic', metal), ('Roughness', roughness)]:
        surface.inputs[field].default_value = value
    if name.startswith('Clearcoat_'):
        surface.inputs['Coat Weight'].default_value = 1.
        surface.inputs['Coat Roughness'].default_value = .08
    return mat


# The authored dark backing and trim were classified as glass by the importer.
# Glass_#1 contains the real windows, gauge cover and exterior lamp covers.
shadow = finish('Bavaria_Graphite', (.010, .012, .015), .68, original='Glass_#2')
paint = finish('Clearcoat_Bavaria_Solar', (.80, .71, .010), .27, .14, 'Body_Color_#1')
trim = finish('Body_Color_#3', (.032, .038, .044), .40, .28)
glazing = materials['Glass_#1']
cover = materials.get('Glass_Lens_Bavaria')
if not cover:
    cover = glazing.copy()
    cover.name = 'Glass_Lens_Bavaria'
for obj in (body, scene.objects['Trunk_LOD0']):
    mesh = obj.data
    if not mesh.materials.get(cover.name):
        mesh.materials.append(cover)
    for f in mesh.polygons:
        if mesh.materials[f.material_index] == glazing and abs((obj.matrix_world@f.center).x) > 1.85:
            f.material_index = mesh.materials.find(cover.name)

# These 40 authored triangles are the two angular guides around each beam pair.
guide = finish('Bavaria_DRL', (.28, .33, .40), .20, original='FogLight')
for name in ('LowBeam', 'HighBeam', 'ReverseLight'):
    finish(name, (.18, .215, .245), .18)
finish('TailLight', (.32, .002, .005), .19)
for name in ('Left_Indicator', 'Right_Indicator'):
    finish(name, (.42, .074, .002), .18)
finish('Clearcoat_Bavaria_Red', (.062, .002, .003), .22, original='DarkRed')
finish('Clearcoat_Bavaria_Reflector', (.20, .003, .002), .26, original='Reflector')
for image in bpy.data.images:
    if image.name == 'Panel_Indicators.png':
        image.filepath = '//textures/Interior/Panel_Indicators.png'

# Keep the original body shell. Round only sharp, sufficiently long fascia
# creases, avoiding the glass seats, controls, fender seams and wheel wells.
mesh = body.data
slot = mesh.materials.find(paint.name)
edges = {}
for f in mesh.polygons:
    for key in f.edge_keys:
        edges.setdefault(key, []).append(f)
weights = mesh.attributes.get('bevel_weight_edge') or mesh.attributes.new('bevel_weight_edge','FLOAT','EDGE')
for e in mesh.edges:
    fs = edges.get(e.key, [])
    a,b = [body.matrix_world@mesh.vertices[i].co for i in e.vertices]
    eligible = (len(fs)==2 and min(a.x,b.x)>1.90 and max(a.z,b.z)<.25 and
                all(f.material_index==slot and f.area>.0001 for f in fs) and
                (a-b).length>.05 and -.2 < fs[0].normal.dot(fs[1].normal)<.87)
    weights.data[e.index].value = float(eligible)
bevel = body.modifiers.get('Fascia edge radius') or body.modifiers.new('Fascia edge radius','BEVEL')
bevel.limit_method='WEIGHT'
bevel.width=.0016
bevel.segments=2
bevel.harden_normals=True
bevel.use_clamp_overlap=True
print('Selected bumper edges', sum(int(v.value) for v in weights.data))

# Build the separate fog projectors inside the existing lower cooling ducts.
# Add narrow cooling ribs on the existing opaque radiator, below the grille bars.
projector = finish('Bavaria_Projector', (.12, .14, .16), .16)
rim = finish('Clearcoat_Bavaria_Bezel', (.10, .115, .13), .25, .55)
fin = finish('Bavaria_Cooling', (.040, .048, .055), .46, .31)
hardware = [shadow, trim, rim, projector, fin]
verts, faces, ids = [], [], []


def ring(center, radius, offset, segments=24):
    result=[]
    for i in range(segments):
        a=2*pi*i/segments
        result.append(len(verts))
        verts.append(center + V((offset, radius*cos(a), radius*sin(a))))
    return result


def bridge(prev, curr, mat, close=True):
    for j in range(len(curr) if close else len(curr)-1):
        k=(j+1)%len(curr)
        faces.append((prev[j],prev[k],curr[k],curr[j]))
        ids.append(hardware.index(mat))


for side in (-1, 1):
    center = V((2.195,side*.549,-.239))
    prev = ring(center,.041,-.10)
    for radius,offset,mat in [(.041,-.006,shadow),(.039,-.001,trim),(.037,.000,trim),
                              (.034,.000,rim),(.031,-.005,shadow),(.027,-.006,rim),
                              (.021,.001,projector),(.011,.003,projector)]:
        curr=ring(center,radius,offset)
        bridge(prev,curr,mat)
        prev=curr
    faces.append(tuple(prev))
    ids.append(hardware.index(projector))

    backing = BVHTree.FromPolygons([body.matrix_world@v.co for v in mesh.vertices],
             [list(f.vertices) for f in mesh.polygons if mesh.materials[f.material_index]==shadow])
    for j in range(16):
        y=.058+.017*j
        z0,z1=max(-.284,-.295+max(0.,y-.23)*1.75), min(.091,.07+(y-.058)*.9)
        rows=[]
        for z in (z0,(z0+z1)*.5,z1):
            hit,_,_,_=backing.ray_cast(V((2.5,y*side,z)),V((-1,0,0)),.25)
            if hit is None:
                break
            rows.append([len(verts)+k for k in range(3)])
            verts.extend(hit+V((x,dy,0)) for x,dy in [(-.002,-.002),(.006,0),(-.002,.002)])
        for bottom,top in zip(rows,rows[1:]):
            bridge(bottom,top,fin,False)

name='Bavaria cooling and fog optics'
part=scene.objects.get(name)
detail=bpy.data.meshes.new(name)
detail.from_pydata(verts,[],faces)
assert not detail.validate()
for mat in hardware:
    detail.materials.append(mat)
for f, index in zip(detail.polygons,ids,strict=True):
    f.material_index=index
    f.use_smooth=hardware[index] in (rim,projector)
if not part:
    part=bpy.data.objects.new(name,detail)
    scene.collection.objects.link(part)
    part.parent=body.parent
    part.matrix_parent_inverse=part.parent.matrix_world.inverted()
else:
    old=part.data
    part.data=detail
    if old.users==0:
        bpy.data.meshes.remove(old)
detail.name=name
bpy.context.view_layer.update()
objects=[o for o in scene.objects if o.visible_get() and o.type=='MESH']
expected={e.get('Material') for e in ET.parse(folder/'Bavaria.veh').findall('Lights/Lens')}
assert len(expected)==8 and expected<={m.name for o in objects for m in o.data.materials if m}
assert all(o.name not in ('Bavaria_Sport-3_Body_LOD1','Bavaria_Sport-3_Body_LOD2') for o in objects)
print('Bavaria', len(objects), 'active meshes;', len(detail.loop_triangles), 'cooling and projector triangles')

bpy.ops.export_scene.fbx(filepath=str(work/'Bavaria_Sport.fbx'),use_visible=True,global_scale=.01,
    axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,
    object_types={'EMPTY','MESH'},use_mesh_modifiers=True,mesh_smooth_type='OFF',path_mode='AUTO')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(work/'Bavaria_Sport.blend'),copy=True,relative_remap=False)
