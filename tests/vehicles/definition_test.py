"""Regression checks using temporary assets and the Release vehicle loader."""
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/vehicles"))
from check_fleet import catalog, check


class VehicleDefinitions(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=ROOT / "build")
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name) / "Survey"
        self.folder.mkdir()
        source = ROOT / "vehicles/Kestrel"
        for mesh in source.glob("*.fbx"):
            shutil.copyfile(mesh, self.folder / mesh.name)
        self.file = self.folder / "Six.veh"
        self.original = source / "Kestrel.veh"
        self.tree = ET.parse(self.original)

    def resolve(self):
        self.tree.write(self.file, encoding="utf-8")
        return check(self.file)

    def test_rename(self):
        original = check(self.original)
        copy = self.resolve()
        self.assertFalse(original["errors"] + copy["errors"])
        self.assertEqual(copy["profiles"], original["profiles"])
        self.assertEqual(copy["components"], original["components"])
        self.assertEqual(copy["profiles"]["titanPower"], "1.25")
        self.assertEqual(copy["profiles"]["mast"], "1")
        self.assertFalse(copy["warnings"])

    def test_profile_override_and_legacy(self):
        self.file = self.folder / "Kestrel.veh"
        root = self.tree.getroot()
        for key in ("ExpeditionMast", "SuspensionScale", "SuspensionReferenceGravity",
                    "TitanPowerScale", "TitanSlipAllowance"):
            root.attrib.pop(key)
        self.assertIn("Legacy Kestrel", str(self.resolve()["warnings"]))
        root.attrib.update(ExpeditionMast="false", SoundProfile="Sport")
        report = self.resolve()
        self.assertEqual(report["profiles"]["sound"], "Sport")
        self.assertEqual(report["profiles"]["titanPower"], "1")
        self.assertEqual(report["profiles"]["mast"], "0")

    def test_wind_response(self):
        self.assertEqual(self.resolve()["profiles"]["airflow"], "Standard")
        aero = self.tree.getroot().find("Aerodynamics")
        if aero is None:
            aero = ET.SubElement(self.tree.getroot(), "Aerodynamics")
        wind = aero.find("WindSound")
        if wind is None:
            wind = ET.SubElement(aero, "WindSound")
        wind.set("Response", "Dynamic")
        self.assertEqual(self.resolve()["profiles"]["airflow"], "Dynamic")
        wind.set("Response", "Typo")
        self.assertIn("WindSound Response", str(self.resolve()["errors"]))

    def test_open_side_and_rotor_file(self):
        seat = self.tree.find("Interior/OperatorPositions/XMLOperatorPosition")
        seat.set("AcousticOpening", "Left")
        self.assertEqual(self.resolve()["components"]["openSeats"], "1")
        seat.set("AcousticOpening", "Typo")
        self.assertIn("AcousticOpening", str(self.resolve()["errors"]))
        seat.set("AcousticOpening", "None")
        self.tree.find("Aerodynamics").set("RotorVortexFile", "blade.wav")
        self.assertIn("RotorVortexFile", str(self.resolve()["errors"]))

    def test_v12_profiles(self):
        self.tree.getroot().set("SoundProfile", "TurboV12")
        self.assertIn("V12 SoundProfile", str(self.resolve()["errors"]))
        source = ROOT / "vehicles/P51"
        for path in source.iterdir():
            if path.is_file() and path.suffix.lower() in (".fbx", ".png", ".wav"):
                shutil.copyfile(path, self.folder / path.name)
            elif path.suffix.lower() == ".fbm" or path.name == "Airfoils":
                shutil.copytree(path, self.folder / path.name)
        shutil.copytree(source / "liveries/USA", self.folder / "liveries/USA")
        self.tree = ET.parse(source / "p-51d.veh")
        self.tree.getroot().set("Name", "Renamed piston aircraft")
        renamed = self.resolve()
        self.assertFalse(renamed["errors"])
        self.assertEqual(renamed["profiles"]["sound"], "GearedV12")
        self.assertEqual(renamed["components"]["fixedGuns"], "6")
        self.assertEqual(renamed["components"]["damageComponents"], "5")
        self.assertEqual(renamed["components"]["separableSurfaces"], "14")
        part = self.tree.find("Structure/Aileron")
        section = part.get("Section")
        part.set("Section", "Missing")
        self.assertIn("overlapping aileron", str(self.resolve()["errors"]))
        part.set("Section", section)
        wing = self.tree.find("Structure/Wing")
        fraction = wing.get("AreaFraction")
        wing.set("AreaFraction", "1")
        self.assertIn("Invalid outer wing dimensions", str(self.resolve()["errors"]))
        wing.set("AreaFraction", fraction)
        component = self.tree.find("DamageModel/Component[@Role='Engine']")
        component.set("Role", "Tail")
        self.assertIn("duplicate damage component", str(self.resolve()["errors"]))
        component.set("Role", "Engine")
        belt = self.tree.find("Weapons/FixedGuns/Belt")
        original = belt.get("Gun")
        belt.set("Gun", "Missing")
        self.assertIn("Missing XMLGun", str(self.resolve()["errors"]))
        belt.set("Gun", original)
        self.tree.getroot().set("SoundProfile", "TurboV12")
        self.assertEqual(self.resolve()["profiles"]["sound"], "TurboV12")
        self.tree.find(".//Transmission/AirfoilLinks").clear()
        self.assertIn("V12 SoundProfile", str(self.resolve()["errors"]))

    def test_mixed_belts(self):
        source = ROOT / "vehicles/P38"
        shutil.copytree(source, self.folder, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns("source", "*.blend*", "*.veh", "liveries"))
        shutil.copytree(source / "liveries/USAAFBF", self.folder / "liveries/USAAFBF")
        self.tree = ET.parse(source / "P-38.veh")
        self.tree.getroot().set("Name", "Renamed twin")
        report = self.resolve()
        self.assertFalse(report["errors"])
        self.assertEqual(report["components"]["fixedGuns"], "5")
        self.assertEqual(report["components"]["damageComponents"], "6")
        self.assertEqual(report["components"]["separableSurfaces"], "16")
        detail = self.tree.find("Structure/Wing")
        mesh = detail.get("DetailMesh")
        detail.set("DetailMesh", detail.get("Mesh"))
        self.assertIn("Invalid outer wing detail mesh", str(self.resolve()["errors"]))
        detail.set("DetailMesh", mesh)
        part = self.tree.find("Structure/Aileron")
        mass = part.get("MassKg")
        part.set("MassKg", "-1")
        self.assertIn("Invalid separable aileron", str(self.resolve()["errors"]))
        part.set("MassKg", mass)
        profile = self.tree.find("DamageModel")
        radius = profile.get("nacelleRadius")
        profile.set("nacelleRadius", "100")
        self.assertIn("damage nacelles", str(self.resolve()["errors"]))
        profile.set("nacelleRadius", radius)
        cannon = self.tree.find("Weapons/FixedGuns/Belt[@Group='Cannon']")
        for field, bad in (("Group", "Typo"), ("RateHz", "0"), ("TracerEvery", "1.5")):
            original = cannon.get(field)
            cannon.set(field, bad)
            self.assertTrue(self.resolve()["errors"])
            cannon.set(field, original)

    def check_jet_structure(self, report, components, surfaces):
        self.assertFalse(report["errors"], report["errors"])
        self.assertEqual(report["components"]["damageComponents"], str(components))
        self.assertEqual(report["components"]["separableSurfaces"], str(surfaces))
        wings = self.tree.findall("Structure/Wing")
        self.assertEqual(len(wings), 2)
        # Mirrored geometry must not borrow the other side's lift panel.
        panel = wings[0].get("Panel")
        wings[0].set("Panel", wings[1].get("Panel"))
        self.assertIn("Invalid outer wing panel", str(self.resolve()["errors"]))
        wings[0].set("Panel", panel)

    def test_twin_jet_structure(self):
        for aircraft, filename, surfaces in (("F14B", "F14Bv6.veh", 6),
                                             ("F15D", "f15c_all.veh", 18)):
            with self.subTest(aircraft=aircraft):
                source = ROOT / "vehicles" / aircraft
                target = self.folder / ("Survey" + str(surfaces))
                shutil.copytree(source, target, ignore=shutil.ignore_patterns(
                    "*.blend*", "*.veh", "*.rgba", "geometry.bin"))
                self.file = target / "Twin.veh"
                self.tree = ET.parse(source / filename)
                self.tree.getroot().set("Name", "Renamed twin turbofan")
                self.check_jet_structure(self.resolve(), 6, surfaces)

    def test_jet_starter(self):
        source = ROOT / "vehicles/F16"
        shutil.copytree(source, self.folder, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns("*.blend*", "*.veh"))
        self.tree = ET.parse(source / "f-16.veh")
        self.tree.getroot().set("Name", "Renamed single turbofan")
        report = self.resolve()
        self.assertFalse(report["errors"])
        self.assertEqual(report["components"]["jetStartKey"], "J")
        self.assertEqual(report["components"]["fixedGuns"], "1")
        self.check_jet_structure(report, 5, 12)
        profile = self.tree.find("Weapons/FixedGuns")
        for key, bad in (("Mechanism", "Unknown"), ("RateHz", "101")):
            old = profile.get(key)
            profile.set(key, bad)
            self.assertIn("FixedGuns", str(self.resolve()["errors"]))
            profile.set(key, old)
        belt = profile.find("Belt")
        belt.set("Group", "MachineGun")
        self.assertIn("FixedGuns", str(self.resolve()["errors"]))
        belt.set("Group", "Cannon")
        approach = self.tree.find("Avionics/Approach")
        for key, bad, message in (("Radio", "Absent", "Unknown Approach radio"),
                                  ("RangeNm", "0", "Invalid Approach")):
            old = approach.get(key)
            approach.set(key, bad)
            self.assertIn(message, str(self.resolve()["errors"]))
            approach.set(key, old)
        if (ROOT / "airports/KSLC/Airport.xml").is_file():
            old = approach.get("Runway")
            approach.set("Runway", "Unknown")
            self.assertIn("Unknown Approach runway", str(self.resolve()["errors"]))
            approach.set("Runway", old)
        av = self.tree.find("Avionics")
        av.remove(approach)
        self.assertIn("Missing Approach", str(self.resolve()["errors"]))
        av.append(approach)
        motor = self.tree.find(".//XMLMotor[@JetStartKey]")
        motor.set("JetStartKey", "12")
        self.assertIn("JetStartKey", str(self.resolve()["errors"]))
        del motor.attrib["JetStartKey"]
        self.assertEqual(self.resolve()["components"]["jetStartKey"], "-")
        self.tree.find(".//XMLActuator[@SoundRole]").set("SoundRole", "Unknown")
        self.assertIn("PoweredCanopy", str(self.resolve()["errors"]))

    def test_piston_rotor_sound(self):
        source = ROOT / "vehicles/R44"
        shutil.copyfile(source / "R44.fbx", self.folder / "R44.fbx")
        for name in ("R44.fbm", "liveries/Yellow"):
            shutil.copytree(source / name, self.folder / name)
        self.tree = ET.parse(source / "r44.veh")
        self.tree.getroot().set("Name", "Renamed helicopter")
        aero = self.tree.find("Aerodynamics")
        report = self.resolve()
        self.assertFalse(report["errors"])
        self.assertEqual(report["profiles"]["sound"], "PistonRotor")
        self.assertEqual(report["components"]["mainSoundBlades"], "2")
        self.assertEqual(report["components"]["beltClutch"], "1")
        idle = self.tree.find(".//IdleRPM")
        original = idle.text
        idle.text = "100"
        self.assertIn("belt clutch", str(self.resolve()["errors"]))
        idle.text = original
        rated = self.tree.find(".//RatedManifoldInHg")
        pressure = rated.text
        rated.text = "0"
        self.assertIn("RatedManifoldInHg", str(self.resolve()["errors"]))
        rated.text = pressure
        del aero.attrib["MainSoundBlades"]
        self.assertEqual(self.resolve()["components"]["mainSoundBlades"], "4")
        for value in ("0", "1.5", "13", "NaN"):
            aero.set("MainSoundBlades", value)
            self.assertIn("MainSoundBlades", str(self.resolve()["errors"]))
        aero.set("MainSoundBlades", "2")
        self.tree.getroot().set("SoundProfile", "Standard")
        self.assertIn("MainSoundBlades", str(self.resolve()["errors"]))

    def test_twin_turboshaft_audio(self):
        self.tree.getroot().set("SoundProfile", "TwinTurboshaft")
        self.assertIn("TwinTurboshaft", str(self.resolve()["errors"]))
        source = ROOT / "vehicles/AH64"
        for name in ("AH64-VR.fbx", "MainWheel.fbx", "MainWheel.COB", "BH_Base.png"):
            shutil.copyfile(source / name, self.folder / name)
        for name in ("Airfoils", "AH64-VR.fbm"):
            shutil.copytree(source / name, self.folder / name)
        self.tree = ET.parse(source / "AH64.veh")
        self.tree.getroot().set("Name", "Renamed turbine aircraft")
        renamed = self.resolve()
        self.assertFalse(renamed["errors"])
        self.assertEqual(renamed["profiles"]["sound"], "TwinTurboshaft")
        clip = self.tree.find(".//XMLMotorSound[@SoundRole='MainRotor']")
        clip.set("SoundRole", "Typo")
        self.assertIn("SoundRole", str(self.resolve()["errors"]))
        del clip.attrib["SoundRole"]
        self.assertIn("SoundRole", str(self.resolve()["errors"]))

    def test_invalid(self):
        for key, value in dict(SoundProfile="Typo", ExpeditionMast="yes", TitanSlipAllowance="2",
                               SuspensionScale="nan", FlyByWire="unknown", FlightSystem="unknown").items():
            with self.subTest(key=key):
                self.tree = ET.parse(self.original)
                self.tree.getroot().set(key, value)
                self.assertIn(key, str(self.resolve()["errors"]))

    def test_ambiguous_default(self):
        self.tree.getroot().set("DefaultVariant", "true")
        self.tree.write(self.file)
        self.tree.write(self.folder / "Second.veh")
        results = list(catalog(self.folder))
        self.assertEqual(len(results), 2)
        for result in results:
            self.assertIn("Multiple DefaultVariant", str(result["errors"]))

    def test_carrier_metadata(self):
        source = ROOT / "vehicles/Raceta"
        reports = {Path(r["file"]).name: r for r in catalog(source)}
        base, variant = reports["Raceta.veh"], reports["ScoutCarrier.veh"]
        for result in (base, variant):
            self.assertFalse(result["errors"], result["errors"])
            self.assertNotIn("Folder default depends on filename order", result["warnings"])
            self.assertEqual(result["motors"], ["RocketEngine", "RocketEngine"])
            self.assertEqual(result["startupProfiles"], ["Fast and Clean", "Cold and Dark"])
        self.assertTrue(base["folderDefault"])
        self.assertFalse(variant["folderDefault"])
        self.assertEqual(base["carrierBase"], "")
        self.assertEqual(variant["carrierBase"], "Raceta.veh")
        self.assertEqual(variant["name"], "Raceta Scout Expedition")
        self.assertEqual(variant["category"], base["category"])

    def test_renamed_carrier_metadata(self):
        # Put the variant first alphabetically, with a nonstandard base filename.
        source = ROOT / "vehicles/Raceta"
        shutil.copytree(source, self.folder, dirs_exist_ok=True,
                        ignore=shutil.ignore_patterns("*.blend*", "*.wav", "ScoutCarrier.veh"))
        base = self.folder / "ZBase.veh"
        (self.folder / "Raceta.veh").rename(base)
        self.file = self.folder / "Alternate.veh"
        self.tree = ET.parse(source / "ScoutCarrier.veh")
        self.tree.getroot().attrib.update(CarrierBase=base.name, Name='Survey "A"')
        self.tree.write(self.file, encoding="utf-8")
        variant, default = list(catalog(self.folder))
        self.assertFalse(variant["errors"] + default["errors"], [variant, default])
        self.assertTrue(default["folderDefault"])
        self.assertFalse(variant["folderDefault"])
        self.assertEqual(variant["name"], 'Survey "A"')
        self.assertEqual(variant["carrierBase"], base.name)
        self.assertEqual(variant["motors"], default["motors"])
        self.assertEqual(variant["startupProfiles"], default["startupProfiles"])
        self.tree.getroot().set("CarrierBase", "../ZBase.veh")
        self.assertIn("Invalid CarrierBase", str(self.resolve()["errors"]))


if __name__ == "__main__":
    unittest.main()
