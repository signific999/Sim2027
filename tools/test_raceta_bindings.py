"""Exercise the native parser and cold cook in a disposable standalone installation."""
from pathlib import Path
from tempfile import TemporaryDirectory
from shutil import copytree
import subprocess
exe=Path("build/Release/Sim2027.exe").resolve()
with TemporaryDirectory(dir="build") as tmp:
    root=Path(tmp).resolve()
    (root/"data").mkdir()
    (root/"data/slc.bin").touch()
    folder=root/"vehicles/Other"
    copytree("vehicles/Raceta",folder,ignore=lambda p,n:[i for i in n if i.endswith(('.blend','.wav','.veh'))])
    (folder/'Modules/StandardPod.veh').write_bytes(Path('vehicles/Raceta/Modules/StandardPod.veh').read_bytes())
    doc=Path('vehicles/Raceta/Raceta.veh').read_text(encoding='utf-8-sig')
    path=folder/"Alternate.veh"
    for old,new,error in [
      ('','',''),
      ('ShareEmitter="50"','ShareEmitter="49"','mismatched shared lens'),
      ('CoverDiameter="0.19129"','CoverDiameter="-1"','CoverDiameter'),
      ('Material="Optic_10 lens"','Material="Unknown diffuser"','Unbound cruiser emitter'),
      ('Mount="Optic_04"','Mount="MissingGuide"','Unknown cruiser fixture mount')]:
        assert old in doc,old
        path.write_text(doc.replace(old,new,1),encoding='utf8')
        result=subprocess.run([exe,"--check-vehicle",path],cwd=root,text=True,capture_output=True)
        if error:
            assert result.returncode and error in result.stderr,result
        else:
            assert result.returncode==0 and 'aircraftLights=62' in result.stdout,result
        print(error or 'Renamed copy passed')
