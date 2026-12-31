"""Check role-based native bindings in an isolated install with renamed files."""
from pathlib import Path
from tempfile import TemporaryDirectory
from shutil import copytree, ignore_patterns
import subprocess

exe = Path('build/Release/Sim2027.exe').resolve()
for vehicle, source, cases in [
    ('Scout', 'Scout', [('Width=".388"', 'Width="-1"', 'Invalid ExpeditionMount')]),
    ('Raceta', 'ScoutCarrier', [
        ('CarrierBase="Base.veh"', 'CarrierBase="../Base.veh"', 'Invalid CarrierBase'),
        ('Modules/RenamedPod.veh', '../ScoutPod.veh', 'Invalid cargo Loader'),
        ('MountName="Belly"', 'MountName="Bad"', 'Missing cargo mount'),
        ('Scout/Scout.veh', '../Scout.veh', 'Invalid rover Loader'),
        ('Deck="LiftDeck"', 'Deck="Missing"', 'Missing RoverBay node'),
        ('NetKg="350"', 'NetKg="-1"', 'Invalid RoverBay'),
        ('Replace="cargo"', 'Replace="nonexistent"', 'Missing cargo replacement'),
    ]),
]:
    with TemporaryDirectory(dir='build') as work:
        root = Path(work).resolve()
        (root / 'data').mkdir()
        (root / 'data/slc.bin').touch()
        folder = root / 'vehicles/Alternate'
        src = Path('vehicles') / vehicle
        copytree(src, folder, ignore=ignore_patterns('*.veh', '*.blend', '*.wav'))
        if vehicle == "Raceta":
            (folder / "Base.veh").write_bytes((src / "Raceta.veh").read_bytes())
        text = (src / (source + '.veh')).read_text(encoding='utf-8-sig')
        text = text.replace('CarrierBase="Raceta.veh"', 'CarrierBase="Base.veh"')
        module = folder / "Modules/RenamedPod.veh"
        pod = ""
        if vehicle == "Raceta":
            pod = (src / "Modules/ScoutPod.veh").read_text()
            text = text.replace("Modules/ScoutPod.veh", "Modules/RenamedPod.veh")
        for old, new, error in [('', '', '')] + cases:
            assert old in text or old in pod
            if pod:
                module.write_text(pod.replace(old,new,1),encoding="utf8")
            definition = folder / 'Renamed.veh'
            definition.write_text(text.replace(old, new, 1), encoding='utf8')
            run = subprocess.run([exe, '--check-vehicle', definition], cwd=root, text=True, capture_output=True)
            assert (run.returncode != 0) == bool(error) and error in run.stderr, run
            print(vehicle, error or 'renamed copy passed')
