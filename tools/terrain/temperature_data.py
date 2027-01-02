"""Cook the global Earth air temperature atlas. Run from the Sim2027 root."""
import hashlib
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
CACHE = ROOT / "build/weather"
TARGET = ROOT / "data/temperature.bin"
# Bootstrap installs into deps/python. Ordinary Python installations work too.
sys.path.insert(0, str(ROOT / "deps/python"))
import h5py
import numpy as np

BASE = "https://downloads.psl.noaa.gov/Datasets/ncep.reanalysis"
NORMALS = BASE + ".derived/surface_gauss/"
SOURCES = {
    "tmin": (NORMALS + "tmin.2m.mon.ltm.1991-2020.nc",
             "9637e8dd144fcec2b09a6681906392c0b2ce3c7465cf32b494109dd3abe51378"),
    "tmax": (NORMALS + "tmax.2m.mon.ltm.1991-2020.nc",
             "d45b48f944f84c003087c3383dd23ad7438d4e0d0ddc34e18e02d58e69fcfe17"),
    "hgt": (BASE + "/surface_gauss/hgt.sfc.gauss.nc",
            "0862a41820743c04e94c89b0475d734232f517431951dd9d413658e87d6f5d88"),
}


def cached(url, digest):
    path = CACHE / url.rsplit("/", 1)[1]
    source = path if path.exists() else path.with_suffix(".part")
    if source != path:
        subprocess.run(["curl.exe" if sys.platform == "win32" else "curl",
                        "-fsSL", "--retry", "2", "--max-time", "180",
                        "-o", str(source), url], check=True)
    if hashlib.sha256(source.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected NOAA file digest for {source}. Verify the upstream edition.")
    if source != path:
        source.replace(path)
    return path


def cook():
    CACHE.mkdir(exist_ok=True, parents=True)
    data = {}
    lat = None
    for key, pair in SOURCES.items():
        with h5py.File(cached(*pair), "r") as nc:
            rows = nc["lat"][:]
            if lat is None:
                lat = rows
            units = b"m" if key == "hgt" else b"degK"
            data[key] = nc[key][:].astype(np.float64)
            if (not np.array_equal(rows, lat) or not np.all(np.diff(lat) < 0)
                    or not np.array_equal(nc["lon"][:], np.arange(192) * 1.875)
                    or nc[key].attrs["units"] != units
                    or data[key].shape != (1 if key == "hgt" else 12, 94, 192)
                    or not np.isfinite(data[key]).all()):
                raise ValueError(f"Unexpected NOAA {key} grid or units")
    lo, hi, elev = data["tmin"], data["tmax"], data["hgt"]
    if (lo.min() < 163.15 or hi.max() > 343.15 or np.any(lo > hi)
            or elev.min() < -1000 or elev.max() > 9000):
        raise ValueError("Out of range or missing temperature or height")
    # Cell-major layout. Store reference metres, then 12 pairs of centidegrees.
    cells = np.empty((94, 192, 25), dtype="<i2")
    cells[:, :, 0] = np.rint(elev[0])
    cells[:, :, 1::2] = np.rint((lo.transpose(1, 2, 0) - 273.15) * 100)
    cells[:, :, 2::2] = np.rint((hi.transpose(1, 2, 0) - 273.15) * 100)
    payload = b"SIMTMP01" + lat[::-1].astype("<f4").tobytes() + cells[::-1].tobytes()
    TARGET.parent.mkdir(exist_ok=True)
    tmp = TARGET.with_suffix(".part")
    tmp.write_bytes(payload)
    tmp.replace(TARGET)
    print(TARGET, len(payload), hashlib.sha256(payload).hexdigest())


if __name__ == "__main__":
    cook()
