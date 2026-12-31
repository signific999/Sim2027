"""Qualify installer defaults with isolated packs and optional Shared F-15 flights."""
import argparse
import csv
import hashlib
import os
from pathlib import Path
import subprocess
import uuid
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build-earth"
# Dedicated and system MiB, logical CPUs, desktop tier, imagery tier
CASES = {
    "unknown": (0, 65536, 32, 0, 0),
    "4gb": (4096, 8192, 4, 1, 1),
    "6gb": (6144, 16384, 8, 1, 1),
    "8gb": (8192, 16384, 8, 2, 2),
    "12gb": (12288, 32768, 12, 3, 3),
    "16gb": (16384, 32768, 16, 3, 3),
    "24gb": (24576, 65536, 32, 3, 3),
    "cpu": (16384, 16384, 4, 1, 3),
    "ram": (16384, 8192, 16, 1, 1),
}


def run(*args):
    result = subprocess.run(args, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, errors="replace", timeout=150)
    if result.returncode:
        raise RuntimeError(f"{args}: {result.stdout[-1500:]}")
    return result.stdout.strip()


def check(ok, detail):
    if not ok:
        raise RuntimeError(detail)


def metadata(name, data):
    return dict(name=name, bytes=str(len(data)), sha=hashlib.sha256(data).hexdigest())


def installer(out):
    catalog = ET.Element("catalog")
    for group in ("core", "runtime", "island", "other"):
        ET.SubElement(catalog, "option", id=group)
        path = out / (group + ".zip")
        data = bytes(range(256)) * 512
        name = f"data/{group}/full.bin"
        with zipfile.ZipFile(path, "w") as pack:
            pack.writestr(name, data)
        part = ET.SubElement(catalog, "part", group=group, **metadata(path.name, path.read_bytes()))
        ET.SubElement(part, "file", **metadata(name, data))
    ET.ElementTree(catalog).write(out / "catalog.xml")
    setup = out / "Setup-CLI.exe"
    run(Path(os.environ["WINDIR"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe",
        "/nologo", "/optimize+", "/platform:x64", "/target:exe", f"/out:{setup}",
        f"/resource:{out / 'catalog.xml'},catalog.xml", "/reference:System.IO.Compression.dll",
        "/reference:System.Xml.Linq.dll", ROOT / "installer/Setup.cs")
    run(setup, "--profile-test")
    hardware = run(setup, "--hardware")
    (out / "hardware.txt").write_text(hardware + "\n", encoding="utf-8")
    print(hardware, flush=True)
    dest = out / "installed"
    run(setup, "--install", out, dest, "island")
    seed = dest / "initial-graphics.txt"
    original = seed.read_bytes()
    seed.write_text("0\nEARTH1 0 0\n")
    personal = dest / "scenery.txt"
    personal.write_text("1 1 1")
    run(setup, "--install", out, dest, "island")
    check(seed.read_text().startswith("0\n"), "repair replaced seed")
    run(setup, "--reassess", dest)
    check(seed.read_bytes() == original and personal.read_text() == "1 1 1", "reassessment")
    for group in ("core", "runtime", "island"):
        check((dest / "data" / group / "full.bin").read_bytes() == data, group)
    check(not (dest / "data/other").exists(), "unselected content")
    return setup


def profiles(out, setup):
    edges = [(3999, 32768, 12, 0, 0), (4000, 7600, 4, 1, 1),
             (7999, 32768, 12, 1, 1), (8000, 15000, 8, 2, 2),
             (11999, 32768, 12, 2, 2), (12000, 31000, 12, 3, 3),
             (16384, 7599, 12, 0, 0), (16384, 14999, 12, 1, 1),
             (16384, 30999, 12, 2, 3), (16384, 32768, 11, 2, 3),
             (16384, 32768, 7, 1, 3), (16384, 32768, 3, 0, 3)]
    cases = dict(CASES, **{f"edge{i}": case for i, case in enumerate(edges)})
    for label, (video, ram, cpu, tier, image) in cases.items():
        seed = run(setup, "--profile-for", str(video), str(ram), str(cpu))
        check(seed == f"{tier}\nEARTH1 {image} {max(0,tier-1)}", (label, seed))
        (out / label).mkdir()
        (out / label / "initial-graphics.txt").write_text(seed + "\n")
    print(len(cases), "installer profiles passed", flush=True)


def flights(out):
    sim = BUILD / "Release/Sim2027.exe"
    failures = []
    with (out / "summary.csv").open("w", newline="") as report:
        writer = csv.writer(report)
        writer.writerow("case site mode tier imagery policy_mib peak_mib skip p99_gpu_ms".split())
        for label, (video, _, _, desktop, image) in CASES.items():
            budget = video * 85 // 100 if video else 3072
            routes = [("coast", "desktop"), ("downtown", "stereo")]
            if label in ("4gb", "24gb"):
                routes.extend([("coast", "stereo"), ("downtown", "desktop")])
            for site, mode in routes:
                folder = out / label
                tier = desktop if mode == "desktop" else max(0, desktop - 1)
                log = run(sim, "--earth-renderer", "shared", "--earth-budget", str(budget),
                          "--earth-flight", site, mode, "5", "--install-profile", folder)
                (folder / f"{site}-{mode}.log").write_text(log)
                values = next(line.split()[2:] for line in log.splitlines() if line.startswith("Earth graphics "))
                graphics = list(map(int, values))
                check((graphics[0], graphics[3], graphics[9], graphics[17]) ==
                      ((1,2,2,3)[tier], (0,1,2,2)[tier], (1,2,3,3)[tier], image), (label, graphics))
                with (folder / f"shared-{site}-{mode}.csv").open() as f:
                    rows = list(csv.DictReader(f))
                check(len(rows) == (300 if mode == "desktop" else 450), "flight duration")
                policy = min(float(r["policy_mib"]) for r in rows)
                check(0 < policy <= budget, (label, policy))
                peak = max(float(r["local_mib"]) for r in rows)
                skip = int(rows[-1]["island_skip" if site == "coast" else "utah_skip"])
                gpu = sorted(float(r["gpu_ms"]) for r in rows if float(r["time_s"]) > 2)
                line = [label, site, mode, tier, image, round(policy), round(peak), skip, round(gpu[int(.99*len(gpu))], 2)]
                writer.writerow(line)
                report.flush()
                print(*line, flush=True)
                expected = max(3-image, 2 if policy < 3072 else 1 if policy < 5500 else 0)
                if skip != expected or peak > policy or gpu[0] <= 0:
                    failures.append(line)
                if peak > policy * .90:
                    print("Pressure threshold exceeded", label, site, mode, flush=True)
    check(not failures, f"Out of budget, missing timing or wrong imagery mip: {failures}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--flights", action="store_true")
    args = parser.parse_args()
    base = BUILD / "phase4"
    base.mkdir(parents=True, exist_ok=True)
    out = base / uuid.uuid4().hex[:10]
    out.mkdir()
    print(out, flush=True)
    profiles(out, installer(out))
    if args.flights:
        flights(out)


if __name__ == "__main__":
    main()
