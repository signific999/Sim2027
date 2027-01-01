"""Export unretouched RGB views from the paired stereo budget diagnostic."""
import csv
import argparse
from pathlib import Path

from PIL import Image


def gallery(folder, roadside=False, global_land=False, rocky=False):
    suffix = "-rocky" if rocky else "-global" if global_land else "-roadside" if roadside else ""
    with (folder / f"surface-budget-3200{suffix}-summary.csv").open(newline="") as stream:
        timings = {r["scene"]: r for r in csv.DictReader(stream) if r["level"] == "2"}
    html = """<!doctype html><meta charset="utf-8"><title>Sim2027 • Ground detail</title>
    <style>
    body{margin:3vw auto;width:94%;max-width:1600px;background:#151e20;color:#efeee6;font:16px system-ui}
    a{color:#a5dfcd}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(520px,100%),1fr));gap:16px}
    img{width:100%;display:block;margin:6px 0}h2{margin-top:40px}span{color:#a5dfcd}
    </style><h1>Ground detail at walking height</h1>
    <p>Standard detail · 1.7 m eye height · 1280 × 720 desktop renders · Select a frame for full resolution.</p>
    <p>Timings show the median paired GPU increase over Off for the benchmark camera at
    3200 × 3200 per eye, including both eyes. Individual views can cost more.</p>"""
    sites = [("forest", "Wasatch forest"), ("jungle", "Hawaiian jungle"), ("moon", "Copernicus rim")]
    if roadside:
        sites = [("canyon", "US 189 · Provo Canyon entrance"), ("riverbend", "US 189 · River bend")]
    if global_land:
        sites = [("sahara", "Sahara"), ("amazon", "Amazon basin"), ("plateau", "Tibetan Plateau"),
                 ("arctic", "Greenland"), ("antarctic", "Antarctica")]
        html += "<p>Overview terrain only · Local elevation patch disabled</p>"
    if rocky:
        sites = [(name, name.removeprefix("rock-")) for name in timings if name.startswith("rock-")]
        html += "<p>Moon and Mars use overview terrain. Other worlds use their surface atlas. Each comparison uses the same viewpoint.</p>"
    for scene, title in sites:
        if scene not in timings:
            continue
        row = timings[scene]
        html += f'<h2>{title}</h2><p><span>+{float(row["paired_delta_ms"]):.3f} ms</span> of {row["target_ms"]} ms</p><section>'
        if rocky:
            for level, label in [(0, "Off"), (2, "Standard")]:
                raw = folder / f"surface-{scene}-{level}.rgba"
                png = raw.with_suffix(".png")
                Image.frombytes("RGBA", (1280, 720), raw.read_bytes()).convert("RGB").save(png)
                html += f'<a href="{png.name}"><img src="{png.name}" alt="{title} {label}">{label} · 23° down</a>'
        for index in range(6):
            raw = folder / f"ground-{scene}-{index}.rgba"
            data = raw.read_bytes()
            if len(data) != 1280 * 720 * 4:
                raise ValueError(raw)
            png = raw.with_suffix(".png")
            Image.frombytes("RGBA", (1280, 720), data).convert("RGB").save(png)
            label = f"View {1 + index // 2} · {39 if index % 2 else 16}° down"
            html += f'<a href="{png.name}"><img src="{png.name}" alt="{title} {label}">{label}</a>'
        html += "</section>"
    (folder / f"ground-views{suffix}.html").write_text(html, encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--roadside", action="store_true")
    mode.add_argument("--global", dest="global_land", action="store_true")
    mode.add_argument("--rocky", action="store_true")
    gallery(Path("build"), **vars(parser.parse_args()))
