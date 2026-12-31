"""Run from the repository root. Each route process visits both regions three times."""
import argparse
import os
from pathlib import Path
import subprocess

from earth_replay import SLC, OAHU, arc

ROOT = Path("build-earth/phase1")
EXE = Path("build-earth/Release/Sim2027.exe")
FLIGHTS = {"kslc34r": 20, "deck": 20, "downtown": 20, "coast": 24, "wasatch": 25}
PROFILES = ("normal", "low")
ENGINES = ("shared", "classic")


def route(cycles=3):
    for i in range(32):
        yield "warm", *SLC, 2500, 90, -40, 19, 1, 0, 0
    for cycle in range(cycles):
        for source, dest, hour in ((SLC, OAHU, 22), (OAHU, SLC, 19)):
            for j in range(61):
                lon, lat = arc(source, dest, j / 60)
                yield "orbit", lon, lat, 400000, 90, -80, hour, 1, j/60, 0
            # No hints to the scheduler. Sample arrival before a separate readiness wait.
            for j in range(121):
                yield "descent", *dest, 2500+397500*(1-j/120)**4, 90, -40, hour, 1, 1+j/60, int(j==120), 5
            yield "settled", *dest, 2500, 90, -40, hour, 1, 3, 2
            for j in range(30):
                yield "resident", *dest, 2500, 90, -40, hour, 1, 3, int(j==29)


def flight_file(profile, engine, site):
    suffix = "-low" if profile == "low" else ""
    return ROOT/profile/engine/f"{engine}-{site}-desktop{suffix}.csv"


def run():
    ROOT.mkdir(parents=True, exist_ok=True)
    replay = ROOT/"transfer.route"
    with replay.open("w") as out:
        for row in route():
            print(*row, file=out)
    env = os.environ.copy()
    env.pop("SIM2027_PROFILE", None)
    failed = []
    for profile in PROFILES:
        for engine in ENGINES:
            dest = ROOT/profile/engine
            dest.mkdir(parents=True, exist_ok=True)
            common = [str(EXE), "--earth-renderer", engine]
            if profile == "low" and engine == "shared":
                common += ["--earth-budget", "4096"]
            for site in [*FLIGHTS, "transfer"]:
                if site == "transfer":
                    args = ["--earth-route", str(replay), profile]
                else:
                    args = ["--earth-flight", site, "desktop", str(FLIGHTS[site])]
                    if profile == "low":
                        args.append("low")
                print(profile, engine, site, flush=True)
                with (dest/f"{site}.log").open("w") as log:
                    result = subprocess.run(common+args, stdout=log, stderr=subprocess.STDOUT, env=env)
                if result.returncode:
                    failed.append(str(dest/site))
    if failed:
        raise SystemExit("Failed runs " + ", ".join(failed))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["run","report"])
    args = parser.parse_args()
    if args.action == "run":
        run()
    from earth_phase1_report import report
    report()
