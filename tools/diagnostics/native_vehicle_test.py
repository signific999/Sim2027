"""Run from the workspace after building Release. Only the fixture needs Python."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

exe = Path(sys.argv[1] if len(sys.argv)>1 else 'build/Release/Sim2027.exe').resolve()
src = Path('vehicles/F15D')
with tempfile.TemporaryDirectory(dir='build') as tmp:
    root = Path(tmp).resolve()
    (root/'data').mkdir()
    (root/'data/slc.bin').touch()  # Keep simulated installation as the working directory.
    folder = root/'vehicles/Example'
    folder.mkdir(parents=True)
    original = (src/'f15c_all.veh').read_bytes()
    meshes = {Path(node.attrib['Filename']).with_suffix('.fbx').name
              for node in ET.fromstring(original).findall('MeshList/XMLMeshLOD')}
    meshes.add('MainWheel.fbx')
    for p in src.iterdir():
        if p.suffix.lower() == '.fbm' or p.name in ('Airfoils', 'Engines'):
            shutil.copytree(p, folder/p.name)
        elif p.name in meshes or \
                p.suffix.lower() in ('.jpg','._jpg','.bmp','.png'):
            shutil.copyfile(p,folder/p.name)

    def run(*args, ok=True):
        result = subprocess.run([exe,*args],cwd=root,capture_output=True,text=True)
        assert (result.returncode == 0) == ok, result.stderr
        return result.stdout if ok else result.stderr

    a,b = folder/'A.VEH',folder/'B.veh'
    a.write_bytes(original)
    assert 'Vehicle Example\n' in run('--help')
    b.write_bytes(original.replace(b'Mass_Empty="31700"',b'Mass_Empty="30000"'))
    catalog = run('--help')
    assert all('Vehicle Example/'+p.name in catalog for p in (a,b))
    first = run('--check-vehicle',a)
    assert '99 pivots, 105 sections, 43 groups, 21 textures' in first and '14378.878129' in first
    cache = root/'build/vehicle-cache'
    index, = cache.glob('*/index.txt')
    # The offline cooker reads this line and packs every file in the directory.
    assert root/re.search(r'cache "(.+)"', first)[1] == index.parent
    assert all(re.fullmatch(r'geometry\.bin|index\.txt|paint[0-9]+\.rgba|normal[0-9]+\.rg', p.name)
               for p in index.parent.iterdir())
    stamp = index.stat().st_mtime_ns
    fixture = ET.fromstring(original)
    cover = fixture.find('Lights/AircraftLight[@Optical="true"]')
    assert cover.get('LensObject') and not cover.get('Lens')
    cover.set('LensObject','NonexistentCover')
    a.write_bytes(ET.tostring(fixture))
    assert 'Unknown AircraftLight LensObject' in run('--check-vehicle',a,ok=False)
    for key, value, error in [
        ('LensPatch','0','LensPatch'), ('LensFaces','7-2','LensFaces'),
        ('LensDuplicate','MissingCopy','LensDuplicate'),
        ('Aperture','0','Aperture'), ('Optical','maybe','Optical'),
        ('LensAxis','0 0 0','LensAxis'), ('End','1 2 3','Optical')
    ]:
        fixture = ET.fromstring(original)
        fixture.find('Lights/AircraftLight[@Optical="true"]').set(key,value)
        a.write_bytes(ET.tostring(fixture))
        failure = run('--check-vehicle',a,ok=False)
        assert 'AircraftLight' in failure and error in failure, failure
    a.write_bytes(original)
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
