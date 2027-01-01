"""Cook Northern Utah airports from bundled vectors and published runway ends.

From repository root, run python tools/scenery/northern_utah.py.
Use --extract build/utah.osm.pbf to refresh OpenStreetMap geometry first.
See airports/NOTICE.md for sources and approximation limits.
"""
import argparse
import json
import math
from pathlib import Path
import re
import subprocess
import sys
from xml.etree import ElementTree as ET

from island_airports import cook
import numpy as np

# Published length and width in feet, endpoints (runway number, latitude N
# D-MM, longitude W D-MM, elevation ft MSL, markings, PAPI angle, displacement ft).
FIELDS = {
    "KOGD": [
        (8107, 150, ("03", "41-11.281573", "112-01.249218", 4472.5, "precision", 3, 0),
                    ("21", "41-12.228047", "112-00.003480", 4409.0, "nonprecision", 3, 854)),
        (5195, 100, ("17", "41-12.052905", "112-00.898067", 4436.4, "basic", 3, 0),
                    ("35", "41-11.197652", "112-00.894055", 4457.4, "basic", 3, 0)),
    ],
    "KSVR": [
        (5862, 100, ("16", "40-37.651188", "111-59.656697", 4603.2, "basic", 3, 0),
                    ("34", "40-36.694408", "111-59.490025", 4601.9, "nonprecision", 3, 0)),
    ],
    "KBTF": [
        (4634, 70, ("17", "40-52.470525", "111-55.651722", 4236.1, "basic", 3.5, 389),
                   ("35", "40-51.707372", "111-55.648175", 4237.1, "basic", 3.5, 391)),
    ],
    "KLGU": [
        (9020, 100, ("17", "41-48.350697", "111-50.858415", 4456.8, "precision", 3, 0),
                    ("35", "41-46.867517", "111-50.952522", 4456.4, "precision", 3, 0)),
        (4075, 60, ("10", "41-47.457580", "111-51.905740", 4440.1, "basic", 0, 0),
                   ("28", "41-47.099450", "111-51.147833", 4449.7, "basic", 0, 0)),
    ],
    "KHCR": [
        (6898, 75, ("04", "40-28.541362", "111-26.295962", 5583.0, "nonprecision", 0, 0),
                   ("22", "40-29.274755", "111-25.160452", 5636.8, "nonprecision", 4, 0)),
    ],
    "KBMC": [
        (8900, 100, ("17", "41-33.991505", "112-03.742883", 4229.5, "nonprecision", 3, 0),
                    ("35", "41-32.526370", "112-03.725782", 4229.6, "nonprecision", 3, 0)),
    ],
    "KSPK": [
        (6500, 100, ("12", "40-09.062175", "111-40.576700", 4523.9, "nonprecision", 3, 0),
                    ("30", "40-08.341028", "111-39.546085", 4528.8, "nonprecision", 3, 0)),
    ],
    "42U": [
        (3904, 50, ("03", "41-08.701067", "111-46.339333", 4943.0, "basic", 0, 212),
                   ("21", "41-09.140000", "111-45.718500", 5020.0, "basic", 0, 214)),
    ],
    "KTVY": [
        (6102, 100, ("17", "40-37.255487", "112-21.056843", 4273.1, "precision", 3, 0),
                    ("35", "40-36.250910", "112-21.036445", 4321.1, "basic", 3, 122)),
    ],
    "KENV": [
        (10002, 150, ("08", "40-43.136435", "114-02.605480", 4229.7, "precision", 3, 0),
                     ("26", "40-43.137240", "114-00.441043", 4226.4, "precision", 3, 0)),
        (8002, 100, ("12", "40-43.572248", "114-02.579503", 4236.7, "nonprecision", 0, 0),
                    ("30", "40-42.641192", "114-01.354318", 4224.3, "nonprecision", 3, 0)),
    ],
}
FT = 0.3048
NAMES = {"KOGD": "Ogden-Hinckley", "KSVR": "South Valley Regional", "KBTF": "Skypark",
         "KLGU": "Logan-Cache", "KHCR": "Heber Valley", "KBMC": "Brigham City Regional",
         "KSPK": "Spanish Fork Municipal", "42U": "Morgan County",
         "KTVY": "Tooele Valley", "KENV": "Wendover"}
# Quadratic corrections in metres make the secondary grades meet the primary
# centreline at each crossing while preserving the published end heights.
MID_RISE = {("KOGD", "17"): 1.80353, ("KENV", "12"): -0.64649}
APPROACH = {("KLGU", "17"): "MALSR", ("KTVY", "17"): "MALSR"}
PAPI_RIGHT = {("KTVY", "17")}
UNLIT = {("42U", "03")}


def degrees(value):
    d, m = map(float, value.split("-"))
    if not 0 <= m < 60:
        raise ValueError(value)
    return d + m / 60


def definition(code, rows):
    airport = ET.Element("Airport", ICAO=code, GroundMap="Local", Entry=code.lower(),
                         Name=NAMES[code], Zone="Mountain Standard Time")
    points = []
    for length, width, a, b in rows:
        runway = ET.SubElement(airport, "Runway", Start=a[0], End=b[0],
                               Width=f"{width*FT:.3f}", Material="Asphalt", Shoulder="1",
                               Crown="0.005", Wear="0.35", Rubber="0.38", Seed=a[0],
                               Markings=a[4], EndMarkings=b[4])
        if (code, a[0]) in UNLIT:
            runway.set("Lights", "off")
        for tag, (number, lat, lon, height, _, slope, displaced) in zip(("Start", "End"), (a, b)):
            x, y, z = -degrees(lon), degrees(lat), height * FT
            points.append((x, y, z))
            end = ET.SubElement(runway, tag, Lon=f"{x:.10f}", Lat=f"{y:.10f}", Elevation=f"{z:.3f}")
            if displaced:
                end.set("Displaced", f"{displaced*FT:.3f}")
            if slope:
                end.set("PAPI", "right" if (code, number) in PAPI_RIGHT else "left")
                end.set("Slope", str(slope))
            if (code, number) in APPROACH:
                end.set("Approach", APPROACH[code, number])
        rise = MID_RISE.get((code, a[0]), 0)
        if rise:
            profile = ET.SubElement(runway, "Profile")
            for attr, t in zip(("Quarter", "Mid", "ThreeQuarter"), (.25, .5, .75)):
                h = FT * (a[3] + t*(b[3]-a[3])) + 4*t*(1-t)*rise
                profile.set(attr, f"{h:.3f}")
        x0, y0, _ = points[-2]
        metres = math.hypot((x-x0)*111500*math.cos(math.radians(y)), (y-y0)*111100)
        if abs(metres - length * FT) > 5 or (int(a[0])-int(b[0])) % 36 != 18:
            raise ValueError(f"Check runway coordinates for {code} {a[0]}")
    folder = Path("airports") / code
    folder.mkdir(exist_ok=True)
    ET.indent(airport)
    (folder / "Airport.xml").write_text(ET.tostring(airport, encoding="unicode")+"\n")
    return np.array(points)


def extract(source, sites):
    import osmium
    from shapely.geometry import Polygon, Point
    outlines = {}
    layouts = {code: [] for code in sites}
    buildings = {code: [] for code in sites}
    centers = {k: v[:, :2].mean(axis=0) for k, v in sites.items()}
    low, high = np.min(list(centers.values()), axis=0), np.max(list(centers.values()), axis=0)

    class Utah(osmium.SimpleHandler):
        def way(self, way):
            air = way.tags.get("aeroway")
            kind = way.tags.get("building")
            if air not in ("aerodrome", "taxiway", "taxilane", "apron") and kind in (None, "no"):
                return
            if not way.nodes or not way.nodes[0].location.valid():
                return
            x, y = way.nodes[0].lon, way.nodes[0].lat
            if not (low[1]-.023 <= y <= high[1]+.023 and low[0]-.032 <= x <= high[0]+.032):
                return
            for code, (cx, cy) in centers.items():
                if abs(x-cx) > .032 or abs(y-cy) > .023:
                    continue
                if not all(p.location.valid() for p in way.nodes):
                    continue
                coords = [(p.lon, p.lat) for p in way.nodes]
                if air == "aerodrome" and coords[0] == coords[-1]:
                    outline = Polygon(coords).buffer(0)
                    if outline.contains(Point(cx, cy)):
                        outlines[code] = outline
                elif air in ("taxiway", "taxilane", "apron"):
                    width = way.tags.get("width", "")
                    if not re.fullmatch(r"\d+(\.\d+)?", width):
                        width = ""
                    layouts[code].append([air, width, way.tags.get("ref", ""), way.tags.get("area", ""), coords])
                elif kind and len(coords) >= 4 and coords[0] == coords[-1]:
                    buildings[code].append((kind, coords))
    Utah().apply_file(str(source), locations=True, idx="flex_mem")
    for code in sites:
        folder = Path("airports") / code
        if not layouts[code]:
            raise ValueError(f"No taxiway data for {code}")
        features = []
        for kind, coords in buildings[code]:
            if code in outlines:
                if not outlines[code].contains(Point(coords[0])):
                    continue
            elif kind not in ("hangar", "terminal", "transportation"):
                continue
            features.append(dict(type="Feature", properties=dict(kind=kind),
                                 geometry=dict(type="Polygon", coordinates=[coords])))
        print(code, len(layouts[code]), len(features), "boundary", code in outlines)
        (folder/"Layout.json").write_text(json.dumps(layouts[code], separators=(",", ":")))
        (folder/"Buildings.geojson").write_text(json.dumps(dict(type="FeatureCollection", features=features), separators=(",", ":")))


def grade(code, points):
    """Approximate taxi grades from the surrounding runway profiles, in metres MSL."""
    east = 111500 * math.cos(math.radians(points[:, 1].mean()))
    north = 111100

    def sample(lon, lat):
        total, weights = 0, 0
        for i, ((x, y, h), (u, v, k)) in enumerate(points.reshape(-1, 2, 3)):
            dx, dy = (u-x)*east, (v-y)*north
            a, b = (lon-x)*east, (lat-y)*north
            t = np.clip((a*dx+b*dy)/(dx*dx+dy*dy), 0, 1)
            w = 1 / (50**2 + (a-t*dx)**2 + (b-t*dy)**2)
            rise = MID_RISE.get((code, FIELDS[code][i][2][0]), 0)
            total += w * (h+t*(k-h)+4*t*(1-t)*rise)
            weights += w
        return total / weights
    return sample


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--extract", type=Path, help="Geofabrik Utah OSM .pbf")
    parser.add_argument("--fields", nargs="+", choices=FIELDS, help="Cook only the selected airfields")
    args = parser.parse_args()
    sites = {k: definition(k, FIELDS[k]) for k in args.fields or FIELDS}
    if args.extract:
        extract(args.extract, sites)
    for code, points in sites.items():
        cook(Path("airports")/code, sample_height=grade(code, points), small=FIELDS[code][0][1] <= 100)
    subprocess.run([sys.executable, "tools/scenery/airport_scenery.py", *sites], check=True)


if __name__ == "__main__":
    main()
