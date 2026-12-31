"""Offline F-16 exterior atlas cook. Run from the Sim2027 root with NumPy and Pillow."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import shutil

import numpy as np
from PIL import Image, ImageFilter


AIRCRAFT = Path("vehicles/F16")
LIVE = AIRCRAFT / "f-16-and-cockpit4.fbm"
SOURCE = AIRCRAFT / "Source" / "Exterior"
STAGE = Path("build/f16-exterior/cooked")
INPUTS = {
    "f16.png": "2d08cfd8b5de0f06ce53f6749a69d77d88bb7e504c995b1562385c79dc3a9563",
    "nozzle-section.png": "6cb72476a682465697f803c714dc2ab4239547c4982fbe8c8f3f232d3806fef1",
}
NORMAL = "f16_normalDX.png"


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def originals():
    SOURCE.mkdir(parents=True, exist_ok=True)
    for name, expected in INPUTS.items():
        src = SOURCE / name
        if not src.exists():
            if digest(LIVE / name) != expected:
                raise ValueError(f"Missing original {src}. Check source revision before baking.")
            shutil.copy2(LIVE / name, src)
        if digest(src) != expected:
            raise ValueError(f"Source revision changed for {name}. Review the atlas mask.")


def refine(rgb, nozzle):
    """Interpolate four subpixel samples with the exact original texel average.

    Estimate slopes from central differences with a mild contrast boost.
    Limit the result to avoid colour halos at UV borders.
    """
    h, w, _ = rgb.shape
    output = np.empty((h*2, w*2, 3), np.uint8)
    padded = np.pad(rgb, ((1, 1), (1, 1), (0, 0)), mode="edge")
    for y in range(0, h, 64):
        tile = padded[y:y+66].astype(np.int16)
        c = tile[1:-1, 1:-1]
        n, s, l, r = tile[:-2, 1:-1], tile[2:, 1:-1], tile[1:-1, :-2], tile[1:-1, 2:]
        dx, dy = r-l, s-n
        # A pair of opposite subpixels has zero net contribution. Limit slopes
        # to neighbouring contrast and retain sharp isolated lines and dots.
        low = np.minimum(np.minimum(l, r), np.minimum(n, s))
        high = np.maximum(np.maximum(l, r), np.maximum(n, s))
        limit = np.maximum(np.minimum(c-low, high-c), 0)
        a = np.rint((dx+dy)*.155).astype(np.int16)
        b = np.rint((dy-dx)*.155).astype(np.int16)
        if nozzle:
            # Fine directional metal grain on petal strips. Keep the dark
            # perforations clean and cancel the grain at exactly mip 1.
            u = np.arange(w, dtype=np.float32)[None, :]
            v = np.arange(y, y+len(c), dtype=np.float32)[:, None]
            grain = np.rint(np.sin(1.21*u + .032*v) + np.sin(2.81*u - .011*v))
            grain = grain[:, :, None].astype(np.int16) * (c.min(axis=2, keepdims=True) > 15)
            a += grain
            b -= grain
            limit = np.minimum(limit+2, np.minimum(c, 255-c))
        a = np.clip(a, -limit, limit)
        b = np.clip(b, -limit, limit)
        rows = output[2*y:2*(y+len(c))]
        rows[::2, ::2], rows[1::2, 1::2] = c-a, c+a
        rows[::2, 1::2], rows[1::2, ::2] = c-b, c+b
        total = rows.astype(np.uint16).reshape(len(c), 2, w, 2, 3).sum((1, 3), dtype=np.uint16)
        if not np.array_equal(total, c*4):
            raise ValueError("Area preservation failed")
    return output


def skin_normals(rgb):
    """Trace recessed lines and flush fasteners in the two F-16 paint tones."""
    red = rgb[:, :, 0]
    # Colour gates exclude lettering, white margins and the two-tone boundary.
    # Bottom strip and lower left are engine, wheel and mechanical UV islands.
    skin = Image.fromarray(red)
    low = np.asarray(skin.filter(ImageFilter.MinFilter(5)))
    high = np.asarray(skin.filter(ImageFilter.MaxFilter(5)))
    dark = (low >= 66) & (high <= 157)
    light = (low >= 132) & (high <= 218)
    safe = dark | light
    safe[1540:, :] = False
    safe[1180:, :405] = False
    paint = np.where(dark, 123, 189).astype(np.int16)
    # A centre darker than the local paint and than the flanks of the
    # line is a trough. Broad variants of panel paint carry no slope.
    x = red.astype(np.int16)
    across = np.minimum(np.roll(x, 2, axis=1), np.roll(x, -2, axis=1))
    along = np.minimum(np.roll(x, 2, axis=0), np.roll(x, -2, axis=0))
    relief = np.minimum(paint, np.maximum(across, along))-x
    depth = np.where(safe, np.clip((relief-3)*6, 0, 220), 0).astype(np.uint8)
    size = (rgb.shape[1]*2, rgb.shape[0]*2)
    field = Image.fromarray(depth).resize(size, Image.Resampling.BICUBIC)
    field = np.asarray(field.filter(ImageFilter.GaussianBlur(.54)))
    normal = np.empty((*field.shape, 3), np.uint8)
    src = np.pad(field, 1, mode="edge")
    for y in range(0, len(field), 128):
        t = src[y:y+130].astype(np.float32)
        # z = -depth. DirectX tangent +v points down the stored image.
        dx = (t[1:-1, 2:] - t[1:-1, :-2]) * .0011
        dy = (t[2:, 1:-1] - t[:-2, 1:-1]) * .0011
        scale = 127.5 / np.sqrt(1 + dx*dx + dy*dy)
        normal[y:y+128] = np.rint(np.stack((dx*scale, dy*scale, scale), 2)+127.5)
    return normal


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--install", action="store_true", help="Publish the verified textures in the F-16 FBM")
    args = parser.parse_args()
    # A groove receives opposing inward normals. Check the DirectX green sign
    # and ensure that white painted markings remain flat.
    coupon = np.full((32, 32, 3), (123, 127, 137), dtype=np.uint8)
    coupon[8, 4:28] -= 32
    coupon[16, 4:28] = 255
    coupon[20:30, 16] -= 32
    sample = skin_normals(coupon)
    if not (sample[15, 32, 1] > 128 > sample[18, 32, 1]
            and sample[48, 31, 0] > 128 > sample[48, 34, 0]
            and (sample[32, 32] == [128, 128, 255]).all()):
        raise ValueError("Normal orientation or paint exclusion failed")
    originals()
    STAGE.mkdir(parents=True, exist_ok=True)
    for name in INPUTS:
        with Image.open(SOURCE / name) as src:
            if src.mode != "RGB":
                raise ValueError(f"Unexpected channels in {name}")
            rgb = np.asarray(src)
        output = refine(rgb, name == "nozzle-section.png")
        Image.fromarray(output).save(STAGE / name)
        print(name, rgb.shape, "->", output.shape, "exact mip 1")
        if name == "f16.png":
            Image.fromarray(skin_normals(rgb)).save(STAGE / NORMAL)
    if args.install:
        for name in (*INPUTS, NORMAL):
            target = LIVE / name
            if target.exists() and digest(target) not in (INPUTS.get(name), digest(STAGE / name)):
                raise ValueError(f"Refusing to overwrite unrelated changes in {target}")
        for name in (*INPUTS, NORMAL):
            if not (LIVE / name).exists() or digest(LIVE / name) != digest(STAGE / name):
                shutil.copyfile(STAGE / name, LIVE / name)


if __name__ == "__main__":
    main()
