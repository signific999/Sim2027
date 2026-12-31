"""Inspect the installed Bavaria FBX with Blender, independently of the source file."""
import bpy
from collections import Counter
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import xml.etree.ElementTree as ET

if not bpy.app.background:
    raise RuntimeError('Run this check in background Blender')
folder = Path('vehicles/Bavaria').resolve()
root = ET.parse(folder / 'Bavaria.veh')
asset = root.find('MeshList/XMLMeshLOD')
scale = float(asset.get('MeshScale')) * .3048 * 100
assert not any(float(v.text) for v in asset.find('Offset'))
assert asset.find('Rotation') is None and asset.find('CoordinateSystem') is None
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(folder / asset.get('Filename')))

points, faces, names = [], [], []
for obj in bpy.context.scene.objects:
    if obj.type != 'MESH':
        continue
    base = len(points)
    points.extend((obj.matrix_world @ v.co)*scale for v in obj.data.vertices)
    for f in obj.data.polygons:
        faces.append([base+j for j in f.vertices])
        names.append(obj.data.materials[f.material_index].name)
counts = Counter(names)
assert 'Glass_#2' not in counts
assert counts['Clearcoat_Bavaria_Solar'] > 2700
assert counts['Bavaria_Graphite'] > 1500
assert counts['Bavaria_DRL'] == 40
assert counts['Glass_Lens_Bavaria'] == 90
expected = {f.get('Material') for f in root.findall('Lights/Lens')}
assert len(expected) == 8 and expected <= counts.keys()
assert sum(len(f)-2 for f in faces) < 23000
tree = BVHTree.FromPolygons(points, faces)


def surface(origin, direction, expected):
    p, normal, index, d = tree.ray_cast(origin, direction, 1.5)
    assert p is not None, (origin, direction, expected)
    assert names[index] == expected, (origin, names[index], expected)
    return p


def check_lens(y, z, material, rear=False):
    start = Vector((-3 if rear else 3, y, z))
    direction = Vector((1 if rear else -1, 0, 0))
    cover = surface(start, direction, 'Glass_Lens_Bavaria')
    diffuser = surface(cover + direction*.0002, direction, material)
    assert (cover-diffuser).length < .12


front = Vector((-1, 0, 0))
for side in (-1, 1):
    signal = 'Left_Indicator' if side > 0 else 'Right_Indicator'
    check_lens(.562*side, .089, 'LowBeam')
    check_lens(.745*side, .115, 'HighBeam')
    check_lens(.548*side, .036, 'Bavaria_DRL')
    check_lens(.580*side, .140, signal)
    check_lens(.405*side, .275, signal, True)
    check_lens(.400*side, .300, 'ReverseLight', True)
    check_lens(.600*side, .270, 'TailLight', True)
    surface(Vector((0, .25*side, .6)), -front, 'Glass_#1')
    surface(Vector((3, .16*side, .195)), front, 'Clearcoat_Bavaria_Solar')
    for y,z in ((.18,.11), (.13,-.05), (.50,-.26)):
        surface(Vector((3, y*side, z)), front, 'Bavaria_Graphite')
    bumper = surface(Vector((3, .88*side, -.26)), front, 'Clearcoat_Bavaria_Solar')
    surface(bumper+front*.0002, front, 'Bavaria_Graphite')
beams = [f for f in root.findall('Lights/Spot') if f.get('Size')]
assert len(beams) == 6
for beam in beams:
    p = Vector(tuple(float(beam.get(k)) for k in 'XYZ'))
    material = 'Bavaria_Projector' if beam.get('Source')=='Fog' else 'Glass_Lens_Bavaria'
    hit = surface(Vector((3, p.y, p.z)), front, material)
    assert 0 < p.x-hit.x < .015, (beam.attrib, hit)
print('Bavaria passed glass, grille, intake, fascia, optical alignment and lens material checks.')
