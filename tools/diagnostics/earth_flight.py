"""Summarize one or more --earth-flight logs. Empty XR logs fail qualification."""
import argparse
import csv
import math
from pathlib import Path


def summarize(path, seconds, budget):
    with path.open(newline="") as source:
        rows = [{k: float(v) for k, v in r.items()} for r in csv.DictReader(source)]
    if not rows:
        raise ValueError("no submitted frames")
    if any(i != r["frame"] or not all(map(math.isfinite, r.values()))
           or r["speed_mps"] <= 100 or r["agl_m"] <= 0
           or r["time_s"] <= (rows[i - 1]["time_s"] if i else 0)
           for i, r in enumerate(rows)):
        raise ValueError("invalid flight sample")
    if budget and any(not 0 < r["policy_mib"] <= budget for r in rows):
        raise ValueError("planner budget outside requested limit")
    xr = rows[-1]["xr_period_ms"] > 0
    hz = 90 if "-stereo" in path.stem else 60
    if seconds and (abs(rows[-1]["time_s"] - seconds) > (.1 if xr else .0001)
                    or (not xr and len(rows) != seconds * hz)):
        raise ValueError("incomplete duration or frame count")

    # Keep startup visible even when measuring sustained performance.
    steady = [r for r in rows if r["time_s"] > 2]
    if not steady:
        raise ValueError("need more than two seconds of flight")
    times = sorted(r["frame_ms"] for r in steady)
    worst = max(steady, key=lambda r: r["frame_ms"])
    start = max(r["frame_ms"] for r in rows if r["time_s"] <= 2)
    over = sum(r["frame_ms"] > 1000 / hz for r in steady) if not xr else None
    p50, p95, p99 = (times[math.ceil(p * len(times)) - 1] for p in (.5, .95, .99))
    km = sum(r["speed_mps"] * (r["time_s"] - (rows[i-1]["time_s"] if i else 0))
             for i, r in enumerate(rows)) / 1000
    print(f"{path.stem}  {len(rows)} frames  {km:.2f} km  "
          f"peak local {max(r['local_mib'] for r in rows):.0f} MiB  "
          f"published {rows[-1]['published']:g}  discarded {rows[-1]['discarded']:g}")
    print(f"  startup max {start:.2f} ms  sustained p50/95/99/max "
          f"{p50:.2f}/{p95:.2f}/{p99:.2f}/{times[-1]:.2f} ms  "
          + (f"XR missed slots {rows[-1]['xr_missed']:g}" if xr else
             f"over {hz} Hz budget {over}/{len(times)}"))
    gpu = sorted(r["gpu_ms"] for r in steady)
    print(f"  GPU p99 {gpu[math.ceil(.99 * len(gpu)) - 1]:.2f} ms  "
          f"peak speed {max(r['speed_mps'] for r in rows):.2f} m/s")
    print(f"  worst frame {worst['frame']:g}  GPU {worst['gpu_ms']:.3f} ms  "
          f"update {worst['update_ms']:.3f} ms  stream {worst['stream_ms']:.3f} ms  "
          f"peak stream {max(r['stream_ms'] for r in steady):.3f} ms")
    return rows


def summarize_passes(path, rows, flight):
    # Trace frames start at one. Loading draws use frame zero.
    with path.open(newline="") as source:
        reader = csv.DictReader(source)
        fields = [k for k in reader.fieldnames or [] if k.endswith("_ms")]
        totals = []
        for row in reader:
            frame = int(row["frame"])
            if frame == 0:
                continue
            if frame == len(totals) + 1:
                totals.append([])
            if frame != len(totals) or int(row["view"]) != len(totals[-1]) + 1:
                raise ValueError("out-of-order GPU trace")
            totals[-1].append([float(row[k]) for k in fields])
    views = 2 if "-stereo" in flight.stem or rows[-1]["xr_period_ms"] else 1
    if len(totals) != len(rows) or any(len(t) != views for t in totals):
        raise ValueError("trace view count mismatch")
    steady = []
    for record, pair in zip(rows, totals):
        values = list(map(sum, zip(*pair)))
        if abs(values[fields.index("gpu_ms")] - record["gpu_ms"]) > .001:
            raise ValueError("trace does not match flight")
        if record["time_s"] > 2:
            steady.append(values)
    print("  sustained mean GPU milliseconds per frame across all views")
    for key, samples in zip(fields, zip(*steady)):
        print(f"    {key:24} {sum(samples)/len(samples):.3f}")


def compare(reference, rows):
    if len(reference) != len(rows):
        raise ValueError("different sample counts")
    for key, tolerance in (("time_s", 1e-6), ("lon", 1e-7), ("lat", 1e-7),
                           ("alt_m", .01), ("speed_mps", .01)):
        error = max(abs(a[key] - b[key]) for a, b in zip(reference, rows))
        if error > tolerance:
            raise ValueError(f"{key} deviation {error} exceeds {tolerance}")
    print("  trajectory matches the first log")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    parser.add_argument("--seconds", type=int, help="expected duration for every supplied log")
    parser.add_argument("--budget", type=int, help="upper bound for the planner in MiB")
    parser.add_argument("--compare", action="store_true", help="require matching flight paths")
    parser.add_argument("--passes", type=Path, help="matching passes.csv for one profiled flight")
    args = parser.parse_args()
    if args.passes and len(args.logs) != 1:
        parser.error("--passes requires a single flight")
    if args.compare and len(args.logs) < 2:
        parser.error("--compare requires two or more logs")
    reference = None
    failed = False
    for path in args.logs:
        try:
            samples = summarize(path, args.seconds, args.budget)
            if args.passes:
                summarize_passes(args.passes, samples, path)
            if args.compare:
                if reference is None:
                    reference = samples
                else:
                    compare(reference, samples)
        except (OSError, ValueError, TypeError, KeyError) as error:
            print(f"{path}: {error}")
            failed = True
    raise SystemExit(int(failed))
