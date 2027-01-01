"""Build an offline comparison from --surface-budget --supersample captures."""
import base64
import csv
import io
import json
from pathlib import Path

from PIL import Image


SCENES = {
    "forest": "Wasatch forest",
    "jungle": "Hawaiian jungle",
    "moon": "Copernicus",
    "mars": "Jezero",
    "europa": "Europa",
    "ice-fixture": "Ice on Mars relief",
    "crystal-fixture": "Crystal field on Mars relief",
    "alien-fixture": "Crystal Grove on Mars relief",
    "jungle-stress": "Jungle in low sun and clouds",
}


def capture(folder, scene, level):
    source = folder / f"surface-{scene}-{level}.rgba"
    raw = source.read_bytes()
    if len(raw) != 1280 * 720 * 4:
        raise ValueError(f"Unexpected capture dimensions in {source}")
    frame = Image.frombytes("RGBA", (1280, 720), raw).convert("RGB")
    png = io.BytesIO()
    frame.save(png, format="PNG")
    source.with_suffix(".png").write_bytes(png.getvalue())
    return "data:image/png;base64," + base64.b64encode(png.getvalue()).decode("ascii")


def report(folder):
    with (folder / "surface-budget-3200-summary.csv").open(newline="") as stream:
        rows = {(r["scene"], r["level"]): r for r in csv.DictReader(stream)}
    scenes = []
    for scene, label in SCENES.items():
        if (scene, "2") not in rows and scene.startswith("jungle"):
            continue
        if any((scene, str(level)) not in rows for level in range(4)):
            raise ValueError(f"Incomplete benchmark for {scene}")
        record = rows[scene, "2"]
        scenes.append(dict(name=label, images=[capture(folder, scene, i) for i in (0, 2)],
                           times=[float(record[k]) for k in
                                  ("paired_delta_ms", "target_ms", "median_ms", "p95_ms")]))
    path = folder / "surface-report.html"
    path.write_text(PAGE.replace("__SCENES__", json.dumps(scenes)), encoding="utf8")
    print(path, len(scenes), "scenes")


PAGE = """<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Sim2027 | Surface detail</title>
<style>
*{box-sizing:border-box}
body{background:#10171b;color:#ecf3f1;font:16px/1.4 system-ui;margin:3vh auto;padding:0 3vw;max-width:1350px}
h1{font-size:clamp(22px,3vw,37px);margin:0}p,small{color:#b4c6c9}
header,nav,section{display:flex;gap:10px;flex-wrap:wrap;align-items:center}
header{justify-content:space-between}nav{margin:1em 0}
button{background:#213037;color:inherit;border:1px solid #41535d;border-radius:7px;padding:.55em .9em;cursor:pointer}
button[aria-pressed=true]{color:#10171b;background:#94e3c5}
figure{position:relative;margin:0;aspect-ratio:16/9;background:black;overflow:hidden;border-radius:10px}
img{position:absolute;width:100%;height:100%}
span{position:absolute;top:12px;padding:.3em .7em;background:#10171bd6;border-radius:5px}
input{width:100%;accent-color:#94e3c5;cursor:ew-resize}
section{justify-content:space-between;margin-top:14px}
strong{display:block;font-size:1.4em;font-variant-numeric:tabular-nums}
</style>
<header><h1>Sim2027 &nbsp; / &nbsp; Surface detail</h1><small>GPU timings &nbsp; &middot; &nbsp; 3200 &times; 3200 per eye</small></header>
<nav aria-label="Scene"></nav>
<figure><img id="before" alt="Original detail"><img id="after" alt="Standard detail">
<span style="left:12px">Off</span><span style="right:12px">Standard</span></figure>
<input type="range" aria-label="Reveal original detail" min="0" max="100" value="35">
<section></section>
<p>Move the slider to compare 1280 &times; 720 desktop captures at the same density.
Times are for simulated stereo pairs over 100 cycles, excluding presentation and headset runtime.
Added cost is the median paired difference from Off.</p>
<script>
const scenes=__SCENES__;
const find=s=>document.querySelector(s), slider=find("input");
function reveal(){
 find("#after").style.clipPath="inset(0 0 0 "+slider.value+"%)";
}
slider.oninput=reveal;
function show(i){
 const s=scenes[i];
 document.querySelectorAll("button").forEach((b,j)=>b.setAttribute("aria-pressed",i===j));
 find("#before").src=s.images[0];find("#after").src=s.images[1];
 find("section").replaceChildren();
 s.times.forEach((n,k)=>{
  const box=document.createElement("div"),value=document.createElement("strong");
  box.textContent=["Added cost","Budget","Median frame","95th percentile"][k];
  value.textContent=n.toFixed(2)+" ms";
  if(!k)value.style.color=n>s.times[1]?"#ffb296":"#94e3c5";
  box.append(value);find("section").append(box);
 });
 reveal();
}
scenes.forEach((s,i)=>{
 const button=document.createElement("button");
 button.textContent=s.name;button.onclick=()=>show(i);find("nav").append(button);
});
show(0);
</script></html>"""


if __name__ == "__main__":
    report(Path("build"))
