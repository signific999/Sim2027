"""Check the phase 1 logs and build a local, offline A/B report."""
import csv
import json
import math
import statistics
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

from earth_flight import compare, summarize
from earth_phase1 import ROOT, ENGINES, FLIGHTS, PROFILES, flight_file, route

NAMES = {"downtown":"Downtown Salt Lake", "deck":"Cloud entry", "kslc34r":"KSLC 34R at night",
         "wasatch":"Wasatch Mountains", "coast":"Oahu coast"}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def metrics(rows):
    def pct(key, p):
        return round(sorted(r[key] for r in rows)[math.ceil(len(rows)*p)-1], 3)
    worst = max(rows, key=lambda r:r["frame_ms"])
    return dict(frames=len(rows), median=pct("frame_ms", .5), p99=pct("frame_ms", .99),
                maximum=pct("frame_ms", 1), over=sum(r["frame_ms"] > 1000/60 for r in rows),
                gpu99=pct("gpu_ms", .99), stream_max=pct("stream_ms",1),
                peak_mib=round(pct("local_mib",1)), worst=worst)


def check_flight(site, rows):
    first, last = rows[0], rows[-1]
    if site=="kslc34r":
        require(max(r["sun_y"] for r in rows)<0 and first["alt_m"]-last["alt_m"]>50 and
                last["lat"]>40.76 and abs(last["lon"]+111.973)<.005, "night approach missed final")
    elif site=="deck":
        require(first["alt_m"]<3000<last["alt_m"]<4800 and min(r["cloud_quality"] for r in rows)>0,
                "cloud layer was not entered")
    elif site=="downtown":
        require(max(r["agl_m"] for r in rows)<500 and last["lat"]>40.77, "urban pass too high or short")
    elif site=="wasatch":
        require(min(r["speed_mps"] for r in rows)>150 and last["lon"]<-111.67, "short mountain pass")
    elif site=="coast":
        require(max(r["agl_m"] for r in rows)<500 and any(r["wet"] for r in rows), "missing coastal water")


def check_route(path, limited):
    with path.open() as src:
        rows = [{k:(v if k=="case" else float(v)) for k,v in r.items()} for r in csv.DictReader(src)]
    expected = list(route())
    require(len(rows)==len(expected), f"incomplete transfer {path}")
    for i,(r,e) in enumerate(zip(rows,expected)):
        require(r["case"]==e[0] and r["frame"]==i and r["capture"]==e[9] and
                all(math.isfinite(v) for k,v in r.items() if k!="case") and
                all(abs(r[k]-v)<1e-5 for k,v in zip(("lon","lat","alt"),e[1:4])), f"route mismatch {path} {i}")
        if limited:
            require(0<r["policy_mib"]<=4096, "transfer exceeded planner limit")
    return rows


def compare_image(files, size):
    images = []
    urls = []
    for path in files:
        require(path.stat().st_size==4*size[0]*size[1], f"image size {path}")
        image = Image.frombytes("RGBA", size, path.read_bytes()).convert("RGB")
        require(max(ImageStat.Stat(image).stddev)>1, f"flat capture {path}")
        images.append(image)
        png = path.with_suffix(".png")
        image.save(png, compress_level=1)
        urls.append(png.relative_to(ROOT).as_posix())
    diff = ImageStat.Stat(ImageChops.difference(*images))
    return dict(urls=urls, mae=round(statistics.mean(diff.mean),4))


def report():
    stats, pictures, visits, flags = [], [], [], []
    baseline = {}
    for profile in PROFILES:
        for site, seconds in FLIGHTS.items():
            paths = [flight_file(profile,e,site) for e in ENGINES]
            pair = []
            for engine,path in zip(ENGINES,paths):
                rows = summarize(path, seconds, 4096 if engine=="shared" and profile=="low" else None)
                check_flight(site, rows)
                if profile == "normal":
                    baseline[engine, site] = rows
                elif (engine, site) in baseline:
                    compare(baseline[engine, site], rows)
                pair.append(rows)
                m = metrics(rows[120:])
                stats.append(dict(profile=profile, engine=engine, site=NAMES[site],
                                  start=round(max(r["frame_ms"] for r in rows[:120]),2),
                                  agl=round(min(r["agl_m"] for r in rows)),
                                  speed=round(statistics.mean(r["speed_mps"] for r in rows)), **m))
            compare(*pair)
            delta = max(abs(a["agl_m"]-b["agl_m"]) for a,b in zip(*pair))
            if delta>.01:
                flags.append(f"{profile} {site} maximum clearance difference {delta:.3f} m")
            pictures.append(dict(title=profile+" / "+NAMES[site], **compare_image(
                [Path(str(p)+".rgba") for p in paths], (1920,1080))))
        pairs = []
        for engine in ENGINES:
            path = ROOT/profile/engine/"frames.csv"
            rows = check_route(path, profile=="low" and engine=="shared")
            pairs.append(rows)
            for section in ("orbit","descent","resident"):
                group = [r for r in rows if r["case"]==section]
                stats.append(dict(profile=profile,engine=engine,site=section, **metrics(group)))
            for j,r in enumerate(rows):
                if r["case"]!="settled":
                    continue
                arrived, end = rows[j-1], rows[j+30]
                island = r["lon"] < -140
                key = "island_skip" if island else "utah_skip"
                if engine=="shared":
                    require(r["patch_active"] and 0<=r[key]<=3, "missing settled detail")
                    require(r["utah_skip"]==5 if island else r["island_skip"]==-1,
                            "departing region retained")
                    if arrived[key]!=r[key] or not arrived["patch_active"] or arrived["windows"]!=r["windows"]:
                        flags.append(f"{profile} detail still loading on arrival at frame {j-1}")
                    if profile=="low":
                        require(r[key]==3, "reduced imagery level ignored")
                visits.append(dict(profile=profile,engine=engine,site="Oahu" if island else "Salt Lake",
                                   local_mib=end["local_mib"],
                                   arrival=arrived[key], settled=r[key], wait=round(r["settle_ms"],1),
                                   pages=end["pages_uploaded"],
                                   windows=end["windows"], discarded=end["discarded"]))
        for j,(a,b) in enumerate(zip(*pairs)):
            if a["case"]=="resident" and (abs(a["ground"]-b["ground"])>.01 or a["wet"]!=b["wet"]):
                flags.append(f"{profile} surface mismatch at frame {j}")
            if a["capture"]:
                name = f"Trip {(j-32)//426+1} / "+("Oahu" if a["lon"] < -140 else "Salt Lake")+" / "+a["case"]
                pictures.append(dict(title=profile+" / "+name, **compare_image(
                    [ROOT/profile/e/f"{j}.rgba" for e in ENGINES], (1280,720))))
    data = dict(stats=stats, pictures=pictures, visits=visits, flags=flags)
    (ROOT/"results.json").write_text(json.dumps(data, indent=2))
    template = Path(__file__).with_name("earth_phase1.html").read_text(encoding="utf8")
    (ROOT/"index.html").write_text(template.replace("/*DATA*/",json.dumps(data)), encoding="utf8")
    print(ROOT/"index.html")
    if flags:
        raise SystemExit(str(flags[:4]))
