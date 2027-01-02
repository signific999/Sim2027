"""Rebuild the supplied Caligari stores with the installed COB importer.

blender --background --factory-startup --addons io_import_truespace_cob --python-exit-code 1 --python tools/vehicles/cook_munitions.py
"""
from pathlib import Path
import xml.etree.ElementTree as ET

from math import radians

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[2] / 'vehicles'


def material(name, rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    if bpy.app.version < (5, 0, 0):
        mat.use_nodes = True
    node = mat.node_tree.nodes.get('Principled BSDF')
    node.inputs['Base Color'].default_value = (*rgb, 1)
    return mat


def smooth_shell(mesh):
    # COB can split adjacent faces. Join coincident corners before deriving
    # sharp edges so cylinders shade continuously across material seams.
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=1e-6)
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    for poly in mesh.polygons:
        poly.use_smooth = True
    mesh.set_sharp_from_angle(angle=radians(40))


def cook(folder, source, shorten=0.0):
    directory = ROOT / folder
    lod = ET.parse(directory / (folder + '.veh')).find('MeshList/XMLMeshLOD')
    assert lod.find('CoordinateSystem').get('ScaleMode') == 'Meters'
    # Preserve the original legacy asset scale (feet per model unit) in the bake.
    scale = float(lod.get('MeshScale')) * .3048
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    bpy.ops.import_scene.cob(filepath=str(directory / source), import_materials=False)
    items = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    # Both COB stores point along +Y. Move the geometric midpoint onto the
    # attachment origin and bake into forward-left-up metres.
    xyz = [o.matrix_world @ v.co for o in items for v in o.data.vertices]
    origin = Vector([(min(c) + max(c)) / 2 for c in zip(*xyz)])
    rotation = Matrix(((0, 1, 0), (-1, 0, 0), (0, 0, 1))).to_4x4()
    transform = Matrix.Scale(scale, 4) @ rotation @ Matrix.Translation(-origin)
    body = material('Pearl grey', (.64, .70, .76))
    fin = material('Graphite', (.115, .145, .16))
    nose = material('Ivory', (.86, .85, .78))
    band = material('Amber', (1, .32, .016))
    glass = material('Lens', (.025, .055, .065))
    palette = {'Orange': band, 'WhiteNose': nose, 'MissileHead': fin, 'default': body}
    length = (max(v.y for v in xyz) - min(v.y for v in xyz)) * scale
    assert abs(length - float(lod.get('TrueLength')) * .3048) < .02
    for o in items:
        part = o.name.rsplit('_', 1)[-1]
        mesh = o.data
        mesh.transform(transform @ o.matrix_world)
        if shorten:
            # Remove length only between the forward band and radome.
            # Keep the mount datum, both fin sets, bore and nose profile.
            for v in mesh.vertices:
                v.co.x -= shorten * min(1., max(0., (v.co.x - .45) / .90))
        smooth_shell(mesh)
        o.parent = None
        o.matrix_world = Matrix.Identity(4)
        o.name = folder + '_' + part
        mesh.materials.clear()
        mesh.materials.append(palette[part])
        lens = folder == 'Sidewinder' and part == 'default'
        if lens:
            mesh.materials.append(glass)
        for poly in mesh.polygons:
            poly.material_index = int(lens and poly.center.x > length * .477)
        mesh.update()
    xs = [v.co.x for o in items for v in o.data.vertices]
    assert abs(max(xs) - min(xs) - (length - shorten)) < 1e-5
    # Native ufbx uses numerical FBX units. Cancel Blender's centimetre factor.
    bpy.ops.export_scene.fbx(filepath=str(directory / lod.get('Filename')), global_scale=.01,
                             axis_forward='-Y', axis_up='Z', bake_anim=False, object_types={'MESH'})
    print(folder, len(items), 'parts, length', round(max(xs) - min(xs), 3), 'm')


cook('Sidewinder', 'Sidewinder2.cob')
cook('Sparrow', 'Sparrow1_default.cob', shorten=.24)
