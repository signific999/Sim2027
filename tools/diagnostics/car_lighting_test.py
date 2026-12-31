"""Run from the workspace after building Release."""
from pathlib import Path
import shutil
import subprocess
import tempfile

exe = Path("build/Release/Sim2027.exe").resolve()
for name in ("Bavaria", "Corvette"):
    path = next(Path("vehicles", name).glob("*.veh"))
    subprocess.run([exe, "--check-vehicle", path.resolve()], check=True)

with tempfile.TemporaryDirectory(dir="build") as tmp:
    root = Path(tmp).resolve()
    (root/"data").mkdir()
    (root/"data/slc.bin").touch()
    folder = root/"vehicles/Renamed"
    shutil.copytree("vehicles/Bavaria", folder, ignore=shutil.ignore_patterns("*.blend*", "*.veh"))
    path = folder/"Alternate.veh"
    original = Path("vehicles/Bavaria/Bavaria.veh").read_bytes()
    path.write_bytes(original)
    command = [exe, "--check-vehicle", path]
    subprocess.run(command, cwd=root, check=True)
    path.write_bytes(original.replace(b'Source="DRL"', b'Source="InvalidLamp"', 1))
    result = subprocess.run(command, cwd=root, capture_output=True, text=True)
    assert result.returncode and "Unknown light input" in result.stderr and "InvalidLamp" in result.stderr, result
    print("Renamed car loaded and invalid lamp rejected.")
