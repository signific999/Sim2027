"""Run from the Sim2027 root. The CSV trace is sampled at 10 Hz, metrics use 240 Hz."""
import argparse
import csv
import io
import math
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--exe", default="build/Release/FlightLab.exe")
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(exist_ok=True, parents=True)
summary, history = [], []


def flight(test, *options):
    cmd = [args.exe, "-v", "AH64", "--test", test, "--unit", "kt", "--untrimmed", *options]
    result = subprocess.run(cmd, text=True, capture_output=True)
    if result.returncode not in (0, 2):
        raise RuntimeError(f"{cmd}: {result.stderr}")
    data = list(csv.DictReader(io.StringIO(result.stdout)))
    if not data or not all(math.isfinite(float(v)) for r in data for v in r.values() if v):
        raise RuntimeError(f"Invalid results from {cmd}")
    return data


def save(name, rows):
    with (args.output / name).open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(dict.fromkeys(k for r in rows for k in r)))
        writer.writeheader()
        writer.writerows(rows)


def run(name, speed=5, *options, test="pilot-hover", trace=False):
    settings = ["--speed", str(speed), *options]
    for row in flight(test, *settings):
        summary.append(dict(Case=name, Test=test, Wind_kt=speed, **row))
    if trace:
        rows = flight(test, *settings, "--trace")
        keys = ["Time_s", "Wind_mps", "PilotRoll_pct", "PilotPitch_pct", "PilotPedal_pct",
                "PilotCollective_pct", "Forward_m", "Left_m", "HeightError_m", "HeadingError_deg", "Drift_m"]
        for row in rows[::24]:
            history.append(dict(Case=name, **{key: row[key] for key in keys}))
        for key in ["RollRMS_pct", "PitchRMS_pct", "PedalRMS_pct", "CollectiveRMS_pct", "InBox_pct"]:
            if rows[-1][key] != summary[-1][key]:
                raise RuntimeError(f"Trace and summary disagree on {key}")


run("Calm", 0, trace=True)
for speed in [2, 5, 10]:
    run(f"Reversing {speed} kt", speed, trace=True)
    run(f"Steady {speed} kt", speed, test="pilot-steady", trace=True)
run("10 kt stronger heading response", 10, "--heading-gain", "2", trace=True)
run("10 kt weaker heading response", 10, "--heading-gain", "0.47")
run("Reduced heading response", 5, "--heading-gain", "0.47")
run("Zero corrections", 0, "--authority", "0")
run("Initial roll rate 5 deg/s", 0, "--p", "5")
run("Transient rotor", 5, "--set", "MainSolver=1", "--set", "MainFlapDynamics=1", "--set", "MainHubModel=1")
for key, limits in [
        ("authority", "0:0.12:0.005"), ("delay", "0.1:0.4:0.025"),
        ("gain", "0.5:1.5:0.1"), ("slew", "0.05:0.5:0.05"),
        ("threshold", "0:0.01:0.002"), ("direction", "0:150:30"),
        ("hold", "2:10:2"), ("cg-forward", "-0.1:0.1:0.05"), ("cg-left", "-0.05:0.05:0.025"),
        ("cg-up", "-0.1:0.1:0.05"), ("fin-scale", "0:2:0.5"),
        ("ixx-scale", "0.5:1.5:0.25"), ("iyy-scale", "0.5:1.5:0.25"), ("izz-scale", "0.5:1.5:0.25")]:
    run(key, 5, "--"+key, limits)

axes = ["Forward m/s", "Left m/s", "Up m/s", "Roll rad/s", "Pitch rad/s", "Yaw rad/s",
        "Roll cyclic", "Pitch cyclic", "Pedals", "Collective"]
derivatives = [dict(Axis=axes[int(r["AxisID"])], **r) for r in flight("hover-derivatives")]
save("Pilot-workload.csv", summary)
save("Pilot-traces.csv", history)
save("Hover-derivatives.csv", derivatives)
print(len(summary), "conditions,", sum(r["Completed"]=="0" for r in summary), "stopped,", len(history), "trace points")
