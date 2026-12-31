"""Offline Raceta exterior guide cook. Run from the project root with numpy.
Use a clean pre-fixture geometry.bin and its adjacent index.txt as input.
"""
import argparse
import json
from pathlib import Path
import shlex
import xml.etree.ElementTree as ET

import numpy as np


def unit(v):
    return v / np.linalg.norm(v)


def fmt(v):
    return " ".join(f"{x:.6f}" for x in v)


def read_mesh(folder):
    vertices = np.fromfile(folder / "geometry.bin", "<f4").reshape(-1, 12)
    index = iter((folder / "index.txt").read_text().splitlines())
    for n in range(2):
        for _ in range(int(next(index).split()[-1])):
            next(index)
    nodes = [shlex.split(next(index)) for _ in range(int(next(index)))]
    result = {}
    for _ in range(int(next(index))):
        mesh, node, glass, first, count, *_ = map(int, next(index).split())
        if mesh == glass == 0:
            name = nodes[node][2] if node >= 0 else ""
            assert name not in result
            result[name] = vertices[first:first + count].reshape(-1, 3, 12)
    return result, nodes


def skin(faces, p, axis):
    """Intersect a full line with the named owner and keep the outward surface."""
    v = faces[:, :, :3]
    pad = abs(axis) * .5 + .0001
    ok = ((v.max(1) >= p - pad) & (v.min(1) <= p + pad)).all(1)
    v, b, c = v[ok].transpose(1, 0, 2).astype(float)
    u, w = b - v, c - v
    q = np.cross(axis, w)
    z = np.cross(p - v, u)
    det = (q * u).sum(1)
    with np.errstate(invalid="ignore", divide="ignore"):
        beta = (q * (p - v)).sum(1) / det
        gamma = z @ axis / det
        t = (z * w).sum(1) / det
        hit = (beta >= -1e-6) & (gamma >= -1e-6) & (beta + gamma <= 1.000001) & (abs(t) < .5)
    assert hit.any(), p
    i = np.where(hit, t, -np.inf).argmax()
    n = unit(np.cross(u[i], w[i]))
    assert n @ axis > .5, (p, n)
    return p + axis * t[i], n


def tri(out, material, a, b, c):
    assert np.linalg.norm(np.cross(b - a, c - a)) > 1e-8
    out.append([material, *np.round([a, b, c], 6).tolist()])


def quad(out, material, a, b, c, d):
    tri(out, material, a, b, c)
    tri(out, material, a, c, d)


def strip(faces, p, q, axis, width):
    # Find only as many stations as necessary to follow the actual hull.
    def at(t):
        return skin(faces, (1-t)*p + t*q, axis)

    def span(a, b):
        x, n = at(a)
        y, m = at(b)
        for f in [.25, .5, .75]:
            z, _ = at(a + (b-a)*f)
            if np.linalg.norm(z - (x + (y-x)*f)) > .0008:
                assert b - a > .01
                mid = (a+b)/2
                return span(a, mid)[:-1] + span(mid, b)
        return [(x, n), (y, m)]

    guide = span(0., 1.)
    out = []
    # Lens, bevel, gasket and skirt. The last edge enters the hull by 4 mm.
    half = width / 2
    profile = [(-half-.009, -.004), (-half-.009, .003), (-half-.005, .006),
               (-half, .006), (half, .006), (half+.005, .006),
               (half+.009, .003), (half+.009, -.004)]
    rows = []
    for center, normal in guide:
        side = unit(np.cross(normal, q - p))
        rows.append([center + side*u + normal*h for u, h in profile])
    for row, nxt in zip(rows, rows[1:]):
        for i, kind in enumerate([0, 1, 3, 2, 3, 1, 0]):
            quad(out, kind, row[i], nxt[i], nxt[i+1], row[i+1])
        assert np.dot(np.cross(nxt[3]-row[3], row[4]-row[3]), axis) > 0
    for row in [rows[0], rows[-1][::-1]]:
        mid = np.mean(row,axis=0)
        for i in range(len(row)):
            tri(out, 0, mid, row[i-1], row[i])
    return [(row[3]+row[4])*.5 for row in (rows[0], rows[-1])], out


def flood(faces, origin, axis, radius, aim):
    base, n = skin(faces, origin, axis)
    # Bevel toward the light axis. Lower plane embeds into the existing casing.
    u = unit(np.cross(n, [0, 1, 0]))
    v = np.cross(n, u)
    aim = unit(aim)
    normal = unit(n*.60 + aim*.40)
    r = unit(np.cross(normal, [0, 1, 0]))
    s = np.cross(normal, r)
    out = []
    steps = 12 if radius > .03 else 8
    theta = np.arange(steps) * (2 * np.pi / steps)
    center = base + n*(radius*.58)
    def ring(size, h, seat=False):
        a, b = (u, v) if seat else (r, s)
        o, d = (base, n) if seat else (center, normal)
        return [o + radius*(size*(a*np.cos(t)+b*np.sin(t))+h*d) for t in theta]

    prev = ring(1.34, -.12, True)
    for k, size, h in [(0, 1.29, -.09), (1, 1.18, .04), (3, 1., 0.)]:
        row = ring(size, h)
        for j in range(steps):
            quad(out, k, prev[j-1], prev[j], row[j], row[j-1])
        prev = row
    apex = center + .07*radius*normal
    for j in range(steps):
        tri(out, 2, apex, prev[j-1], prev[j])
    return [apex], out


def channel(faces, code, sign, lo, hi):
    # Only the floor of the original inset or door bevel is a diffuser.
    # Positions and dimensions come from its two original triangles.
    c = faces[:, :, :3].mean(1) * [1, sign, 1]
    mask = (faces[:, 0, 11] == code) & ((c >= lo) & (c <= hi)).all(1)
    assert mask.sum() == 2
    pts = np.unique(faces[mask, :, :3].reshape(-1, 3), axis=0)
    assert pts.shape == (4,3)
    ordered = pts[np.argsort(pts[:, 2])]
    width = np.linalg.norm(ordered[1]-ordered[0])
    assert .03 < width < .06
    ends = ordered.reshape(2, 2, 3).mean(1)
    return (ends if code == 51972 else ends[::-1]), round(float(width),6)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?", default=Path("reference"))
    args = parser.parse_args()
    folder = args.folder.parent if args.folder.is_file() else args.folder
    mesh, nodes = read_mesh(folder)
    assert nodes[int(next(n[3] for n in nodes if n[2] == "RearDoorRamp"))][2] == "RearDoor"
    root = ET.parse("baseline/vehicles/Raceta/Raceta.veh")
    lights = root.findall("Lights/AircraftLight")
    result = {}
    for i, lamp in enumerate(lights):
        if lamp.get("Circuit") not in ["Formation", "Ramp", "Threshold"]:
            continue
        p = np.fromstring(lamp.get("At"), sep=" ")
        side = 1 if p[1] > 0 else -1
        owner = ""
        triangles = []
        if lamp.get("Circuit") == "Formation":
            end = np.fromstring(lamp.get("End"), sep=" ")
            if i in [56,59]:
                # Clear the break just above this sloping shoulder along both edges.
                p[2] = end[2] = .46
            wing = i in [4,5,25,26]
            if wing:
                # Keep the two guides clear of the printed registration on both panels.
                p[0]=end[0]=-5.48
                owner = "WingLeft" if side > 0 else "WingRight"
            axis = np.array([0,0,1] if wing else [0,side,0])
            width = float(lamp.get("Size"))
            points, triangles = strip(mesh[owner], p, end, axis, width)
        elif i in [15,36]:
            points, width = channel(mesh[owner],51972,side,[-12.59,1.04,-1.4],[-12.56,1.06,.4])
        elif i in [52,54]:
            owner = "RearDoor"
            points, width = channel(mesh[owner],36234,side,[-15,.43,-2.5],[-13.9,.45,-2])
        elif i in [53,55]:
            owner = "RearDoorRamp"
            points, width = channel(mesh[owner],35846,side,[-15.6,.515,-2.6],[-13.5,.56,-2])
        else:
            assert i in [14,35,58,61]
            if i in [58,61]:
                owner = "RearDoor"
                origin, axis, width = [-15.95,side*1.4,-2.82], [-1,0,0], .04
            else:
                origin, axis, width = [-12.78,side*.92,1.5], [0,0,-1], .11
            points, triangles = flood(mesh[owner],np.array(origin),np.array(axis),width*.5,
                                      np.fromstring(lamp.get("Axis"),sep=" "))
        if triangles:
            # Verify every lens corner and triangle center, including edges on
            # curved shoulder fairings. The parent mesh defines the anchor.
            axis = np.asarray(axis)
            verts = np.array([t[1:] for t in triangles])
            lo, hi = verts.min((0,1))-.2, verts.max((0,1))+.2
            faces = mesh[owner]
            faces = faces[((faces[:,:,:3].min(1)<=hi) & (faces[:,:,:3].max(1)>=lo)).all(1)]
            for kind, *pts in triangles:
                if kind != 2:
                    continue
                a,b,c = np.array(pts)
                assert np.cross(b-a,c-a) @ axis > 0
                for v in [a,b,c,(a+b+c)/3]:
                    contact, n = skin(faces, v, axis)
                    distance = (v-contact) @ n
                    assert .004 < distance < (.008 if len(points)==2 else width/2)
        entry = dict(At=fmt(points[0]), Diameter=width, triangles=triangles)
        if len(points)==2:
            entry["End"] = fmt(points[1])
        if owner:
            entry["Owner"] = owner
        result[str(i)] = entry
        print(i, owner or "body", entry["At"], entry.get("End", ""), len(triangles))
    assert len(result) == 20
    Path("tools/strips.json").write_text(json.dumps(result, separators=(",",":"))+"\n")


if __name__ == "__main__":
    main()
