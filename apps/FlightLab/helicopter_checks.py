"""Reproduce helicopter sweeps and feedback comparisons from the Sim2027 root."""
import argparse
import csv
import io
import math
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--exe", default="build/Release/FlightLab.exe")
parser.add_argument("--vehicle", default="AH64")
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
results = []


def sample(test, *options, vehicle=None, label="stock"):
    vehicle = vehicle or args.vehicle
    cmd = [args.exe, "-v", vehicle, "--test", test, "--unit", "kt", *options]
    call = subprocess.run(cmd, text=True, capture_output=True)
    if call.returncode not in (0, 2):
        raise RuntimeError(f"{cmd} {call.stderr}")
    rows = list(csv.DictReader(io.StringIO(call.stdout)))
    if not rows:
        raise RuntimeError(f"No rows from {cmd}")
    for row in rows:
        if not all(math.isfinite(float(v)) for v in row.values() if v):
            raise RuntimeError(f"Nonfinite value from {cmd}")
        results.append(dict(Vehicle=vehicle, Test=test, Configuration=label, **row))
    return rows


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


hover = sample("hover")[0]
check(hover["Feasible"] == "1", "No sea-level hover equilibrium")
level = sample("level-power", "--speed", "0:150:5")
check(abs(float(level[0]["Power_kW"]) / float(hover["Power_kW"]) - 1) < .01,
      "Zero-speed forward trim disagrees with hover")
sample("hover", "--alpha", "5:105:5")
sample("hover", "--altitude", "0:30000:1000")
sample("hover", "--fuel", "0.1:1:0.1")
sample("hover", "--isa", "-20:40:5")
for name, limits in [("rotor-stand", "0:1:.05"), ("tail-stand", "-1:1:.1")]:
    stand = sample(name, "--input", limits)
    check(all(r["Valid"] == "1" for r in stand), "Stand rejection")
sample("rotor-stand", "--prop", ".6:1:.05")
sample("hover-drift", "--duration", "60")
if args.vehicle == "AH64":
    check(sample("hover", vehicle="R44")[0]["Feasible"] == "1", "R44 hover")
    failure = sample("engine-out")[0]
    check(float(failure["Engine2_kW"]) == 0 and float(failure["Engine1_kW"]) > 0, "Shaft isolation")
gains = ["--set", "RollGain=.3", "--set", "PitchGain=.3", "--set", "YawGain=.3"]
for gain in (.3, .6, 1.):
    options = [part for axis in ("Roll", "Pitch", "Yaw") for part in ("--set", f"{axis}Gain={gain}")]
    sample("hover-drift", "--duration", "60", *options, label=f"experimental {gain}")
for test in ("roll-pulse", "pitch-pulse", "yaw-pulse", "collective-pulse", "roll-doublet",
             "pitch-doublet", "yaw-doublet", "gust", "rate-release", "bank-release", "pitch-release"):
    baseline = sample(test)[0]
    feedback = sample(test, *gains, label="experimental 0.3")[0]
    if test == "roll-pulse":
        off = sample(test, *gains, "--untrimmed", label="feedback disabled")[0]
        check(off == baseline, "Disabled feedback changed the baseline")
        check(feedback != baseline, "No response to gain changes")
        if args.vehicle == "AH64":
            check(float(feedback["PeakRoll_dps"]) < float(baseline["PeakRoll_dps"]), "Roll damping")
        for gain in (0.1, 0.6, 1.0):
            sample(test, "--set", f"RollGain={gain}", label=f"roll only {gain}")
        for axis in ("Roll", "Pitch", "Yaw"):
            sample(test, *gains, "--set", f"{axis}Gain=0", label=f"{axis} feedback off")
fields = list(dict.fromkeys(k for row in results for k in row))
with args.output.open("w", newline="") as stream:
    writer = csv.DictWriter(stream, fieldnames=fields)
    writer.writeheader()
    writer.writerows(results)
print(len(results), "samples,", sum(r["Valid"] == "0" for r in results), "infeasible or stopped")
