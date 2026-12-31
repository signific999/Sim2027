"""Cook native vehicle rigs from a loose source tree. Only rig buffers enter .s27."""
import argparse
import ctypes as c
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
from xml.etree import ElementTree as ET


def digest(path):
    with path.open("rb") as src:
        return hashlib.file_digest(src, "sha256").hexdigest()


def compress(cab, handle, data):
    size = c.c_size_t()
    args = (handle, data, c.c_size_t(len(data)))
    cab.Compress(*args, None, 0, c.byref(size))
    if not size.value:
        raise c.WinError(c.get_last_error())
    buf = c.create_string_buffer(size.value)
    if not cab.Compress(*args, buf, size, c.byref(size)):
        raise c.WinError(c.get_last_error())
    return buf.raw[:size.value]


def write_rig(cache, target):
    files = sorted(cache.iterdir())
    if not 2 <= len(files) <= 200 or not {"geometry.bin", "index.txt"} <= {p.name for p in files}:
        raise ValueError(f"Incomplete geometry cache {cache}")
    cab = c.WinDLL("cabinet", use_last_error=True)
    handle = c.c_void_p()
    if not cab.CreateCompressor(2, None, c.byref(handle)):
        raise c.WinError(c.get_last_error())
    try:
        target.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=target.parent) as work:
            temp = Path(work) / target.name
            with temp.open("wb") as out:
                out.write(struct.pack("<8sI", b"S27RIG01", len(files)))
                out.seek(12 + 48 * len(files))
                entries = []
                for f in files:
                    if not re.fullmatch(r"geometry\.bin|index\.txt|paint[0-9]+\.rgba|normal[0-9]+\.rg", f.name):
                        raise ValueError(f"Unexpected file in rig cache {f}")
                    size = f.stat().st_size
                    if len(f.name) >= 24 or not 0 < size <= 512 * 1024**2:
                        raise ValueError(f"Invalid vehicle buffer {f}")
                    data = compress(cab, handle, f.read_bytes())
                    if len(data) > 512 * 1024**2:
                        raise ValueError(f"Compressed vehicle buffer too large {f}")
                    entries.append(struct.pack("<24sQQQ", f.name.encode(), out.tell(), len(data), size))
                    out.write(data)
                out.seek(12)
                out.write(b"".join(entries))
            temp.replace(target)
    finally:
        cab.CloseCompressor(handle)


def dependencies(root, selections):
    """The loader validates links. Record exact source bytes, including the nested pod and rover."""
    found = {}
    pending = list(selections)
    vehicles = root / "vehicles"
    while pending:
        path = pending.pop().resolve()
        path.relative_to(vehicles.resolve())
        key = path.relative_to(root).as_posix()
        if key in found:
            continue
        found[key] = digest(path)
        definition = ET.parse(path).getroot()
        for store in definition.findall("Stores/Items/XMLStore"):
            role = store.get("Role")
            if role in ("DetachableCargo", "Rover"):
                folder = vehicles if role == "Rover" else path.parent
                pending.append(folder / store.findtext("Loader", ""))
    return found


def cook(root, dst, name):
    if not name or name in (".", "..") or Path(name).name != name:
        raise ValueError(f"Invalid family name {name!r}")
    folder = root / "vehicles" / name
    selections = sorted(folder.glob("*.veh"))
    if not selections or any(folder.glob("*.s27")):
        raise ValueError(f"Expected loose .veh sources without cooked packages in {folder}")
    # Keep the shared resource on a complete definition. An inherited cargo
    # selection always gets its own sidecar, independent of the folder alias.
    caches = {}
    shared = None
    for file in selections:
        check = subprocess.run([root / "build/Release/Sim2027.exe", "--check-vehicle", file],
                               cwd=root, capture_output=True, encoding="utf-8", errors="replace")
        if check.returncode:
            raise RuntimeError(f"{file}: {check.stderr or check.stdout}")
        match = re.search(r'cache "([^"]+)"', check.stdout)
        if not match:
            raise ValueError(f"Missing cache line for {file}")
        cache = (root / match[1]).resolve()
        if cache.parent != (root / "build/vehicle-cache").resolve() or not cache.name.isdecimal():
            raise ValueError(f"Invalid cache path {cache}")
        doc = ET.parse(file).getroot()
        inherited = bool(doc.get("CarrierBase"))
        if not inherited and (shared is None or doc.get("DefaultVariant") == "true"
                              or doc.findtext("Simulation/DefaultVariant") == "true"):
            shared = cache
        caches[file] = (cache, inherited)
        print(name, file.name, cache, flush=True)
    if shared is None:
        raise ValueError(f"No complete definition in {folder}")
    packages = {name + ".s27": shared}
    for file, (cache, inherited) in caches.items():
        if inherited or cache != shared:
            packages[f"{name}/{file.name}.s27"] = cache
    manifest = {"definitions": dependencies(root, selections), "resources": {}}
    for key, cache in packages.items():
        target = dst / key
        write_rig(cache, target)
        manifest["resources"][key] = digest(target)
    (dst / f"{name}.cook.json").write_text(json.dumps(manifest, indent=2, sort_keys=True), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path("build/vehicle-cook"))
    parser.add_argument("--output", type=Path, default=Path("build/vehicle-resources"))
    parser.add_argument("families", nargs="*", default=["ArmoredCar", "Bavaria", "Raceta"])
    args = parser.parse_args()
    for family in args.families:
        cook(args.root.resolve(), args.output.resolve(), family)
