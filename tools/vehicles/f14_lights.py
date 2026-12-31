"""Check the authored F-14B light points against actual cooked rest-pose surfaces."""
import argparse
import re
import subprocess
import xml.etree.ElementTree as ET
from collections import Counter
from pathlib import Path

import numpy as np


def surface_distance(triangles, point):
    """Closest projected face or edge point, also handling collapsed triangles."""
    a, b, c = triangles.transpose(1, 0, 2)
    normal = np.cross(b-a, c-a)
    length = np.linalg.norm(normal, axis=1)
    inside = length > 1e-10
    best = np.inf
    for start, stop in ((a,b), (b,c), (c,a)):
        offset, edge = point-start, stop-start
        inside &= (np.cross(edge, offset)*normal).sum(1) >= 0
        t = (offset*edge).sum(1) / np.maximum((edge*edge).sum(1), 1e-20)
        best = min(best, np.linalg.norm(offset-t.clip(0,1)[:,None]*edge, axis=1).min())
    if inside.any():
        d = ((point-a[inside])*normal[inside]).sum(1) / length[inside]
        best = min(best, np.abs(d).min())
    return best


def backed_by_surface(triangles, point, axis):
    """Nearest intersection along either direction of the lens normal must be behind it."""
    a, b, c = triangles.transpose(1, 0, 2)
    normal = np.cross(b-a, c-a)
    denom = normal @ axis
    valid = abs(denom) > 1e-10
    depth = ((point-a)*normal).sum(1) / np.where(valid, denom, np.inf)
    hit = point-depth[:,None]*axis
    for start, stop in ((a,b), (b,c), (c,a)):
        valid &= (np.cross(stop-start, hit-start)*normal).sum(1) >= 0
    return valid.any() and depth[valid][np.argmin(abs(depth[valid]))] > 0


def main():
    file = Path("vehicles/F14B/F14Bv6.veh")
    lamps = ET.parse(file).findall("Lights/AircraftLight")
    assert Counter(f.get("Role") for f in lamps) == dict(
        Position=7, AntiCollision=3, Taxi=1, Formation=10, Approach=3, Refuel=1)
    parser = argparse.ArgumentParser()
    parser.add_argument("--cache", type=Path, help="Use existing geometry offline, skipping loader checks")
    cache = parser.parse_args().cache
    if not cache:
        report = subprocess.check_output(["build/Release/Sim2027.exe", "--check-vehicle", file], text=True)
        assert f"aircraftLights={len(lamps)}" in report, "Rebuild the simulator with the aircraft light loader"
        cache = Path(re.search(r'cache "([^"]+)"', report)[1])
    index = (cache/"index.txt").read_text().splitlines()
    i = 1 + int(index[0].split()[2])
    i += 1 + int(index[i])
    nodes = index[i+1:i+1+int(index[i])]
    owner = {row.split('"')[1]:int(row.split()[0]) for row in nodes if row.split()[1]=="1"}
    i += 1 + len(nodes)
    geometry = np.fromfile(cache/"geometry.bin", "<f4").reshape(-1,12)
    surfaces = {}
    for row in index[i+1:i+1+int(index[i])]:
        mesh, node, glass, first, count, _ = map(int, row.split())
        if mesh == 1 and not glass:
            surfaces[node] = geometry[first:first+count,:3].astype(float).reshape(-1,3,3)
    worst = 0
    for f in lamps:
        assert f.get("Mesh", "1") == "1"
        node = owner[f.get("Node")] if f.get("Node") else -1
        p = np.fromstring(f.get("At"), sep=" ")
        q = np.fromstring(f.get("End", f.get("At")), sep=" ")
        assert (f.get("Role") == "Formation") == ("End" in f.attrib)
        if "LensObject" in f.attrib:
            assert f.get("Lens") is None and f.get("Optical")=="true"
            if "LensPatch" not in f.attrib:
                # Slot numbering depends on the other lamps. Identify the local
                # cover by its position and verify the original polygon count.
                markers = geometry[:,11]
                covers = geometry[(markers <= -3) & (markers > -20),:3].reshape(-1,3,3)
                radius = .14 if f.get("LensObject") == "LandingLight" else .23
                local = covers[np.linalg.norm(covers.mean(1)-p, axis=1) < radius]
                counts = {"Fin.001_0": (36,40), "LandingLight": (14,), "Fin_0": (24,)}
                assert len(local) in counts[f.get("LensObject")], (f.attrib, len(local))
                assert surface_distance(local,p)<.015
                continue
            assert f.get("LensPatch") == f.get("Aperture")
        samples = np.linspace(p, q, 5 if "End" in f.attrib else 1)
        if "End" not in f.attrib and "LensObject" not in f.attrib:
            assert f.get("Lens") == f.get("Optical") == "true"
            axis = np.fromstring(f.get("LensAxis", f.get("Axis")), sep=" ")
            axis /= np.linalg.norm(axis)
            u = np.cross(axis, np.eye(3)[np.argmin(abs(axis))])
            u /= np.linalg.norm(u)
            v = np.cross(axis, u)
            angle = np.arange(16)[:,None] * np.pi/8
            radius = float(f.get("Aperture"))/2
            assert .01 <= radius <= .12
            samples = np.vstack((p, p + radius*(np.cos(angle)*u + np.sin(angle)*v)))
        triangles = surfaces[node]
        mask = (triangles.min(1) <= samples.max(0)+.035) & (triangles.max(1) >= samples.min(0)-.035)
        nearby = triangles[mask.all(1)]
        assert len(nearby), f.attrib
        for sample in samples:
            d = surface_distance(nearby, sample)
            assert d <= .035, (f.attrib, sample, d)
            if "Lens" in f.attrib:
                assert backed_by_surface(nearby, sample, axis), (f.attrib, sample)
            worst = max(worst, d)
    print(f"{len(lamps)} lights, maximum offset from mounted surface {worst*1000:.1f} mm")


if __name__ == "__main__":
    main()
