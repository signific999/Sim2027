"""Parallel-build Earth qualification. Run from the repo root."""
import argparse
import csv
import json
import math
import os
from pathlib import Path
import statistics
import subprocess
import time

from PIL import Image, ImageChops, ImageStat
from earth_phase1 import EXE, route
from earth_phase1_report import metrics, require

ROOT = Path("build-earth/phase5")
BUDGET = 3481
CYCLES = 12
TIERS = ("balanced", "ultra")
ENGINES = ("classic", "shared")


def replay(cycles):
    for row in route(cycles):
        # Save orbital passes too, with matching simulation time in both paths.
        if row[0] == "orbit" and row[8] == .5:
            row = (*row[:9], 1)
        yield row


def run():
    ROOT.mkdir(exist_ok=True)
    starts = []
    env = os.environ.copy()
    env.pop("SIM2027_PROFILE", None)
    for tier in TIERS:
        for engine in ENGINES:
            folder = ROOT / tier / engine
            folder.mkdir(parents=True, exist_ok=True)
            args = [EXE, "--earth-renderer", engine]
            if tier == "balanced" and engine == "shared":
                args += ["--earth-budget", str(BUDGET)]
            path = folder / "test.route"
            for trial in range(3):
                cycles = (CYCLES if engine == "shared" else 3) if trial == 2 else 0
                with path.open("w") as dst:
                    for row in replay(cycles):
                        print(*row, file=dst)
                print(tier, engine, trial, cycles, flush=True)
                start = time.perf_counter()
                first = None
                with (folder / f"run{trial}.log").open("w") as log, subprocess.Popen(
                        [*args, "--earth-route", path, tier], env=env,
                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as proc:
                    for line in proc.stdout:
                        if line.strip() == "Earth first frame":
                            first = round(time.perf_counter() - start, 3)
                        log.write(line)
                    require(proc.wait() == 0 and first, f"Failed {folder} trial {trial}")
                starts.append(dict(tier=tier, engine=engine, trial=trial, seconds=first))
                (ROOT / "starts.json").write_text(json.dumps(starts, indent=2))


def audit(tier, engine, starts):
    folder = ROOT / tier / engine
    with (folder / "frames.csv").open() as f:
        rows = [{k: v if k == "case" else float(v) for k, v in r.items()} for r in csv.DictReader(f)]
    cycles = CYCLES if engine == "shared" else 3
    expected = list(replay(cycles))
    require(len(rows) == len(expected), f"Incomplete replay {folder}")
    visits = []
    reference = {}
    for i, (r, e) in enumerate(zip(rows, expected)):
        require(r["frame"] == i and r["case"] == e[0] and r["capture"] == e[9]
                and all(math.isfinite(v) for k, v in r.items() if k != "case")
                and all(abs(r[k]-v) < 1e-5 for k, v in zip(("lon","lat","alt"), e[1:4])), f"Bad frame {folder} {i}")
        if engine == "shared" and tier == "balanced":
            require(0 < r["policy_mib"] <= BUDGET, "Planner ceiling ignored")
        if r["case"] != "settled":
            continue
        arrival, end = rows[i-1], rows[i+30]
        island = r["lon"] < -140
        key = "island_skip" if island else "utah_skip"
        if engine == "shared":
            require(r["patch_active"] and r[key] == (2 if tier == "balanced" else 0),
                    f"Missing detail {folder} {i}")
            require(r["utah_skip"] == 5 if island else r["island_skip"] == -1, "Old region retained")
        ready = all(arrival[k] == r[k] for k in (key, "windows", "patch_active", "road_region"))
        # Compare every return with the first visit in this same process.
        path = folder / f"{i+30}.rgba"
        frame = Image.frombytes("RGBA", (1280,720), path.read_bytes()).convert("RGB")
        original = reference.setdefault(island, frame)
        repeat = statistics.mean(ImageStat.Stat(ImageChops.difference(frame, original)).mean)
        visits.append(dict(repeat_mae=repeat, site="Oahu" if island else "Salt Lake", ready=ready,
                           settle_ms=r["settle_ms"], gpu=end["local_mib"], private=end["private_mib"]))
    measured = [r for r in rows if r["case"] in ("orbit", "descent", "resident")]
    stats = metrics(measured)
    stats["long_frames"] = [
        {**{k:r[k] for k in ("frame","case","lon","lat","alt","regional_job","frame_ms","gpu_ms","stream_ms","submit_ms","completion_ms")},
         "delta_local_mib":r["local_mib"]-rows[int(r["frame"])-1]["local_mib"]}
        for r in measured if r["frame_ms"] > 1000/60]
    stats["starts_s"] = [s["seconds"] for s in starts if s["tier"] == tier and s["engine"] == engine]
    require(len(stats["starts_s"]) == 3, "Missing startup timing")
    stats.update(visits=visits, private_peak=max(r["private_mib"] for r in rows))
    stats["memory"] = {}
    for site in ("Oahu", "Salt Lake"):
        samples = [v for v in visits if v["site"] == site]
        stats["memory"][site] = {
            key: [round(s[key], 2) for s in samples] for key in ("gpu", "private")}
    return rows, stats


def report():
    starts = json.loads((ROOT / "starts.json").read_text())
    results, issues = {}, []
    summary = ["# Earth readiness", "",
               "Time to first offscreen frame includes launch. Windows and driver caches may be warm.",
               "Frame statistics cover orbital, descent and resident samples only. All times in ms except startup.", "",
               "|Preset|Renderer|Starts (s)|Frames|p99|Max|Over 16.67|Ready on arrival|Peak local MiB|Peak private MiB|",
               "|---|---|---|---:|---:|---:|---:|---:|---:|---:|"]
    gallery = ['<meta charset="utf-8"><title>Earth comparisons</title>',
               '<style>body{background:#121820;color:#eee;font:16px system-ui}img{width:49%}</style>',
               '<h1>Earth comparisons</h1>Classic on the left, Shared on the right. Click for full resolution.']
    for tier in TIERS:
        pair = []
        for engine in ENGINES:
            rows, stats = audit(tier, engine, starts)
            pair.append(rows)
            results[f"{tier}-{engine}"] = stats
            late = sum(not v["ready"] for v in stats["visits"])
            print(tier, engine, "startup", stats["starts_s"], "p99/max/over", stats["p99"],
                  stats["maximum"], stats["over"], "late", late, "peak MiB", stats["peak_mib"])
            visits = len(stats["visits"])
            summary.append(f"|{tier}|{engine}|{' / '.join(map(str,stats['starts_s']))}|{stats['frames']}|"
                           f"{stats['p99']:.2f}|{stats['maximum']:.2f}|{stats['over']}|{visits-late}/{visits}|"
                           f"{stats['peak_mib']}|{stats['private_peak']:.0f}|")
            if max(v["repeat_mae"] for v in stats["visits"]) > 1:
                issues.append(f"{tier} {engine} resident captures changed by more than one RGB level on average")
            if engine == "shared":
                for site, memory in stats["memory"].items():
                    samples = memory["gpu"]
                    if all(b > a for a,b in zip(samples, samples[1:])) and samples[-1]-samples[0] > 1:
                        issues.append(f"{tier} {site} local usage rose every visit by over 1 MiB total")
            if engine == "shared" and late:
                issues.append(f"{tier} delayed detail on {late} arrivals")
            if engine == "shared" and tier == "balanced" and stats["peak_mib"] > BUDGET:
                issues.append("Balanced exceeded planning budget")
        images = []
        for i, (a,b) in enumerate(zip(*pair)):
            if a["case"] == "resident":
                require(abs(a["ground"]-b["ground"]) <= .01 and a["wet"] == b["wet"], f"Contact mismatch {tier} {i}")
            if not a["capture"]:
                continue
            frames = []
            for engine in ENGINES:
                path = ROOT/tier/engine/f"{i}.rgba"
                require(path.stat().st_size == 1280*720*4, f"Bad capture {path}")
                frame = Image.frombytes("RGBA", (1280,720), path.read_bytes()).convert("RGB")
                require(max(ImageStat.Stat(frame).stddev) > 1, f"Flat image {path}")
                frames.append(frame)
            diff = ImageStat.Stat(ImageChops.difference(*frames))
            mae = round(statistics.mean(diff.mean), 4)
            images.append(dict(frame=i, case=a["case"], mae=mae))
            if i < 32+426:
                gallery.append(f'<h2>{tier} / {a["case"]} / frame {i} / mean RGB difference {mae}</h2>')
                for engine, frame in zip(ENGINES, frames):
                    name = f"{tier}/{engine}/{i}.png"
                    frame.save(ROOT/name)
                    gallery.append(f'<a href="{name}"><img src="{name}"></a>')
        results[tier] = images
        print(tier, "max mean RGB difference", max(im["mae"] for im in images))
    summary += ["", "## Shared memory after each visit", "",
                "The first and last values are endpoint samples. They do not prove long-term memory stability.", "",
                "|Preset|Site|Local GPU MiB, first / last|Private MiB, first / last|Max repeat mean RGB difference|",
                "|---|---|---:|---:|---:|"]
    for tier in TIERS:
        for site in ("Oahu", "Salt Lake"):
            visits = [v for v in results[f"{tier}-shared"]["visits"] if v["site"] == site]
            summary.append(f"|{tier}|{site}|{visits[0]['gpu']:.1f} / {visits[-1]['gpu']:.1f}|"
                           f"{visits[0]['private']:.1f} / {visits[-1]['private']:.1f}|"
                           f"{max(v['repeat_mae'] for v in visits):.4f}|")
    summary += ["", "## Shared frames over 16.67 ms", "",
                "The local GPU memory change is relative to the previous frame. It can include multiple uploads.",
                "", "|Preset|Frame|Phase|Longitude|Altitude km|Wall ms|Stream ms|GPU ms|Submit ms|Completion ms|Local change MiB|",
                "|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|"]
    for tier in TIERS:
        for r in results[f"{tier}-shared"]["long_frames"]:
            summary.append(f"|{tier}|{int(r['frame'])}|{r['case']}|{r['lon']:.3f}|{r['alt']/1000:.1f}|{r['frame_ms']:.2f}|{r['stream_ms']:.2f}|"
                           f"{r['gpu_ms']:.2f}|{r['submit_ms']:.2f}|{r['completion_ms']:.2f}|{r['delta_local_mib']:.1f}|")
    summary += ["", "[Visual comparisons](index.html) and [measurements](results.json)", "", *issues]
    (ROOT/"report.md").write_text("\n".join(summary)+"\n", encoding="utf8")
    (ROOT/"index.html").write_text("\n".join(gallery), encoding="utf8")
    (ROOT/"results.json").write_text(json.dumps(dict(results=results, issues=issues), indent=2))
    require(not issues, str(issues))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["run", "report"])
    if parser.parse_args().action == "run":
        run()
    report()
