"""Run from the isolated source root after the Release build."""
from pathlib import Path
import tempfile, subprocess, shutil

exe=Path('build/Release/Sim2027.exe').resolve()
with tempfile.TemporaryDirectory(dir='build') as tmp:
    root=Path(tmp).resolve()
    (root/'data').mkdir()
    (root/'data/slc.bin').touch()
    folder=root/'vehicles/Other'
    shutil.copytree('vehicles/Bavaria',folder,ignore=shutil.ignore_patterns('*.blend*','*.veh','Sounds'))
    xml=folder/'Example.veh'
    text=Path('vehicles/Bavaria/Bavaria.veh').read_text()
    for old,new,reason in [
        ('','',''),
        ('LowFuelPercent="15"','LowFuelPercent="101"','Invalid LowFuelPercent'),
        ('Left="Dashboard_Icon_#7"','Left="Dashboard_Icon_#4"','Invalid CarCluster node'),
        ('Left="Dashboard_Icon_#7"','Left="MissingArrow"','Unknown CarCluster node'),
        ('Model="Coolant"','Model="Other"','Invalid CarCluster model')]:
        xml.write_text(text.replace(old,new,1))
        r=subprocess.run([exe,'--check-vehicle',xml],cwd=root,capture_output=True,text=True)
        if reason:
            assert r.returncode and reason in r.stderr,r
        else:
            assert r.returncode==0 and '24 pivots' in r.stdout,r
        print(reason or 'Renamed vehicle loaded')
