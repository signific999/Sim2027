"""Compare rotor mechanics with rate feedback disabled. Run from the Sim2027 root."""
import argparse
import csv
import io
import math
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--exe", default="build/Release/FlightLab.exe")
parser.add_argument("--output", type=Path, required=True)
parser.add_argument("--traces", type=Path)
args = parser.parse_args()
points, traces = [], []


def evaluate(test, label, mode, dynamic, trace=False, amplitude=.05, duration=None, **changes):
    settings = dict(MainSolver=mode, MainFlapDynamics=dynamic, MainHubModel=dynamic, **changes)
    cmd = [args.exe, "-v", "AH64", "--test", test, "--untrimmed", "--input", str(amplitude)]
    if duration:
        cmd.extend(["--duration", str(duration)])
    if trace:
        cmd.append("--trace")
    for key, value in settings.items():
        cmd.extend(["--set", f"{key}={value}"])
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode not in (0, 2):
        raise RuntimeError(result.stderr)
    rows = list(csv.DictReader(io.StringIO(result.stdout)))
    if not rows or not all(math.isfinite(float(v)) for r in rows for v in r.values() if v):
        raise RuntimeError(f"Invalid record from {cmd}")
    for r in rows:
        if not r.get("MainRoll_Nm"):
            raise RuntimeError(f"Initial trim failed for {cmd}")
        metadata = dict(Configuration=label, Test=test, Command=amplitude, Duration_s=duration or (2 if test.startswith("head-") else 10))
        if trace:
            for axis in ("Roll", "Pitch"):
                for prefix in ("Arm", "Spring", "Shaft", "Main", "Net", "Other"):
                    key = prefix + axis + "_Nm"
                    metadata[key] = r[key]
            for key in ("Time_s", "HeadResponse_Nm", "HeadCross_Nm", "FlapSin_deg", "FlapCos_deg",
                        "MainLat_deg", "MainLong_deg", "Valid", "StopCode"):
                metadata[key] = r[key]
            traces.append(metadata)
        else:
            points.append(dict(metadata, **r))


configs = [("Analytical", 0, 0), ("Linear steady", 1, 0), ("Linear transient", 1, 1),
           ("Tables steady", 2, 0), ("Tables transient", 2, 1)]
for label, mode, dynamic in configs:
    for axis in ["roll", "pitch"]:
        test = "head-" + axis + "-pulse"
        for amount in (.05, -.05):
            evaluate(test, label, mode, dynamic, amplitude=amount)
        if args.traces:
            evaluate(test, label, mode, dynamic, trace=True)
        evaluate(axis+"-pulse", label, mode, dynamic)
    evaluate("hover-drift", label, mode, dynamic, amplitude=0, duration=60)
    evaluate("roll-pulse", label, mode, dynamic, duration=1)

for key, values in [("MainFlapInertia", [360, 540, 720, 900]),
                    ("MainHingeOffset", [.0382, .045, .075]),
                    ("MainFlapStiffness", [10000, 25000])]:
    for value in values:
        if key=="MainFlapInertia":
            evaluate("hover-drift", f"{key}={value}", 1, 1, amplitude=0, duration=60, **{key:value})
            evaluate("roll-pulse", f"{key}={value}", 1, 1, duration=1, **{key:value})
        for test in ("head-roll-pulse", "roll-pulse", "pitch-pulse"):
            evaluate(test, f"{key}={value}", 1, 1, **{key: value})


def save(path, rows):
    with path.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(dict.fromkeys(k for row in rows for k in row)))
        writer.writeheader()
        writer.writerows(rows)


save(args.output, points)
if args.traces:
    save(args.traces, traces)
print(len(points), "points,", sum(r["Valid"] == "0" for r in points), "stopped,", len(traces), "trace samples")
