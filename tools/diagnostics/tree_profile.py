"""Measure --tree-profile-test RGBA8 captures at fixed light and projection."""
from pathlib import Path
import csv
import argparse
import numpy as np


def frame(path):
    return np.fromfile(path, np.uint8).reshape(640, 640, 4)[:, :, :3].astype(np.int16)


def compare(folder, view, index, sky):
    stem = f"{view}-{index}"
    a, b = [frame(folder / f"{stem}-{mode}.rgba") for mode in ("card", "mesh")]
    masks = [np.max(abs(im - sky), axis=2) >= 16 for im in (a, b)]
    left, right = masks
    if min(left.sum(), right.sum()) < 500:
        raise ValueError(f"No tree in {stem}")
    overlap = (left & right).sum() / (left | right).sum()
    difference = b[right].mean(axis=0) - a[left].mean(axis=0)
    return [view, "FGHIJK"[index] if index < 6 else "broadleaf",
            round(overlap, 3), round(right.sum() / left.sum(), 3),
            round(abs(difference).max(), 2)]


def report(folder, before, rows):
    from PIL import Image

    # Keep the comparison portable when the baseline capture folder moves.
    for source, prefix in [(folder, "new"), (before, "old")]:
        for path in source.glob("*.rgba"):
            if "empty" in path.name or (prefix == "old" and "canyon" in path.name):
                continue
            Image.frombytes("RGBA", (640, 640), path.read_bytes()).convert("RGB").save(
                folder / f"{prefix}-{path.stem}.png")
    with (before / "profiles.csv").open() as src:
        baseline = list(csv.DictReader(src))
    html = """<!doctype html><meta charset="utf-8"><title>Tree profiles</title>
<style>
body{background:#131e21;color:#eef3ed;font:16px system-ui;margin:3vw auto;width:94%;max-width:1480px}
section{display:flex;gap:12px}article{flex:1;min-width:0}img{width:100%;display:block}
select,input{font:inherit;padding:6px;vertical-align:middle;margin-right:1em}
small{color:#a1d5b6}table{border-collapse:collapse}td,th{padding:6px 16px;border-bottom:1px solid #375056;text-align:right}
.crop{overflow:hidden;aspect-ratio:1;margin-top:8px}.crop img{transform:scale(var(--zoom,2))}
</style>
<h1>Tree profiles</h1>
<select id="tree"><option>Evergreen F<option>Evergreen G<option>Evergreen H<option>Evergreen I<option>Evergreen J<option>Evergreen K<option>Broadleaf</select>
<select id="view"><option>34 m · front<option>34 m · 67° around trunk<option>16 m · front</select>
<section>"""
    for label in ["Original billboard", "Original mesh", "Revised billboard", "Revised mesh"]:
        html += f'<article><h3>{label}</h3><div class="crop"><img></div></article>'
    html += """</section><h2>Provo Canyon</h2>
    <input type=range min=0 max=32 value=0 id="walk"><output id="step"></output>
    <section><article><h3>Billboards only</h3><img></article><article><h3>Revised</h3><img></article></section>
    <script>
    const images=document.images, tree=document.querySelector('#tree'), view=document.querySelector('#view');
    function draw(){
        const key=view.selectedIndex+'-'+tree.selectedIndex;
        document.body.style.setProperty('--zoom',view.selectedIndex===2?1:2);
        images[0].src='old-'+key+'-card.png';
        images[1].src='old-'+key+'-mesh.png';
        images[2].src='new-'+key+'-card.png';
        images[3].src='new-'+key+'-mesh.png';
    }
    function travel(){
        const x=document.querySelector('#walk').value;
        document.querySelector('#step').textContent=x+' m along path';
        images[4].src='new-cards-'+x+'.png';
        images[5].src='new-canyon-'+x+'.png';
    }
    tree.onchange=view.onchange=draw;document.querySelector('#walk').oninput=travel;draw();travel();
    </script>
    <h2>Profile measurements</h2><p>Original → revised. A perfect silhouette overlap and area ratio both equal 1.
    Color is the largest absolute shift in a mean RGB channel out of 255.</p>
    <table><tr><th>View<th>Tree<th>Overlap<th>Mesh / card area<th>Color shift</tr>"""
    for old, row in zip(baseline, rows, strict=True):
        label = ["34 m", "34 m rotated", "16 m"][row[0]]
        html += f"<tr><td>{label}<td>{row[1]}"
        for field, value in zip(("silhouette_iou", "area_ratio", "max_mean_rgb_delta"), row[2:]):
            html += f"<td>{float(old[field]):g} → {value}"
        html += "</tr>"
    (folder / "report.html").write_text(html + "</table>", encoding="utf-8")


def main(folder, before, check):
    rows = []
    for view in range(3):
        sky = frame(folder / f"{view}-empty.rgba")
        for index in range(7):
            rows.append(compare(folder, view, index, sky))
    with (folder / "profiles.csv").open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["view", "atlas", "silhouette_iou", "area_ratio", "max_mean_rgb_delta"])
        writer.writerows(rows)
    for row in rows:
        print(*row)
    if before:
        report(folder, before, rows)
    if check and any(iou < .93 or abs(area - 1) > .07 or delta > 4
                     for _, _, iou, area, delta in rows):
        raise SystemExit("Tree profile outside silhouette, area or colour tolerance")

    # Individual boughs should not duplicate the photograph pixel for pixel.
    # Record area and colour from the same two bearings as the 34 m pass.
    close = []
    for view in (3, 4):
        sky = frame(folder / f"{view}-empty.rgba")
        for index in range(7):
            close.append(compare(folder, view, index, sky))
    with (folder / "branches.csv").open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["view", "atlas", "silhouette_iou", "area_ratio", "max_mean_rgb_delta"])
        writer.writerows(close)
    for row in close:
        print(*row)
    if check and any(abs(area - 1) > .15 or delta > 8
                     for _, _, _, area, delta in close):
        raise SystemExit("Close branches outside area or colour tolerance")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?", default=Path("build/tree-profile"))
    parser.add_argument("--before", type=Path, help="baseline capture directory for HTML comparison")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    main(args.folder, args.before, args.check)
