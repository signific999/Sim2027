"""Exercise runtime clearcoat settings on a renamed copy of the local Vesper GT."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest
from xml.etree import ElementTree as ET


ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "build/Release/Sim2027.exe"
SOURCE = ROOT / "vehicles/VesperGT"


class PaintSettings(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temporary = tempfile.TemporaryDirectory(dir=ROOT / "build")
        cls.addClassCleanup(temporary.cleanup)
        cls.install = Path(temporary.name)
        (cls.install / "data").mkdir()
        (cls.install / "data/slc.bin").touch()
        folder = cls.install / "vehicles/FinishStudy"
        shutil.copytree(SOURCE, folder, ignore=shutil.ignore_patterns("*.s27", "*.veh"))
        cls.file = folder / "Sample.veh"

    def load(self, settings, invalid=None):
        tree = ET.parse(SOURCE / "VesperGT.veh")
        root = tree.getroot()
        root.set("Name", "Finish study")
        for field in ("PaintReflection", "PaintGrazing", "PaintRoughness"):
            root.attrib.pop(field, None)
        root.attrib.update(settings)
        tree.write(self.file, encoding="utf-8")
        result = subprocess.run([EXE, "--check-vehicle", self.file], cwd=self.install,
                                capture_output=True, text=True, errors="replace")
        output = result.stdout + result.stderr
        if invalid:
            self.assertNotEqual(result.returncode, 0, output)
            self.assertIn(invalid, output)
            return
        self.assertEqual(result.returncode, 0, output)
        cache = re.search(r'cache "([^"]+)"', result.stdout)
        self.assertIsNotNone(cache, output)
        geometry = self.install / cache[1] / "geometry.bin"
        self.assertTrue(geometry.is_file(), output)
        line = re.search(r"^Clearcoat: (.+)$", result.stdout, re.M)
        values = None if not line else dict(pair.split("=") for pair in line[1].split())
        return values, geometry

    def test_renamed_opt_in_and_legacy(self):
        legacy, cache = self.load({})
        self.assertIsNone(legacy)
        stamp = cache.stat().st_mtime_ns
        for settings, expected in [
            ({"PaintReflection": "0.05"}, (.05, .86, .006)),
            ({"PaintGrazing": "0.75"}, (.05, .75, .006)),
            ({"PaintRoughness": "0.12"}, (.05, .86, .12)),
            ({"PaintReflection": ".1", "PaintGrazing": ".8", "PaintRoughness": ".02"}, (.1, .8, .02)),
            ({"PaintReflection": "0", "PaintGrazing": "1", "PaintRoughness": "0"}, (0, 1, 0)),
            ({"PaintReflection": ".3", "PaintGrazing": ".3", "PaintRoughness": "1"}, (.3, .3, 1)),
        ]:
            with self.subTest(settings=settings):
                values, selected = self.load(settings)
                self.assertIsNotNone(values)
                actual = tuple(float(values[k]) for k in ("reflection", "grazing", "roughness"))
                self.assertEqual(actual, expected)
                self.assertEqual(selected, cache)
                self.assertEqual(selected.stat().st_mtime_ns, stamp)
        self.assertEqual(self.load({}), (None, cache))

    def test_invalid(self):
        for field, value in [("PaintReflection", "-0.01"), ("PaintGrazing", "1.1"),
                             ("PaintRoughness", "nan"), ("PaintReflection", "0.2x"),
                             ("PaintGrazing", ""), ("PaintRoughness", "inf")]:
            with self.subTest(field=field, value=value):
                self.load({field: value}, invalid=field)
        for settings in [{"PaintReflection": ".5", "PaintGrazing": ".2"},
                         {"PaintReflection": ".9"}, {"PaintGrazing": ".01"}]:
            with self.subTest(settings=settings):
                self.load(settings, invalid="PaintGrazing must be at least PaintReflection")


if __name__ == "__main__":
    unittest.main()
