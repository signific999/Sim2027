"""Check native .veh definitions with the shipping loader and report JSON."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "build/Release/Sim2027.exe"


def check(file, exe=EXE):
    report = dict(file=str(file), errors=[], warnings=[])
    try:
        result = subprocess.run([exe, "--check-vehicle", file.resolve()], cwd=ROOT,
                                capture_output=True, encoding="utf-8", errors="replace")
        if result.returncode:
            report["errors"].append(result.stderr.strip() or result.stdout.strip()
                                    or f"Loader exited with {result.returncode}")
        else:
            for line in result.stderr.splitlines():
                if line.startswith("Livery "):
                    report.setdefault("info", []).append(line)
                elif line.strip():
                    report["warnings"].append(line)
            for line in result.stdout.splitlines():
                label, _, data = line.partition(": ")
                if label == "Metadata":
                    # Use the same resolved tree as the simulator, including inherited profiles.
                    metadata = json.loads(data)
                    for key in ("name", "category", "motors", "startupProfiles", "carrierBase"):
                        report[key] = metadata[key]
                    names = set()
                    for name in report["startupProfiles"]:
                        if not name or name in names:
                            report["errors"].append(f"Empty or duplicate startup profile {name!r}")
                        names.add(name)
                elif label in ("Components", "Profiles"):
                    report[label.lower()] = dict(item.split("=", 1) for item in data.split())
                elif " pivots, " in line:
                    report["geometry"] = line
            if not {"profiles", "components", "startupProfiles"}.issubset(report):
                report["errors"].append("Rebuild Sim2027 for resolved vehicle diagnostics")
    except OSError as exc:
        report["errors"].append(str(exc))
    except (ValueError, KeyError, TypeError) as exc:
        report["errors"].append(f"Invalid --check-vehicle diagnostics: {exc}")
    return report


def catalog(folder):
    # The folder default belongs to the selected file and is never inherited.
    files = sorted(folder.glob("*.veh"))
    defaults = []
    for file in files:
        try:
            root = ET.parse(file).getroot()
        except (ET.ParseError, OSError):
            continue  # check() reports malformed definitions
        if root.get("DefaultVariant") == "true" or root.findtext("Simulation/DefaultVariant") == "true":
            defaults.append(file)
    for file in files:
        report = check(file)
        report["folderDefault"] = file == (defaults or files)[0]
        if len(defaults) > 1 and file in defaults:
            report["errors"].append("Multiple DefaultVariant declarations in folder")
        if len(files) > 1 and not defaults:
            report["warnings"].append("Folder default depends on filename order")
        yield report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", type=Path, nargs="*", help="files or vehicle folders, default all native vehicles")
    parser.add_argument("--strict", action="store_true", help="fail on warnings too")
    args = parser.parse_args()
    results = []
    for path in args.paths or sorted((ROOT / "vehicles").iterdir()):
        if path.is_dir():
            reports = list(catalog(path))
            if not reports and args.paths:
                parser.error(f"No .veh files in {path}")
            results.extend(reports)
        elif args.paths:
            results.append(check(path))
    print(json.dumps(results, indent=2))
    return int(not results or any(r["errors"] or (args.strict and r["warnings"]) for r in results))


if __name__ == "__main__":
    sys.exit(main())
