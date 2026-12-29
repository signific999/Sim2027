"""Run from the workspace after building Release. Only the fixture needs Python."""
from pathlib import Path
import shutil
import subprocess
import tempfile

exe = Path('build/Release/Sim2027.exe').resolve()
src = Path('vehicles/F15D')
with tempfile.TemporaryDirectory(dir='build') as tmp:
    root = Path(tmp).resolve()
    (root/'data').mkdir()
    (root/'data/slc.bin').touch()  # Keep simulated installation as the working directory.
    folder = root/'vehicles/Example'
    folder.mkdir(parents=True)
    for p in src.iterdir():
        if p.suffix.lower() == '.fbm':
            shutil.copytree(p, folder/p.name)
        elif p.name in ('f15d-exterior.fbx','f15d-interior.fbx','MainWheel.fbx','HUDGlass2.fbx') or \
                p.suffix.lower() in ('.jpg','._jpg','.bmp','.png'):
            shutil.copyfile(p,folder/p.name)

    def run(*args, ok=True):
        result = subprocess.run([exe,*args],cwd=root,capture_output=True,text=True)
        assert (result.returncode == 0) == ok, result.stderr
        return result.stdout if ok else result.stderr

    original = (src/'f15c_all.veh').read_bytes()
    a,b = folder/'A.VEH',folder/'B.veh'
    a.write_bytes(original)
    assert 'Vehicle Example\n' in run('--help')
    b.write_bytes(original.replace(b'Mass_Empty="31700"',b'Mass_Empty="30000"'))
    catalog = run('--help')
    assert all('Vehicle Example/'+p.name in catalog for p in (a,b))
    first = run('--check-vehicle',a)
    assert '99 pivots, 105 sections, 42 groups, 18 textures' in first and '14378.878129' in first
    cache = root/'build/vehicle-cache'
    index, = cache.glob('*/index.txt')
    stamp = index.stat().st_mtime_ns
    assert '13607.7711' in run('--check-vehicle',b)
    assert index.stat().st_mtime_ns == stamp and len(list(cache.iterdir())) == 1
    a.write_bytes(b.read_bytes())
    assert '13607.7711' in run('--check-vehicle',a)
    (folder/'MainWheel.fbx').touch()
    run('--check-vehicle',a)
    assert len(list(cache.iterdir())) == 2
    a.write_bytes(original.replace(b'MainWheel.cob',b'Missing.cob'))
    assert 'Missing.fbx' in run('--check-vehicle',a,ok=False)
    print('Source-only load, discovery, XML edits, cache reuse/invalidation and missing asset passed')
