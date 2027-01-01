"""Review the Wasatch routes produced by Sim2027 --evergreen-test."""
import argparse
import csv
import json
from pathlib import Path

from PIL import Image


def report(folder, before):
    def rows(source):
        with (source / "approach.csv").open(newline="") as f:
            return list(csv.DictReader(f))

    captures = rows(folder)
    if not captures:
        raise SystemExit("No evergreen frames recorded")
    if before and rows(before) != captures:
        raise SystemExit("Route, height, range or mesh fraction changed between runs")
    routes = {}
    for row in captures:
        key = int(row["route"])
        d = int(row["distance_m"])
        route = routes.setdefault(key, dict(id=key, height=float(row["height_m"]), frames=[]))
        route["frames"].append([d, round(100 * float(row["mesh_fraction"]))])
        for path, label in [(folder, "current"), (before, "previous")]:
            if path:
                stem = f"pine-{key}-{d}"
                frame = (path / f"{stem}.rgba").read_bytes()
                if len(frame) != 1600 * 1000 * 4:
                    raise ValueError(f"Bad capture {path / stem}")
                Image.frombytes("RGBA", (1600, 1000), frame).convert("RGB").save(
                    folder / f"{label}-{stem}.png", compress_level=2)

    if len(routes) != 4 or any(len(r["frames"]) != 18 for r in routes.values()):
        raise SystemExit("Expected four routes with 18 frames each")
    html = """<!doctype html><meta charset="utf-8"><title>Wasatch · Evergreen approaches</title>
<style>
body{background:#111c1b;color:#eef5ea;font:16px system-ui;margin:2vw 3vw}
h1{font-size:24px}select,button{font:inherit;padding:6px}input{width:42vw}output{margin-left:1em}
section{display:flex;gap:10px}article{flex:1;min-width:0}img{width:100%;display:block}
a{cursor:zoom-in}small{color:#9cbfb1}p{line-height:1.55}
@media(max-width:900px){section{display:block}}
</style>
<h1>Wasatch forest · Standard detail</h1><select></select><output></output>
<p><button id="back">Farther</button> <input type="range" min="0" value="13">
<button id="next">Closer</button> <button id="toggle">Toggle comparison</button></p>
<section>
<article id="old"><h3>Previous</h3><a><img alt="Previous crown"></a></article>
<article><h3>Current</h3><a><img alt="Current crown"></a></article>
</section>
<p><small>Click either frame for the full 1600 × 1000 image. The centered evergreen stays on its photographic billboard throughout the approach.</small></p>
<script>
const routes=ROUTES, paired=PAIRED;
const select=document.querySelector('select'), range=document.querySelector('input');
const old=document.getElementById('old'), toggle=document.getElementById('toggle');
old.hidden=toggle.hidden=!paired;
routes.forEach((r,i)=>select.add(new Option('Tree '+(i+1)+' · '+r.height+' m tall · '+
                                            (r.id===0?'standard':'light')+' density')));
function draw(){
    const r=routes[select.selectedIndex];
    range.max=r.frames.length-1;
    const [d,percent]=r.frames[range.value];
    document.querySelector('output').textContent=d+' m away · '+percent+'% mesh';
    const file='-pine-'+r.id+'-'+d+'.png';
    for(const [i,label] of ['previous','current'].entries()){
        if(!paired && i===0) continue;
        const img=document.images[i];
        img.parentNode.href=img.src=label+file;
    }
}
document.getElementById('back').onclick=()=>{range.stepDown();draw()};
document.getElementById('next').onclick=()=>{range.stepUp();draw()};
toggle.onclick=()=>old.hidden=!old.hidden;
select.onchange=range.oninput=draw;
document.addEventListener('keydown',e=>{
    if(e.target===select || e.target===range) return;
    if(e.key==='ArrowLeft') range.stepDown();
    else if(e.key==='ArrowRight') range.stepUp();
    else return;
    e.preventDefault();
    draw();
});
draw();
</script>"""
    data = json.dumps(list(routes.values()))
    (folder / "report.html").write_text(html.replace("ROUTES", data).replace(
        "PAIRED", json.dumps(bool(before))), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?", default=Path("build/evergreen"))
    parser.add_argument("--before", type=Path, help="Saved capture directory for side-by-side review")
    args = parser.parse_args()
    report(args.folder, args.before)
