r"""Make and summarize a Shared Utah or Hawaii road replay from repository root.

python tools/diagnostics/road_regions.py
build\Release\Sim2027.exe --earth-renderer shared --earth-route build/road-regions.txt balanced roads
python tools/diagnostics/road_regions.py --report balanced

Uses 1280x720 offscreen frames. The results measure the complete scene, not
an isolated road pass. Archive reports before repeating the same preset.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import struct

POINTS = Path("tests/world/road_regions.txt")
ROUTE = Path("build/road-regions.txt")
FRAMES = 24
HAWAII = False


def locations():
    for line in POINTS.read_text().splitlines():
        if not line or line.startswith("#"):
            continue
        label, lon, lat, yaw = line.split()
        yield label, float(lon), float(lat), float(yaw)


def height(lon, lat):
    """Approximate the local MSL camera height with the same global DEM grid."""
    x, y = int((lon+180)*240), int((90-lat)*240)
    tile = (y//3600)*24 + x//3600
    with Path(f"data/earth/{tile}.bin").open("rb") as src:
        src.seek(2*((y % 3600)*3600+x % 3600))
        return struct.unpack("<h", src.read(2))[0]


def replay():
    for label, lon, lat, yaw in locations():
        alt = height(lon, lat) + 135
        east = 111320*math.cos(math.radians(lat)) if HAWAII else 84900
        north = 110800 if HAWAII else 111060
        for phase, hour in (("day", 19.5), ("night", 7)):
            # First settle all workers. Then advance along the road heading
            # at 40 m/s without including the teleport or warm-up in p95.
            for i in range(-3, FRAMES):
                travel = max(0, i)*40/60
                x = lon+math.sin(math.radians(yaw))*travel/east
                y = lat+math.cos(math.radians(yaw))*travel/north
                kind = "settle" if i == -3 else "warm" if i < 0 else phase
                yield f"{kind}_{label}", x, y, alt, yaw, -35, hour, 1, max(0,i)/60, 2 if i == -3 else 0


def p95(rows, key):
    values = sorted(float(r[key]) for r in rows)
    return round(values[math.ceil(.95*len(values))-1], 3)


def report(tier):
    root = Path("build-earth/hawaii-roads" if HAWAII else "build-earth/road-regions")/tier/"shared"
    with (root/"frames.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    if [r["case"] for r in rows] != [record[0] for record in replay()]:
        raise ValueError("Incomplete or mismatched road replay")
    settled = [r for r in rows if r["capture"] == "2"]
    results = {
        "peak_local_mib": max(float(r["local_mib"]) for r in rows),
        "peak_private_mib": max(float(r["private_mib"]) for r in rows),
        "max_pressure": max(int(r["pressure"]) for r in rows),
        "max_budget_fraction": round(max(float(r["local_mib"])/float(r["policy_mib"]) for r in rows), 4),
        "peak_road_tiles": max(int(r["road_tiles"]) for r in rows),
        "settle_p95_ms": p95(settled, "settle_ms"),
        "wet_probes": sorted({r["case"] for r in settled if int(r["wet"])}),
        "no_tiles": sorted({r["case"] for r in settled if not int(r["road_tiles"])}),
    }
    if HAWAII:
        del results["peak_road_tiles"], results["no_tiles"]
        results["island_regions"] = sorted({int(r["road_region"]) for r in settled})
    for phase in ("day", "night"):
        subset = [r for r in rows if r["case"].startswith(phase+"_")]
        results[phase] = {k+"_p95": p95(subset, k) for k in ("gpu_ms","frame_ms","stream_ms")}
    text = json.dumps(results, indent=2, allow_nan=False)
    (root/"road-summary.json").write_text(text+"\n")
    print(text)
    missing = results["island_regions"] != [1,2,3,4,5] if HAWAII else bool(results["no_tiles"])
    if results["wet_probes"] or missing or any(int(r["road_job"]) or int(r["regional_job"]) for r in settled):
        raise ValueError("Check water classification or missing/unsettled road coverage")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", choices=["balanced", "ultra"])
    parser.add_argument("--hawaii", action="store_true")
    args = parser.parse_args()
    if args.hawaii:
        HAWAII = True
        POINTS = Path("tests/world/hawaii_roads.txt")
        ROUTE = Path("build/hawaii-roads.txt")
    if args.report:
        report(args.report)
    else:
        ROUTE.parent.mkdir(parents=True, exist_ok=True)
        ROUTE.write_text("".join(" ".join(map(str, row))+"\n" for row in replay()))
        print(ROUTE)
