"""Audit --journey-test logs and write a portable summary next to the captures."""
import argparse
import csv
import json
import math
from pathlib import Path

from PIL import Image

STOPS = {"Mercury":"caloris", "Venus":"maxwell", "Mars":"jezero", "Titan":"huygens", "Earth":"slc"}


def require(test, reason):
    if not test:
        raise ValueError(reason)


def stats(rows):
    wall = sorted(r["wall_ms"] for r in rows)
    return dict(count=len(rows), p99=wall[math.ceil(.99*len(rows))-1], maximum=max(wall),
                over=sum(v>1000/60 for v in wall), worst=max(rows,key=lambda r:r["wall_ms"]))


def audit(root):
    with (root/"frames.csv").open() as log:
        rows = [{k:(v if k in ("phase","body") else float(v)) for k,v in row.items()}
                for row in csv.DictReader(log)]
    require(all(math.isfinite(v) for row in rows for v in row.values() if isinstance(v,float)), "Nonfinite measurement")
    switches = [r for r in rows if r["phase"]=="switch"]
    stops = [r for r in rows if r["phase"]=="surface" and r["step"]==11]
    sequence = [(i,b) for i in range(1,4) for b in STOPS]
    require([(r["cycle"],r["body"]) for r in switches]==sequence, "Missing or unordered switch")
    require([(r["cycle"],r["body"]) for r in stops]==[(0,"Earth")]+sequence, "Incomplete visits")
    transit = [r for r in rows if r["phase"] in ("transit","switch")]
    require([r["step"] for r in transit]==list(range(1,289))*15, "Missing transfer sample")
    earth = [r for r in stops if r["body"]=="Earth"]
    require(all((r["utah_skip"],r["windows"],r["patch"])==
                (earth[0]["utah_skip"],earth[0]["windows"],1) for r in earth), "Earth detail drift")
    for body,site in STOPS.items():
        paths = sorted(root.glob(f"*-{site}.rgba"))
        require(len(paths)==(4 if body=="Earth" else 3), f"Missing {body} capture")
        reference = paths[0].read_bytes()
        require(len(reference)==1280*768*4, f"Invalid {body} image")
        image = Image.frombytes("RGBA",(1280,768),reference).convert("RGB")
        require(any(a!=b for a,b in image.getextrema()), f"Flat {body} image")
        image.save(root/f"{site}.png")
        for path in paths[1:]:
            require(path.read_bytes()==reference, f"Changed pixels {path}")
    phases={p:stats([r for r in rows if r["phase"]==p and r["cycle"]>0])
            for p in ("departure","transit","switch","descent","settle","surface")}
    summary=dict(switches=switches,stops=stops,phases=phases,transfer=stats(transit),
                 peak_local=max(r["local_mib"] for r in rows),peak_private=max(r["private_mib"] for r in rows))
    (root/"summary.json").write_text(json.dumps(summary,indent=2))
    lines=["# Planetary journey / "+root.name, "",
           "Three circuits from Salt Lake via Caloris, Maxwell, Jezero and Huygens. Each repeated surface capture matched its reference byte for byte.", "",
           "|Destination|Ready before switch|Staged|Worst handoff ms|Worst switch frame ms|GPU MiB by visit|Private MiB by visit|",
           "|---|---:|---:|---:|---:|---|---|"]
    for b,site in STOPS.items():
        legs=[r for r in switches if r["body"]==b]
        visits=[r for r in stops if r["body"]==b]
        def memory(key):
            return " / ".join(f"{r[key]:.1f}" for r in visits)
        lines.append(f"|[{b}]({site}.png)|{sum(r['ready'] for r in legs):g}/3|{sum(r['staged'] for r in legs):g}/3|"
                     f"{max(r['update_ms'] for r in legs):.2f}|{max(r['wall_ms'] for r in legs):.2f}|"
                     f"{memory('local_mib')}|{memory('private_mib')}|")
    lines+=["","|Phase|Frames|p99 ms|Max ms|Over 16.67 ms|","|---|---:|---:|---:|---:|"]
    for name,r in phases.items():
        lines.append(f"|{name}|{r['count']}|{r['p99']:.2f}|{r['maximum']:.2f}|{r['over']}|")
    lines+=["",f"Peak local GPU usage {summary['peak_local']:.1f} MiB. Peak private process memory {summary['peak_private']:.1f} MiB.",
            "", "Earth includes the initial visit. Timing excludes initial descent, pacing, readbacks and checks between legs. Offscreen 1280 x 768, accelerated free camera. After orbital capture, the test positions the camera over each site for descent.",
            "", "[Frame data](frames.csv) / [Summary data](summary.json)"]
    (root/"report.md").write_text("\n".join(lines)+"\n")
    print("\n".join(lines))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder",type=Path)
    audit(parser.parse_args().folder)
