"""Validate the optional Mercury pack without loading a renderer or downloading inputs."""
from pathlib import Path
import struct
import numpy as np


def verify(root):
    globe = root / "MercuryMDIS.orb"
    with globe.open("rb") as source:
        assert struct.unpack("<3I", source.read(12)) == (8192, 4096, 13)
    assert globe.stat().st_size == 12 + sum(4*(8192 >> k)*(4096 >> k) for k in range(13))
    rgba = np.memmap(globe, "u1", "r", offset=12, shape=(4096, 8192, 4))
    dem = np.memmap(root / "MercuryDEM.tif", "<i2", "r", offset=92981, shape=(11520, 23040))
    # Independent pixel-centre checks on both sides of the prime meridian.
    for j in range(100, 4000, 419):
        for i in range(0, 8192, 501):
            x = ((i + .5) * 23040 / 8192 + 11520) % 23040
            y = (j + .5) * 11520 / 4096
            z = (int(rgba[j, i, 3]) - 128) * 64
            window = dem[int(y)-2:int(y)+3, np.arange(int(x)-2, int(x)+3) % 23040]
            assert window.min()*.5-332 <= z <= window.max()*.5-268, (i, j, z)
    sites = [(162.7, 32.57, -637), (62.92, 85.15, -4169), (-38.02, -56.30, -1049)]
    with (root / "Mercury.regions").open("rb") as source:
        assert struct.unpack("<4sI", source.read(8)) == (b"REG1", len(sites))
        record = struct.Struct("<16s4d3I")
        for k, (lon, lat, datum) in enumerate(sites):
            name, west, north, dx, dy, w, h, kind = record.unpack(source.read(record.size))
            assert w*h <= 4194304 and w == dx*256 and h == dy*256 and kind == k+1
            a = np.fromfile(source, "u1", w*h).reshape(h, w)
            i, j = int((lon-west)*256), int((north-lat)*256)
            assert abs(i-w//2) <= 1 and abs(j-h//2) <= 1 and a[j, i] > 1
            if kind == 2:
                assert np.any(a == 1) and np.any(a == 0)
            path = root / f"MercurySurvey{k}"
            assert int(path.with_suffix(".datum").read_text()) == datum
            assert path.with_suffix(".ice").stat().st_size == 4096**2
            def grid(ext, side):
                p = path.with_suffix(ext)
                assert p.stat().st_size == 2*side*side
                return np.memmap(p, "<i2", "r", shape=(side, side))
            far = grid(".far", 2048)[960:1088, 960:1088].astype(float)*8192/32767
            near = grid(".height", 4096)[::32, ::32].astype(float)*1024/32767
            z, x = np.ogrid[-64:64, -64:64]
            blend = (np.hypot(x, z)*32 >= 1100) & (np.hypot(x, z)*32 <= 1800)
            residual = np.percentile(abs(near-far)[blend], 95)
            assert residual < 4, (name, residual)
            print(name.rstrip(b"\0").decode(), "p95 local detail in blend", round(residual, 2), "m")
        assert not source.read(1)


def verify_motion(root):
    # At this sun angle the first bright terrain row should be followed
    # by solid ground all the way down. Ignore isolated stars above it.
    image = np.fromfile(root / "caloris-grid-horizon.rgba", "u1").reshape(768, 1280, 4)
    lit = image[100:190, :, 1] > 42
    gaps = np.count_nonzero(lit[:-1] & ~lit[1:])
    assert lit[0].mean() < .05 and lit[-1].mean() > .95, "Missing skyline"
    print("Caloris horizon light-to-dark transitions", gaps)
    assert gaps < 40, "Sky visible below Mercury horizon"
    rows = np.loadtxt(root / "caloris-grid-motion.csv", delimiter=",", skiprows=1)
    assert rows.shape == (240, 7) and np.isfinite(rows).all()
    assert np.ptp(rows[:160, 5]) > .1 and np.ptp(rows[160:, 6]) > .04, "Camera did not move"
    for label, run in [("orbit", rows[:160]), ("pan", rows[160:])]:
        print(label, "max stream ms", run[:, 1].max(), "total frame ms p95/max",
              np.percentile(run[:, 2], [95, 100]), "page changes", int(run[:, 4].sum()))


def verify_grid(frame):
    # WorldEditor --caloris-grid. The foreground slope avoids the crater
    # silhouette. Measure normal jumps, independent of light and albedo.
    image = np.fromfile(frame, "u1").reshape(768, 1280, 4)
    slope = image[230:650, 100:680, :3:2].astype("i2")
    assert np.ptp(slope, axis=(0, 1)).max() > 5, "Missing slope normals"
    jumps = sum(np.count_nonzero(abs(np.diff(slope, axis=k)) >= 2) for k in (0, 1))
    print("Caloris foreground normal jumps", jumps)
    # Original shader had 14,917 jumps. Allow for device rounding.
    assert jumps < 1000, "Visible Caloris elevation-cell boundaries"


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("--grid", action="store_true", help="Check WorldEditor --caloris-grid output")
    args = parser.parse_args()
    verify(Path("data/orbit"))
    if args.grid:
        verify_grid(Path("build/caloris-grid-Normals.rgba"))
        verify_motion(Path("build"))
