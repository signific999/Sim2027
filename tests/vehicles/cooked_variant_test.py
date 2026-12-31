"""Verify .s27 selection in a renamed source-free native vehicle family."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def verify(resources):
    exe = ROOT / "build/Release/Sim2027.exe"
    with tempfile.TemporaryDirectory(dir=ROOT / "build") as tmp:
        install = Path(tmp)
        (install / "data").mkdir()
        (install / "data/slc.bin").touch()
        family = install / "vehicles/Alternate"
        modules = family / "Modules"
        modules.mkdir(parents=True)
        source = ROOT / "vehicles/Raceta"
        base = family / "Base.veh"
        shutil.copyfile(source / "Raceta.veh", base)
        for filename in ("StandardPod.veh", "ScoutPod.veh"):
            shutil.copyfile(source / "Modules" / filename, modules / filename)
        variant = family / "Payload.veh"
        text = (source / "ScoutCarrier.veh").read_text(encoding="utf-8-sig")
        variant.write_text(text.replace('CarrierBase="Raceta.veh"', 'CarrierBase="Base.veh"'), encoding="utf-8")
        shared = family / "vehicle.s27"
        selected = family / "Payload.veh.s27"
        shutil.copyfile(resources / "Raceta.s27", shared)
        scout = install / "vehicles/Scout"
        scout.mkdir()
        shutil.copyfile(ROOT / "vehicles/Scout/Scout.veh", scout / "Scout.veh")
        shutil.copyfile(resources / "Scout.s27", scout / "vehicle.s27")

        def check(file, expected, failure=False):
            result = subprocess.run([exe, "--check-vehicle", file], cwd=install,
                                    capture_output=True, text=True, errors="replace")
            if bool(result.returncode) != failure or expected not in result.stdout + result.stderr:
                raise AssertionError((file, expected, result))

        check(base, shared.name)
        check(scout / "Scout.veh", "wheels=6")
        check(variant, "Missing cooked cargo selection", failure=True)
        selected.write_bytes(b"INVALID!" + bytes(4))
        check(variant, "Invalid Sim2027 vehicle resource", failure=True)
        shutil.copyfile(resources / "Raceta/ScoutCarrier.veh.s27", selected)
        check(variant, selected.name)
        check(base, shared.name)
        if (install / "build/vehicle-cache").exists():
            raise AssertionError("Cooked loads unexpectedly created a local mesh cache")
        print("Verified shared, renamed, missing and damaged .s27 selection without source art")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("resources", type=Path)
    verify(parser.parse_args().resources)
