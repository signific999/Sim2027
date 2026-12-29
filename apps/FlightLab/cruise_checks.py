"""Run from the Sim2027 root. Compare independent FlightLab pitch trim experiments."""
import argparse
import csv
import io
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--exe", default="build/Release/FlightLab.exe")
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(exist_ok=True, parents=True)
rows = []


def run(case, settings, test="transition-trim", speed="100:150:1"):
    command = [args.exe, "-v", "AH64", "--test", test, "--unit", "kt", "--speed", speed]
    for setting in settings.split():
        command.extend(["--set", setting])
    result = subprocess.run(command, capture_output=True, text=True)
    data = list(csv.DictReader(io.StringIO(result.stdout)))
    if result.returncode not in (0, 2) or not data:
        raise RuntimeError(f"{command} {result.stderr}")
    rows.extend(dict(Case=case, Settings=settings, Test=test, **r) for r in data)
    if test == "transition-trim":
        valid = [r for r in data if r["Valid"] == "1"]
        pitch = next((float(r["PitchInput"]) for r in valid if float(r["speed"]) == 120), None)
        print(case, "last valid", valid[-1]["speed"] if valid else "-", "pitch at 120", pitch)


for case, settings in [
    ("Aircraft", ""), ("Previous tail", "TailTrackFlow=0"),
    ("3 deg down", "RigStabDeg=3"), ("6 deg down", "RigStabDeg=6"),
    ("3 deg up", "RigStabDeg=-3"), ("Horizontal tail removed", "RigStabScale=0"),
    ("Additional 3 deg mast tilt", "RigMastDelta=3"),
    ("Reduced drag area", "DragX=2"), ("Longbow drag check", "DragX=3.195"), ("15 deg pitch travel", "RigPitchScale=1.5"),
    ("Schedule experiment", "StabMode=1 StabHighDeg=3"),
    ("Extended travel probe", "TailTrackFlow=1 RigStabDeg=3 RigPitchScale=1.5"),
    ("Numerical linear blades", "MainSolver=1"),
]:
    run(case, settings)
    if case in ("Aircraft", "Previous tail", "3 deg down", "Schedule experiment"):
        for axis in ("pitch", "roll", "yaw"):
            run(case, settings, f"forward-{axis}-pulse", "60:120:10")
        run(case, settings, "transition-trim", "0:90:10")
    if case in ("Aircraft", "Previous tail"):
        run(case, settings, "pilot-hover", "0:10:5")
        run(case, settings, "forward-yaw-pulse", "0:50:10")

with (args.output / "AH64-cruise.csv").open("w", newline="") as f:
    writer = csv.DictWriter(f, list(dict.fromkeys(k for row in rows for k in row)))
    writer.writeheader()
    writer.writerows(rows)
