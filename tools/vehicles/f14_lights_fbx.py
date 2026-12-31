"""Blender 5.2 background check of original Tomcat FBX lens names, faces and fit."""
import xml.etree.ElementTree as ET
from pathlib import Path

import bpy
from io_scene_fbx import parse_fbx
from mathutils.bvhtree import BVHTree


def main():
    assert bpy.app.background, "Use an isolated background process"
    directory = Path("vehicles/F14B")
    source = str((directory/"f14_b_24_blender_x4.fbx").resolve())
    lamps = ET.parse(directory/"F14Bv6.veh").findall("Lights/AircraftLight[@LensObject]")
    assert len(lamps) == 14
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=source)
    root, _ = parse_fbx.parse(source)
    objects = next(e for e in root.elems if e.id == b"Objects")
    for lamp in lamps:
        name = lamp.get("LensObject")
        obj = bpy.data.objects[name]
        node = lamp.get("Node")
        if node:
            assert obj.name == node or obj.parent.name == node
        vertices = [(obj.matrix_world @ v.co) * (100 * .3048 * 3.1589) for v in obj.data.vertices]
        polygons = [tuple(p.vertices) for p in obj.data.polygons]
        if name in ("Fin_0", "LandingLight"):
            geometry = next(e for e in objects.elems if e.id == b"Geometry"
                            and e.props[1].split(b"\0")[0].decode() == name)
            raw = next(e.props[0] for e in geometry.elems if e.id == b"PolygonVertexIndex")
            assert list(raw) == [v for a,b,c in polygons for v in (a,b,~c)]
            if name == "Fin_0":
                assert lamp.get("LensFaces") == "0-15,48-55"
                assert len(polygons) == 56
                polygons = polygons[:16] + polygons[48:]
                assert all(vertices[v].x < -7.179 for face in polygons for v in face)
            else:
                assert len(polygons) == 14 and "LensFaces" not in lamp.attrib
        p = tuple(map(float, lamp.get("At").split()))
        hit = BVHTree.FromPolygons(vertices, polygons).find_nearest(p, .01)
        assert hit[0] is not None, lamp.attrib
        print(f"{name} offset {hit[3]*1000:.2f} mm")


if __name__ == "__main__":
    main()
