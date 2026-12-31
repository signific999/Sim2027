"""Check F-15D light anchors against the shipped exterior FBX in background Blender."""
from collections import Counter
from math import cos, sin, tau
from pathlib import Path
import xml.etree.ElementTree as ET

import bpy
from io_scene_fbx import parse_fbx
from mathutils import Vector
from mathutils.bvhtree import BVHTree

if not bpy.app.background:
    raise RuntimeError("Use a fresh background Blender process for the F-15D fixture")

folder = Path("vehicles/F15D").resolve()
root = ET.parse(folder / "f15c_all.veh")
mesh = root.find("MeshList")[1]
assert mesh.get("Filename") == "f15d-exterior.fbx"
assert not any(float(v.text) for v in mesh.find("Offset"))
assert mesh.find("Rotation") is None and mesh.find("CoordinateSystem") is None
scale = float(mesh.get("MeshScale")) * .3048 * 100  # FBX centimetres after Blender import
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(folder / mesh.get("Filename")))
bpy.context.view_layer.update()
scene = bpy.context.scene
fixtures = root.findall("Lights/AircraftLight")
raw, _ = parse_fbx.parse(str(folder / mesh.get("Filename")))
objects = {o.props[0]: o for o in next(c for c in raw.elems if c.id == b'Objects').elems}
links = next(c for c in raw.elems if c.id == b'Connections').elems


def check_object(f, names):
    name = f.get('LensObject')
    assert name in names and 'Lens' not in f.attrib and 'LensAxis' not in f.attrib
    model, = (key for key, o in objects.items() if o.id == b'Model'
              and o.props[1].split(b'\0')[0].decode() == name)
    geom, = (objects[c.props[1]] for c in links if c.props[2] == model
             and objects[c.props[1]].id == b'Geometry')
    indices = next(e for e in geom.elems if e.id == b'PolygonVertexIndex').props[0]
    faces, current = [], []
    for i in indices:
        current.append(i if i >= 0 else ~i)
        if i < 0:
            faces.append(tuple(current))
            current = []
    obj = scene.objects[name]
    assert faces == [tuple(p.vertices) for p in obj.data.polygons], name
    if name == 'Taxi light':
        assert f.get('LensFaces') == '24-31'
        assert all(len(faces[i]) == 3 and 25 in faces[i] for i in range(24, 32))
    elif name == 'TailFinCollisionLights':
        assert f.get('LensFaces') == '0-23'
        for i, face in enumerate(faces):
            assert all(((obj.matrix_world @ obj.data.vertices[j].co).z*scale > 3.32) == (i < 24)
                       for j in face)
    elif name in ('WingL', 'WingR.002'):
        left = name == "WingL"
        if f.get("Role") == "Position":
            lo, hi = (2, 17) if left else (91, 103)
        else:
            lo, hi = (0, 1) if left else (113, 114)
        assert f.get("LensFaces") == f"{lo}-{hi}" and "LensPatch" not in f.attrib
        lens = BVHTree.FromPolygons([(obj.matrix_world @ v.co)*scale for v in obj.data.vertices],
                                    faces[lo:hi+1])
        point, direction = vector(f, "At"), vector(f, "Axis").normalized()
        assert lens.ray_cast(point, -direction, .005)[0] is not None
    else:
        assert name == 'Landing lightBulb' and len(faces) == 8
    print(name, len(faces), 'raw FBX polygons verified')
assert Counter(f.get("Role") for f in fixtures) == dict(
    Position=3, AntiCollision=3, Formation=6, Flood=2, Refuel=1, Landing=1, Taxi=1)


def tree(names):
    vertices, faces = [], []
    for name in names:
        obj = scene.objects[name]
        base = len(vertices)
        vertices.extend((obj.matrix_world @ v.co)*scale for v in obj.data.vertices)
        faces.extend([base+i for i in f.vertices] for f in obj.data.polygons)
    return BVHTree.FromPolygons(vertices, faces)


def vector(f, field):
    return Vector(tuple(map(float, f.get(field).split())))


def check(f):
    role = f.get("Role")
    at, axis = vector(f, "At"), vector(f, "Axis").normalized()
    samples = [at]
    side = "L" if at.y > 0 else "R"
    limit = .04
    if role == "Position":
        rgb = vector(f, "RGB")
        if at.x < -6:
            names = ["FinPodsL.001"]
            assert side == "L" and min(rgb) > .75 and axis.x < -.95
            # The left lens aperture is an open ring in the FBX.
            limit = .055
        else:
            names = ["WingL" if side=="L" else "WingR.002"]
            assert (rgb.x > rgb.y) == (side == "L")
            assert axis.x > 0 and axis.y * at.y > 0
    elif role == "AntiCollision":
        assert vector(f, "RGB").x > .9
        assert 0 < float(f.get("On")) < float(f.get("Period"))
        names = ["TailFinCollisionLights" if at.x < -6 else "WingL" if side == "L" else "WingR.002"]
    elif role == "Formation":
        end = vector(f, "End")
        assert .30 < (end-at).length < .8 and at.y * axis.y > 0
        samples.extend(at.lerp(end, i/20) for i in range(1, 21))
        if abs(at.y) > 5:
            names = [side+"WingSlimmer", "WingL" if side == "L" else "WingR.002"]
        else:
            names = ["Fuselage.001"]
    elif role in ("Landing", "Taxi"):
        names = ["Landing lightBulb" if role == "Landing" else "Taxi light"]
        assert f.get("Gear") == "Down" and f.get("Mesh") == "1"
        assert f.get("Node") == scene.objects[names[0]].parent.parent.name == "Upper FWD oleo"
        assert axis.x > .9 and axis.z < 0
        assert root.find(f".//XMLSectionNodeName[@Name='{f.get('Node')}']") is not None
        limit = .02
    else:
        names = ["Fuselage.001"]
        limit = .055
        hit, point, _, _, obj, _ = scene.ray_cast(
            bpy.context.evaluated_depsgraph_get(), at/scale, axis, distance=float(f.get("Range"))/scale)
        assert hit and obj.name == ("Fins" if role == "Flood" else "FuelSlipwayDoor"), role
        assert point.y * at.y > 0
    mount = tree(names)
    if "LensObject" in f.attrib:
        assert f.get("Optical") == "true"
        check_object(f, names)
    elif role != "Formation":
        assert f.get("Optical") == f.get("Lens") == "true"
        radius = float(f.get("Aperture")) / 2
        assert 0 < radius <= float(f.get("Size"))
        if "LensAxis" in f.attrib:
            axis = vector(f, "LensAxis").normalized()
        u = axis.orthogonal().normalized()
        v = axis.cross(u)
        points = [at + radius*r*(u*cos(i*tau/48)+v*sin(i*tau/48))
                  for i in range(48) for r in (0, .25, .5, .75, 1)]
        gaps = [d-.08 for p in points
                for _, _, _, d in [mount.ray_cast(p+.08*axis, -axis, .18)] if d is not None]
        if gaps:
            print(role, "minimum emitting face clearance mm", round(min(gaps)*1000, 1))
            assert min(gaps) > .0005
    gap = max(mount.find_nearest(p)[3] for p in samples)
    print(role, names[0], f"maximum offset {gap*1000:.1f} mm")
    assert gap < limit, (role, names, gap)


for light in fixtures:
    check(light)
print("F-15D light fixtures passed")
