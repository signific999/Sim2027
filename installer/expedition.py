"""Build the closed Raceta/Scout dependency set for the Windows content installer."""
import json
from pathlib import Path
from cook_vehicles import cook, dependencies, digest


def bundle(rigs):
    families = ("Raceta", "Scout")
    root = Path.cwd()
    if rigs is None:
        rigs = root / "build/expedition-rigs"
        for family in families:
            cook(root, rigs, family)
    result = {}
    for family in families:
        manifest = json.loads((rigs / (family + ".cook.json")).read_text(encoding="utf8"))
        folder = Path("vehicles") / family
        inputs = dependencies(root, folder.glob("*.veh"))
        if inputs != manifest["definitions"]:
            raise ValueError(f"Stale {family} definitions. Recook both expedition vehicles.")
        for name in inputs:
            p = Path(name)
            if p.parts[1] not in families or p.suffix != ".veh":
                raise ValueError(f"Unexpected expedition dependency {name}")
            result[name] = p
        allowed = {family + ".s27": folder / "vehicle.s27"}
        if family == "Raceta":
            allowed["Raceta/ScoutCarrier.veh.s27"] = folder / "ScoutCarrier.veh.s27"
        if set(manifest["resources"]) != set(allowed):
            raise ValueError(f"Unexpected or missing {family} rig selection")
        for name, dest in allowed.items():
            resource = rigs / name
            if digest(resource) != manifest["resources"][name]:
                raise ValueError(f"Invalid cooked resource {name}")
            result[dest.as_posix()] = resource
    for name in ("vehicles/Raceta/Engine.wav","vehicles/Raceta/viper_idle.wav",
                 "vehicles/Raceta/viper_thrust.wav","vehicles/Raceta/wind.wav",
                 "vehicles/Raceta/SoundSources.txt","vehicles/Raceta/ATTRIBUTION.md",
                 "sounds/Raceta/exhaust.wav","sounds/Raceta/Source.txt"):
        result[name] = Path(name)
    return result


def expedition_fixture(packs):
    # Same assignments, hashes, ZIP writer and setup engine as the full build.
    # Retain only the data touched by --scout-test and --check-vehicle.
    keep = {"surfaces.csv", "data/orbit/Titan1.height", "data/orbit/Titan.global",
            *(f"data/{n}.bin" for n in ("base","slc","banks","water","reservoirs","hydrolakes","roads","roadside")),
            *(f"data/orbit/{i}.vec" for i in range(601,607))}
    subset = {}
    for group, items in packs.items():
        if group in ("vehicle-Raceta", "vehicle-Scout", "runtime"):
            subset[group] = items
        elif group in ("core","orbit","auto:vehicle-Raceta","auto:vehicle-Raceta,orbit","auto:vehicle-Scout,orbit"):
            subset[group] = [(p,n) for p,n in items if n in keep or
                             n.startswith(("actors/", "airports/KSLC/", "scripts/launch/Run-Scout-", "scripts/launch/Run-Cargo-",
                                           "scenarios/Scout", "scenarios/CargoExchange", "sounds/Tires/"))]
    return subset
