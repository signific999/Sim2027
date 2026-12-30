"""Build optional Venus surface packs. Run from the simulator root.

python tools/terrain/venus.py --fetch
Rebuild without --fetch to use the cached GeoTIFFs and PDS raster.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess

import numpy as np
from PIL import Image

CACHE = Path("build/venus-input")
OUT = Path("data/orbit")
PRODUCTS = ("Topography_Global_4641m_v02", "C3-MDIR_Global_Mosaic_2025m",
            "MicrowaveEmissivity_Global_4641m", "FresnelReflectivity_Global_4641m")
USGS = "https://planetarymaps.usgs.gov/mosaic/Venus_Magellan_"
PDS = "https://pds-geosciences.wustl.edu/mgn/urn-nasa-pds-magellan_stereo_topography/data/"
STEREO = "mosaic_allstereo.img"
SHA256 = {
    PRODUCTS[0] + ".tif": "92dd2c8850b128f9dcceb400f1367e3df96229f5309840fee4275b74f192ea11",
    PRODUCTS[1] + ".tif": "833d5368564b626a787b6d0a2b2432a0afaa89f72d4b46e5221a19b3a01ec380",
    PRODUCTS[2] + ".tif": "91a5147a6056c914867c18b1e9e684529fdefef68c11745a2364d8d94c6f54f4",
    PRODUCTS[3] + ".tif": "eb0973cd313bafa5c7c352d62ffe49ca9162ff212f44104c0f34058dfa517318",
    STEREO: "590e148f68c919e12df5686e32d9788bf0f98bd95cb4e62d4e1263e0385d4522",
}


def prepare_inputs(fetch, material_only):
    CACHE.mkdir(parents=True, exist_ok=True)
    for name, expected in SHA256.items():
        if material_only and name == STEREO:
            continue
        path = CACHE / name
        source = path
        if fetch and not path.exists():
            base = PDS if name == STEREO else USGS
            source = path.with_suffix(".part")
            subprocess.run(["curl.exe", "-fSL", "--retry", "2", base + name, "-o", source], check=True)
        digest = hashlib.sha256()
        with source.open("rb") as stream:
            while block := stream.read(1 << 20):
                digest.update(block)
        if digest.hexdigest() != expected:
            raise ValueError(f"Check survey version or incomplete download: {source}")
        if source != path:
            source.replace(path)


def raster(product, size, dtype):
    path = CACHE / (product + ".tif")
    with Image.open(path) as im:
        tags = im.tag_v2
        offsets = tags[273]
        assert im.size == size and tags[259] == 1 and len(offsets) == size[1]
        assert np.all(np.diff(offsets) == size[0] * np.dtype(dtype).itemsize)
        x, y = tags[33922][3:5]
        pixel = tags[33550][0]
    a = np.memmap(path, dtype, "r", offset=offsets[0], shape=size[::-1])
    # The radiometry products start one pixel to the north-west of GTDR.
    col = round((-19009777.15 - x) / pixel)
    row = round((y - 9504888.57) / pixel)
    assert (col, row) == (size[0] == 8193,) * 2
    return a[row:, col:]


def coverage_map(base):
    # Keep the original no-data footprint even though global_fields fills
    # holes for continuous contact. One little-endian bit per global cell.
    topo = raster(PRODUCTS[0], (8192, 4096), "<i2")
    valid = topo != -32768
    assert np.array_equal(topo[valid], base[valid]), "Venus.global differs from GTDR"
    packed = np.packbits(valid, bitorder="little")
    packed.tofile(OUT / "Venus.coverage.tmp")
    (OUT / "Venus.coverage.tmp").replace(OUT / "Venus.coverage")
    print("Verified", valid.sum(), "GTDR measurements")


def material_map(base):
    Image.MAX_IMAGE_PIXELS = 180_000_000  # fixed-size USGS C3 mosaic
    sar = raster(PRODUCTS[1], (18775, 9388), "u1")
    emissivity = raster(PRODUCTS[2], (8193, 4097), "<i2")
    reflectivity = raster(PRODUCTS[3], (8193, 4097), "u1")
    # Fill missing radar with a neutral response BEFORE filtering.
    radar = Image.fromarray(np.where(sar == 0, 126, sar)).resize((8192, 4096), Image.Resampling.BOX)
    rgba = np.empty((4096, 8192, 4), "u1")
    rgba[:, :, 0] = np.asarray(radar)
    rgba[:, :, 1] = np.clip((np.where(emissivity > 0, emissivity, 8501)-6501)*.064, 0, 255)
    rgba[:, :, 2] = np.where(reflectivity > 0, reflectivity, 24)
    rgba[:, :, 3] = np.clip(np.rint((base.astype("f") - 800)/64) + 64, 0, 255)
    rgba.tofile(OUT / "Venus.material.tmp")
    (OUT / "Venus.material.tmp").replace(OUT / "Venus.material")


def stereo_grid(base):
    # PDS mosaic_allstereo.hdr, .xml. 600 m equirectangular posts.
    # Average 2x2 samples to 1200 m, close to the actual stereo resolution.
    img = np.memmap(CACHE / STEREO, "<f4", "r", shape=(21549, 34505))
    index = np.zeros((85, 135), "<u4")
    path = OUT / "Venus.stereo.tmp"
    count = 0
    step = 8192 / (2*np.pi*6051800)
    u = (np.arange(17252)*1200 + 600 - 1690078.35735304)*step + 4095.5
    x = u.astype(int)
    fx = (u-x).astype("f")
    with path.open("wb") as out:
        index.tofile(out)
        for j in range(len(index)):
            start, stop = max(0, j*128-5), min(10774, (j+1)*128+5)
            a = img[start*2:stop*2, :34504].reshape(stop-start, 2, -1, 2)
            good = ((a > 5000) & (a < 25000)).all(axis=(1, 3))
            h = np.where(good, a[:, 0, :, 0], 0).astype("f")
            for dy, dx in ((0, 1), (1, 0), (1, 1)):
                h += np.where(good, a[:, dy, :, dx], 0)
            h = h*.25 - 11800  # PDS radius offset 6040000 minus mean radius
            v = 2047.5 - (8143885.38509742 - np.arange(start, stop)*1200 - 600)*step
            y = v.astype(int)[:, None]
            fy = v[:, None].astype("f")-y.astype("f")
            # Only the residual is added at runtime. Feather across holes and
            # outer boundaries with the same halo on both sides of every tile.
            def row(k):
                return base[k, x]*(1-fx) + base[k, (x+1)%8192]*fx
            delta = h - (row(y)*(1-fy) + row(y+1)*fy - 800)
            good &= np.abs(delta) < 3000
            weight = np.zeros_like(h)
            for _ in range(5):
                pad = np.pad(good, 1)
                good &= pad[2:, 1:-1] & pad[:-2, 1:-1] & pad[1:-1, 2:] & pad[1:-1, :-2]
                weight += good*.2
            strip = np.zeros((128, 135*128), "<i2")
            i = j*128-start
            values = np.rint((delta*weight)[i:i+128])
            strip[:len(values), :17252] = values
            for k in range(index.shape[1]):
                tile = strip[:, k*128:(k+1)*128]
                if tile.any():
                    count += 1
                    index[j, k] = count
                    tile.tofile(out)
        out.seek(0)
        index.tofile(out)
    assert count > 1000
    path.replace(OUT / "Venus.stereo")
    print(count, "nonempty stereo tiles")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--material-only", action="store_true")
    parser.add_argument("--coverage-only", action="store_true",
                        help="build only the optional measurement mask from cached topography")
    args = parser.parse_args()
    if not args.coverage_only:
        prepare_inputs(args.fetch, args.material_only)
    base = np.memmap(OUT / "Venus.global", "<i2", "r", shape=(4096, 8192))
    coverage_map(base)
    if args.coverage_only:
        raise SystemExit(0)
    material_map(base)
    if not args.material_only:
        stereo_grid(base)
