"""Measure the existing Raceta light faces from the unmodified native FBX cook.

Run python tools/raceta_reuse.py [reference/geometry.bin] from the source root.
The pre-fixture native geometry is required. No FBX mutations or new triangles.
"""
import json
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

import numpy as np

path = Path(sys.argv[1] if len(sys.argv) > 1 else "reference/geometry.bin")
lights = ET.parse("vehicles/Raceta/Raceta.veh").findall("./Lights/AircraftLight")
mesh = np.fromfile(path, "<f4").reshape(-1, 3, 12)
verts = mesh[:, :, :3].astype(float)
codes = mesh[:, 0, 11]
centers = verts.mean(axis=1)
edges = verts[:, 1:] - verts[:, :1]
normal = np.cross(edges[:, 0], edges[:, 1])
areas = np.linalg.norm(normal, axis=1) / 2
normal /= np.maximum(2 * areas[:, None], 1e-12)
regions = []
changes = {}
selected = set()


def region(index, code, target, widths, count):
    """The material code and complete 3D box must match. Never use node or face order."""
    mask = (codes == code) & (np.abs(centers - target) < widths).all(axis=1)
    assert mask.sum() == count, (index, code, mask.sum(), count)
    assert selected.isdisjoint(np.flatnonzero(mask)), index
    selected.update(np.flatnonzero(mask))
    lo, hi = centers[mask].min(axis=0) - .001, centers[mask].max(axis=0) + .001
    assert np.array_equal(mask, (codes == code) & ((centers > lo) & (centers < hi)).all(axis=1))
    vec = lambda p: "{" + ", ".join(f"{x:.6f}" for x in p) + "}"
    regions.append(f"{{{index}, {code}, {vec(lo)}, {vec(hi)}}},")
    return mask


def surface(index, circuit, mask, axis, target=None, diameter=None):
    """Pin the glare origin to the visible face with a half-mm depth bias."""
    assert lights[index].get("Circuit") == circuit
    assert np.any(mask)
    if target is None:
        target = np.average(centers[mask], axis=0, weights=areas[mask])
    unit = np.array(axis) / np.linalg.norm(axis)
    start = np.array(target) + .05 * unit
    # Intersect the visible aperture and check for occluders in the outgoing direction.
    v = start - verts[:, 0]
    h = np.cross(-unit, edges[:, 1])
    q = np.cross(v, edges[:, 0])
    dot = lambda a, b: np.sum(a * b, axis=1)
    with np.errstate(invalid="ignore", divide="ignore"):
        det = dot(edges[:, 0], h)
        u = dot(v, h) / det
        w = dot(-unit, q) / det
        t = dot(edges[:, 1], q) / det
        hit = (u >= -1e-6) & (w >= -1e-6) & (u+w <= 1.000001)
    depth = t[mask & hit].min()
    assert abs(depth - .05) < .03, (index, depth)
    assert t[hit].min() >= depth - .0001, (index, depth, t[hit].min())
    point = start - (depth - .0005) * unit
    if diameter is None:
        area = np.sum(areas[mask] * np.maximum(0., dot(normal[mask], unit)))
        diameter = 2. * np.sqrt(area / np.pi)
    changes[str(index)] = {"At": " ".join(f"{x:.6f}" for x in point),
                           "End": "", "Diameter": round(float(diameter), 5)}


def frame(forward):
    x = np.array(forward) / np.linalg.norm(forward)
    y = np.cross([0, 0, 1], x)
    y /= np.linalg.norm(y)
    return np.column_stack([x, y, np.cross(x, y)])


def surface_gap(point, triangles, axis, backing=False):
    # Signed perpendicular stand-off above the exterior skin. For the old
    # recess check the first backing surface directly behind each triangle.
    a = triangles[:, 0]
    b, d = triangles[:, 1] - a, triangles[:, 2] - a
    h = np.cross(axis, d)
    v = point - a
    r = np.cross(v, b)
    dot = lambda x, y: np.sum(x*y, axis=1)
    with np.errstate(invalid="ignore", divide="ignore"):
        det = dot(b, h)
        u, w, t = dot(v, h)/det, dot(axis, r)/det, dot(d, r)/det
        hits = t[(u >= 0) & (w >= 0) & (u+w <= 1)]
    return -max(hits[hits <= 0] if backing else hits)


def fit_nose(index, sign, nose, pods, front):
    # The original four lenses sit *inside* a closed recess between two skins.
    # Re-seat each whole assembly on the broad fixed cheek just above the chine.
    # No duplicated lens, cut faces or new trim. A 12 mm nominal stand-off lets
    # the existing skirt and the pod bases intersect both sloping skin triangles.
    pivot = np.average(centers[front], axis=0, weights=areas[front])
    old = frame([.913, -.367*sign, -.178])
    new = frame([.567, .778*sign, .272])
    axis = new[:, 0]
    rotation = new @ old.T
    angle = np.arccos((np.trace(rotation)-1)*.5)
    skew = (rotation - rotation.T) * (.5 * angle / np.sin(angle))
    rot = [skew[2, 1], skew[0, 2], skew[1, 0]]
    side = (centers[:, 0] > 15) & (centers[:, 1]*sign > 1)
    skin = verts[side & np.isin(codes, [18070, 18199])]
    interior = verts[side & (codes != 35)]
    assert all(0 < surface_gap(q, interior, old[:, 0], True) < .081
               for q in centers[nose | pods])
    mount = np.array([17.81, 2.65*sign, -1.73])
    mount += axis * (.012 - surface_gap(mount, skin, axis))
    mask = nose | pods
    verts[mask] = (verts[mask] - pivot) @ rotation.T + mount
    edges[mask] = edges[mask] @ rotation.T
    normal[mask] = normal[mask] @ rotation.T
    for group in [nose, pods]:
        # Check both the buried and exposed halves of every component.
        unique = np.unique(verts[group].reshape(-1, 3), axis=0)
        gaps = np.array([surface_gap(q, skin, axis) for q in unique])
        assert min(abs(gaps)) > .006
        assert np.sum(gaps > 0) == np.sum(gaps < 0)
    surface(index, "Nav", front, axis, mount)
    fmt = lambda v: " ".join(f"{x:.9f}" for x in v)
    changes[str(index)].update(Pivot=fmt(pivot), Rotate=fmt(rot), Shift=fmt(mount-pivot))


for sign, offset in [(1, 0), (-1, 21)]:
    # Flat rear diffuser and its edge bevels.
    tail = region(offset + 1, 35, [-13.15, 2.1*sign, 1.88], [.02, .13, .1], 14)
    surface(offset + 1, "Nav", tail & (normal[:, 0] < -.98), [-1, 0, 0])

    # Long forward cover and three discrete auxiliary lamp pods immediately below.
    nose = region(offset + 9, 35, [16.28, 3.*sign, -1.65], [.17, .34, .09], 22)
    pods = region(offset + 9, 35, [16.28, 3.*sign, -1.82], [.17, .34, .05], 30)
    front = nose & (normal[:, 0] > .9)
    assert front.sum() == 6 and (pods & (normal[:, 0] > .9)).sum() == 6
    fit_nose(offset + 9, sign, nose, pods, front)

    # Both nozzles have eleven fan triangles. Three on the port disc use a
    # separate material, yet share the same plane, hub and perimeter.
    hub = [-13.91296, sign*5.60885, .33144]
    size = [.002, .6, .6]
    disc = region(offset + 17, 32775, hub, size, 8 if sign > 0 else 11)
    if sign > 0:
        disc |= region(offset + 17, 35846, hub, size, 3)
    assert np.linalg.norm(verts[disc] - hub, axis=2).max() < .592
    assert (normal[disc, 0] < -.999).all()
    # Axle occludes the centre. Use a real open slot just above the hub.
    surface(offset + 17, "Main", disc, [-1, 0, 0], np.array(hub) + [0, 0, .28])

    # Existing bespoke wing shader remains in control of these 63 triangles.
    # Its two illumination maxima are projected onto the curved diffuser.
    wing = (codes == 35) & (centers[:, 1]*sign > 13.5) & (centers[:, 2] > 2.8)
    assert wing.sum() == 63
    surface(offset, "Nav", wing, [0, sign, .4], [-8.60, sign*13.78, 2.918], .48)
    for pulse in [offset+2, offset+3]:
        surface(pulse, "Strobe", wing, [0, sign, .5], [-8.79, sign*13.73, 2.922], .48)

assert len(selected) == 154
for i in (0, 1, 2, 3, 9, 17):
    pos = lambda i: np.fromstring(changes[str(i)]["At"], sep=" ")
    assert np.linalg.norm(pos(i) - pos(i+21) * [1,-1,1]) < .0001
Path("src/vehicles/raceta/reuse.inc").write_text(
    "// Generated by tools/raceta_reuse.py from the original exterior cook.\n" + "\n".join(regions) + "\n")
Path("tools/reuse.json").write_text(json.dumps(changes, indent=2) + "\n")
print(f"Verified {len(selected)} reused faces, 126 wing faces, {len(changes)} fixture records.")
