"""Exercise local geography overlays without touching an installed catalog."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
exe = root / 'build/Release/Sim2027.exe'
with tempfile.TemporaryDirectory(dir=root / 'build') as folder:
    home = Path(folder)
    (home / 'data').mkdir()
    (home / 'data/slc.bin').touch()  # retain this working directory
    catalog = home / 'PlanetaryContent/Landmarks.xml'
    catalog.parent.mkdir()

    def run(entries=None, error=None):
        if entries is not None:
            catalog.write_text(f'<Landmarks version="1">{entries}</Landmarks>', encoding='utf8')
        check = subprocess.run([exe, '--landmark-test'], cwd=home, capture_output=True, text=True)
        if error:
            assert check.returncode and error in check.stderr, check
        else:
            assert check.returncode == 0, check
        return check.stdout

    stock = run()
    assert "Mimas HERSCHEL" in stock and "Tethys ODYSSEUS" in stock
    crater = ('<Crater body="Rhea" name="TEST BASIN" lat="12" lon="179.99" '
              'radiusM="5000" rimM="90" depthM="350" peakM="140" peakOffset="0" peakWidth=".25"/>')
    point = '<Target body="Titan" name="TEST SITE" lat="90" lon="-180"/>'
    assert run(crater + point) == stock + "Rhea TEST BASIN 12 179.99\nTitan TEST SITE 90 -180\n"
    run(point + point, "Duplicate landmark")
    run(point.replace("90", "91"), "Invalid lat")
    run(crater.replace("5000", "nan"), "Invalid radiusM")
    run(crater.replace("Rhea", "Venus"), "Crater requires")
    run(point.replace("Titan", "Jupiter"), "No surface")
    print("Stock geography, crater seam, polar target and invalid overlays passed")
