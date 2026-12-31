"""Check F-16C light clearance and gear aiming in background Blender from the repo root."""
from collections import Counter
from pathlib import Path
import re
import sys
import subprocess
import xml.etree.ElementTree as ET

import bpy
from mathutils import Quaternion, Vector
from mathutils.bvhtree import BVHTree
from math import radians, degrees, atan2

if not bpy.app.background:
    raise RuntimeError("Run the check in a separate Blender process with -b --factory-startup")

file = Path("vehicles/F16/f-16.veh")
xml = ET.parse(file)
lights = xml.findall("Lights/AircraftLight")
assert Counter(l.get("Role") for l in lights) == dict(
    Position=7, AntiCollision=1, Formation=2, Flood=2, Refuel=6, Landing=1, Taxi=1)
assert xml.find("Lights").get("FormationOnStart") == "false"
base = xml.find("MeshList/XMLMeshLOD")
scale = float(base.get("MeshScale")) * .3048 * 100  # Blender's default FBX import converts cm to m.
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str((file.parent / base.get("Filename")).resolve()))
scene = bpy.context.scene
objects = {o.name: o for o in scene.objects if o.type == 'MESH'}
surfaces = {}


def clearance(p, name):
    if name not in surfaces:
        o = objects[name]
        surfaces[name] = BVHTree.FromPolygons(
            [(o.matrix_world @ v.co) * scale for v in o.data.vertices],
            [tuple(f.vertices) for f in o.data.polygons])
    return surfaces[name].find_nearest(p)[3]


# Use the native pivot and axis. The rig rotates around the negative section angle.
if "--cache-index" in sys.argv:
    index_path = Path(sys.argv[sys.argv.index("--cache-index") + 1])
else:
    report = subprocess.run(["build/Release/Sim2027.exe", "--check-vehicle", file],
                            capture_output=True, text=True, check=True)
    assert f"aircraftLights={len(lights)}" in report.stdout, "Rebuild Sim2027 with exterior light support"
    cache = Path(re.search(r'cache "([^"]+)"', report.stdout)[1])
    index_path = cache / "index.txt"
index = index_path.read_text().splitlines()
row, = [line.split() for line in index if ' 0 "FrontGearDoor" -1 ' in line]
pivot = Vector(tuple(map(float, row[4:7])))
axis = Vector(tuple(map(float, row[7:10])))
door = xml.find("Controls/Sections/XMLAxisSection[@Name='NoseGearDoor']")
assert door.findtext("RotationType") == "XAxis"
opened = Quaternion(axis, radians(-float(door.findtext("Min"))))


def vec(light, name):
    return Vector(tuple(map(float, light.get(name).split())))


for light in lights:
    role = light.get("Role")
    p = vec(light, "At")
    direction = vec(light, "Axis").normalized()
    if role == "Position":
        if p.x < -4:
            seat = "AftPosLight2"
        else:
            side = "Red" if p.y > 0 else "Green"
            seat = side + "PosLight1" if p.x > 0 else "Wing" + side + "PosLight"
            assert vec(light, "RGB")[int(p.y < 0)] == 1
            assert direction.y * p.y > 0
    elif role == "AntiCollision":
        seat = "AntiCollisionStrobe"
        assert 0 < float(light.get("On")) < float(light.get("Period"))
        for label in ("Location", "VRLocation"):
            eye = xml.find(f".//XMLOperatorPosition/{label}")
            offset = Vector((float(eye.findtext("Z")), -float(eye.findtext("X")),
                             float(eye.findtext("Y")))) * .3048
            assert degrees(direction.angle(offset - p)) > float(light.get("HalfAngle"))
    elif role == "Formation":
        seat = "RadarDomeTop" if p.z > 0 else "LowFormationLlight"
        if p.z > 0:
            buried = objects["FwdFormationLight"]
            for face in buried.data.polygons:
                center = buried.matrix_world @ face.center
                hit, loc, _, _, cover, _ = scene.ray_cast(
                    bpy.context.evaluated_depsgraph_get(), center + Vector((0, 0, .15 / scale)),
                    Vector((0, 0, -1)))
                assert hit and cover.name == seat and loc.z > center.z
    elif role == "Flood":
        seat = "RadarDomeTop"
        assert direction.y * p.y < 0 and direction.z > 0
    elif role == "Refuel":
        seat = "Tail" if p.x < 0 else "RadarDomeTop"
    else:
        seat = "FrontGearDoor"
        assert light.get("Node") == seat and light.get("Mesh") == "0" and light.get("Gear") == "Down"
        deployed = pivot + opened @ (p - pivot)
        aim = opened @ direction
        angle = degrees(atan2(aim.z, aim.x))
        print(role, "deployed", deployed, "elevation", round(angle, 3))
        assert -1.3 < deployed.z < -.9 and abs(aim.y) < .001
        expected = -5.14 if role == "Landing" else -11.31
        assert abs(angle - expected) < .1
    assert light.get("Optical") == "true"
    diameter = float(light.get("Aperture"))
    assert .015 < diameter < .16
    gap = clearance(p, seat)
    if seat == "FrontGearDoor":
        # The thin door edge has no lens. Only the door shares the deployed
        # transform, so exclude the stowed gear bay surround from rim tests.
        assert light.get("Lens") == "true"
        u = direction.orthogonal().normalized()
        for k in range(32):
            q = p + (Quaternion(direction, radians(k*11.25)) @ u) * diameter * .5
            assert surfaces[seat].ray_cast(q, direction, .05)[0] is None
    else:
        assert light.get("LensObject") == seat and light.get("Lens") is None
        if seat.startswith("Wing"):
            indices = [face.index for face in objects[seat].data.polygons
                       if ((objects[seat].matrix_world @ face.center).z * scale > .012) == (p.z > 0)]
            assert indices == (list(range(5, 10)) if p.z > 0 else list(range(5)))
            assert light.get("LensFaces") == f"{indices[0]}-{indices[-1]}"
        if seat.endswith("PosLight1"):
            duplicate = objects[light.get("LensDuplicate")]
            assert len(duplicate.data.polygons) == len(objects[seat].data.polygons) == 4
            source = objects[seat]
            for a, b in zip(source.data.polygons, duplicate.data.polygons):
                assert ((source.matrix_world @ a.center - duplicate.matrix_world @ b.center)
                        * scale).length < .001
            for v in duplicate.data.vertices:
                assert clearance((duplicate.matrix_world @ v.co) * scale, seat) < .001
        if seat in ("RadarDomeTop", "Tail"):
            assert gap < float(light.get("LensPatch")) / 2
    # Avoid burying emitters in the skin. Check the first 25 cm in the rest pose.
    blocked = scene.ray_cast(bpy.context.evaluated_depsgraph_get(), p / scale,
                             direction, distance=.25 / scale)[0]
    assert not blocked, (seat, p, direction)
    print(role, seat, "distance to mounting surface (mm)", round(1000 * gap, 2))
    assert gap < .04, (seat, p, gap)

print("F-16C light anchors, colors and door alignment passed")
