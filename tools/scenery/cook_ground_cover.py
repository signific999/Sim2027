"""Cook the three CC0 photographic ground sets into a D3D12 texture array.

See scenarios/ground-cover.md for provenance, dimensions and texture layout.
"""

import argparse
import hashlib
from io import BytesIO
from pathlib import Path
from urllib.request import urlopen

import numpy as np
from PIL import Image


SIZE = 1024
# Filename stem and SHA-256 for the exact original 1K PNG files.
SOURCES = {
    "forrest_ground_03": {
        "diff": "a0a8ea8d4d8384f84bd59dce839ea56f8ef6e748995f4b2d04bc179491dc09d9",
        "nor_gl": "ef72d2cc4cba1f542e45ac262ca0b2c63fd2885e1ca8bd05d02f494662ca3fa1",
        "arm": "8fabfac11dc9f8d5799f829d1bc7f8e23d754f4b55c2bdbec22fb4177fc227cf",
        "disp": "2d21b134c79d6a7ea1d8ed8059facf54cc7220ab99dfa54e20db3dbebb43801b",
    },
    "forest_leaves_02": {
        "diffuse": "09903abd88ae5a12932b79f03b0da15f7a952e9b43a4ad041eac31a3b925736d",
        "nor_gl": "e7c093e4bb65ed46b441b77fbe84e84d26587b2ac6989c4ebc21539386524c0c",
        "arm": "2f0e750e00da4c37039efc2291389d99575c0c6c3c7f6fe28dc02cb47abdf1cb",
        "disp": "c5d626de38deda9fcbdb00f53f1898698bef11d264b8a2bdeb4fdcd42d399e90",
    },
    "moon_02": {
        "diff": "d33c7fe793c3bf014df871cf353e64775ce61a17feaf501ab98c28299e19c05a",
        "nor_gl": "eed428037fb48cf391547db6b7acf37102cb8144abd5cc8e9fc09dbaebdac28b",
        "arm": "b7fcd48cebc3fcd9a97f4188c311023b5205838e0edabcd2c8546e3d05a13519",
        "disp": "092d2eaccaaf2263ca87cb7390ce2abe36d1ee632b6ec940430c55faeb4318f0",
    },
}


def load(cache, fetch, asset, channel):
    filename = f"{asset}_{channel}_1k.png"
    path = cache / filename
    if path.exists():
        data = path.read_bytes()
    elif fetch:
        url = f"https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/{asset}/{filename}"
        with urlopen(url, timeout=60) as response:
            data = response.read(16 * 1024 * 1024)
    else:
        raise FileNotFoundError(f"{path} missing, supply original maps or use --fetch")
    if hashlib.sha256(data).hexdigest() != SOURCES[asset][channel]:
        raise ValueError(f"Unexpected content for {filename}")
    if not path.exists():
        cache.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    with Image.open(BytesIO(data)) as image:
        if image.size != (SIZE, SIZE):
            raise ValueError(f"Expected {SIZE} x {SIZE} map for {filename}")
        a = np.asarray(image)
        # Preserve the full range of grayscale 16-bit displacement sources.
        if channel == "disp" and a.ndim == 3:
            a = a[:, :, 0]
        return a.astype(np.float32) / float(np.iinfo(a.dtype).max)


def pack(a):
    return np.rint(np.clip(a, 0, 1) * 255).astype(np.uint8).tobytes()


def half(a):
    return (a[::2, ::2] + a[::2, 1::2] + a[1::2, ::2] + a[1::2, 1::2]) * .25


def cook(cache, fetch, asset):
    diffuse, normal, arm, height = (load(cache, fetch, asset, k) for k in SOURCES[asset])
    diffuse = np.where(diffuse <= .04045, diffuse / 12.92, ((diffuse + .055) / 1.055) ** 2.4)
    normal = 2 * normal - 1
    normal[:, :, :2] -= normal[:, :, :2].mean((0, 1), dtype=np.float64)
    surface = np.dstack((diffuse, arm[:, :, 0]))
    detail = np.dstack((normal, arm[:, :, 1], height))

    colors = bytearray()
    normals = bytearray()
    while True:
        rgb = surface[:, :, :3]
        srgb = np.where(rgb <= .0031308, 12.92 * rgb, 1.055 * rgb ** (1 / 2.4) - .055)
        colors.extend(pack(np.dstack((srgb, surface[:, :, 3]))))
        n = detail[:, :, :3]
        n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-8)
        normals.extend(pack(np.dstack((.5 + .5 * n[:, :, :2], detail[:, :, 3:]))))
        if len(surface) == 1:
            break
        surface, detail = half(surface), half(detail)
    print(asset, "linear RGB + AO", surface[0, 0], "normal + roughness + height", detail[0, 0])
    return colors, normals


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=Path("build/ground-sources"))
    parser.add_argument("--fetch", action="store_true", help="Fetch missing Poly Haven maps")
    parser.add_argument("--output", type=Path, default=Path("scenarios/ground-cover.rgba"))
    parser.add_argument("--check", action="store_true", help="Recreate and compare without writing")
    args = parser.parse_args()
    materials = [cook(args.cache, args.fetch, asset) for asset in SOURCES]
    data = b"".join(layer for group in zip(*materials) for layer in group)
    if len(data) != 33554424:
        raise ValueError("Unexpected size for 6 slices with 11 mips")
    if args.check:
        if args.output.read_bytes() != data:
            raise ValueError(f"Cooked bytes differ from {args.output}")
    else:
        args.output.write_bytes(data)
    print(args.output, len(data), "bytes", hashlib.sha256(data).hexdigest())


if __name__ == "__main__":
    main()
