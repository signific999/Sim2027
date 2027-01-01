"""Build Zürich's airport in the existing Shared airport formats.

Run python tools/scenery/zurich_airport.py from the repository root.
Use --extract build/switzerland.osm.pbf to refresh the vector sources.
See airports/LSZH/Sources.md for provenance and simulation limits.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
from xml.etree import ElementTree as ET

from island_airports import cook
import numpy as np
import shapely as sh

ROOT = Path("airports/LSZH")


def extract(path):
    """Collect ways and multipolygons on the field, preserving courtyards."""
    import osmium as osm
    keys = ("aeroway", "building", "area:aeroway")
    reader = (osm.FileProcessor(str(path)).with_locations("flex_mem")
              .with_areas(osm.filter.KeyFilter(*keys))
              .with_filter(osm.filter.EntityFilter(osm.osm.WAY | osm.osm.AREA))
              .with_filter(osm.filter.KeyFilter(*keys)))
    factory = osm.geom.WKBFactory()
    layout, structures, boundaries = [], [], []
    for obj in reader:
        area = obj.is_area()
        if not area and obj.tags.get("aeroway") not in ("runway", "taxiway", "taxilane", "parking_position"):
            continue
        ring = next(iter(obj.outer_rings()), None) if area else obj.nodes
        if not ring or not ring[0].location.valid():
            continue
        x, y = ring[0].lon, ring[0].lat
        if not (8.51 < x < 8.59 and 47.43 < y < 47.50):
            continue
        air = obj.tags.get("area:aeroway") or obj.tags.get("aeroway")
        kind = obj.tags.get("building")
        if area:
            polygons = sh.from_wkb(factory.create_multipolygon(obj)).buffer(0)
            if air == "aerodrome" and polygons.contains(sh.Point(8.548, 47.458)):
                boundaries.append(polygons)
            elif air in ("apron", "taxiway", "taxilane"):
                for p in sh.get_parts(polygons):
                    layout.append([air, "", obj.tags.get("ref", ""), "yes", list(p.exterior.coords)])
            elif kind not in (None, "no", "roof") or air in ("hangar", "terminal"):
                for p in sh.get_parts(polygons):
                    structures.append((air if air in ("hangar", "terminal") else kind, p))
        elif air == "runway":
            print(obj.tags.get("ref"), (x, y), (ring[-1].lon, ring[-1].lat))
        elif obj.tags.get("area") != "yes" and len(ring) > 1:
            width = obj.tags.get("width", "").removesuffix(" m")
            if not re.fullmatch(r"\d+(\.\d+)?", width):
                width = ""
            if air == "parking_position":
                air, width = "taxilane", "7"
            layout.append([air, width, obj.tags.get("ref", ""), "", [(n.lon, n.lat) for n in ring]])
    if not boundaries:
        raise ValueError("Missing airport boundary")
    boundary = sh.union_all(boundaries)
    sh.prepare(boundary)
    features = [dict(type="Feature", properties={"kind": k}, geometry=sh.geometry.mapping(g))
                for k, g in structures if boundary.contains(g.representative_point())]
    layout = [row for row in layout if boundary.intersects(sh.LineString(row[-1]))]
    if len(layout) < 100 or len(features) < 10:
        raise ValueError("Incomplete Zürich airport survey")
    print("LSZH", len(layout), "paving features", len(features), "structures")
    for file, data in [("Layout.json", layout), ("Buildings.geojson", dict(type="FeatureCollection", features=features))]:
        (ROOT/file).write_text(json.dumps(data, separators=(",", ":")), encoding="utf8")


def profile(heights, position):
    """Same quarter-strip Hermite interpolation as airfield::Strip::profile."""
    t = np.clip(position, 0, 1)*4
    i = np.minimum(t.astype(int), 3)
    t -= i
    h = np.pad(heights, 1, mode="edge")
    a, b = h[i+1], h[i+2]
    m, n = (b-h[i])*.5, (h[i+3]-a)*.5
    return a+(b-a)*t*t*(3-2*t)+t*(1-t)*((1-t)*m-t*n)


def taxi_grade(lon, lat):
    """Interpolate orthometric runway heights over aprons and taxiways."""
    total = weights = 0
    for runway in ET.parse(ROOT/"Airport.xml").findall("Runway"):
        first, last, controls = (runway.find(k) for k in ("Start", "End", "Profile"))
        x, y, h = [float(first.get(k)) for k in ("Lon", "Lat", "Elevation")]
        u, v, k = [float(last.get(k)) for k in ("Lon", "Lat", "Elevation")]
        levels = [h, *(float(controls.get(a)) for a in ("Quarter", "Mid", "ThreeQuarter")), k]
        dx, dy = (u-x)*75400, (v-y)*111180
        a, b = (lon-x)*75400, (lat-y)*111180
        t = np.clip((a*dx+b*dy)/(dx*dx+dy*dy), 0, 1)
        w = 1 / (45**2+(a-t*dx)**2+(b-t*dy)**2)
        total += w*profile(levels, t)
        weights += w
    return total/weights


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--extract", type=Path)
    args = parser.parse_args()
    if args.extract:
        extract(args.extract)
    cook(ROOT, sample_height=taxi_grade, small=False)
    subprocess.run([sys.executable, "tools/scenery/airport_scenery.py", ROOT.name], check=True)
