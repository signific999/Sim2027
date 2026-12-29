"""Run in the Sim2027 root. Produces one comparison CSV and an optional disc map."""
import argparse
import csv
import io
import math
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output", type=Path, required=True)
parser.add_argument("--disc", type=Path)
parser.add_argument("--exe", default="build/Release/FlightLab.exe")
args = parser.parse_args()
results = []


def run(test, mode, speed="0", vehicle="AH64", **settings):
    cmd = [args.exe, "-v", vehicle, "--test", test, "--unit", "kt", "--speed", speed,
           "--settle", "1", "--set", f"MainSolver={mode}"]
    for key, value in settings.items():
        cmd.extend(["--set", f"{key}={value}"])
    process = subprocess.run(cmd, capture_output=True, text=True)
    if process.returncode not in (0, 2):
        raise RuntimeError(process.stderr)
    rows = list(csv.DictReader(io.StringIO(process.stdout)))
    if not rows or not all(math.isfinite(float(x)) for row in rows for x in row.values() if x):
        raise RuntimeError(f"Bad results from {cmd}")
    for row in rows:
        if "speed" not in row:
            row["speed"] = speed
        results.append(dict(Vehicle=vehicle, Test=test, Overrides=str(settings), **row))
    return rows


def save(path, rows):
    fields = list(dict.fromkeys(k for r in rows for k in r))
    with path.open("w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)


for mode in [0, 1, 3, 4, 5, 2]:
    run("hover", mode)
    run("roll-pulse", mode)
    run("pitch-pulse", mode)
    run("level-power", mode, "0:150:15")
for nr, na in [(8, 36), (16, 36), (32, 36), (16, 18), (16, 72), (32, 72)]:
    settings = dict(RadialStations=nr, AzimuthStations=na)
    run("rotor-stand", 2, "0:60:60", **settings)
    run("hover", 2, **settings)
    run("level-power", 2, "120", **settings)
for inertia in [360, 540]:
    run("roll-pulse", 0, MainFlapInertia=inertia)
for hinge in [.045, .075]:
    run("roll-pulse", 0, MainHingeOffset=hinge)
for count in [4, 2]:
    run("hover", 0, vehicle="R44", MainBladeCount=count)
run("hover", 2, TailSolver=2)
save(args.output, results)
print(len(results), "points,", sum(row["Valid"] == "0" for row in results), "failed or stopped")
if args.disc:
    save(args.disc, run("rotor-disc", 2, "60", RadialStations=32, AzimuthStations=72))
