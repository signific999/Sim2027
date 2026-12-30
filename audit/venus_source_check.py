"""Compare installed checkpoints with source georeferencing, without cooking files.

Requires build/venus-input from tools/terrain/venus.py and NumPy/Pillow.
"""
from pathlib import Path
from math import radians, floor
import xml.etree.ElementTree as ET

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
RAW = ROOT / "build/venus-input"
DATA = ROOT / "data/orbit"


def interpolate(a, x, y):
    i, j = floor(x), floor(y)
    u, v = x - i, y - j
    return np.array([1-v, v]) @ a[j:j+2, i:i+2] @ np.array([1-u, u])


def check_materials():
    """Check independent metadata extents and samples against packed bytes."""
    material = np.memmap(DATA / "Venus.material", "u1", "r", shape=(4096, 8192, 4))
    Image.MAX_IMAGE_PIXELS = 180_000_000
    for filename, channel, dtype in [("C3-MDIR", 0, "u1"), ("Microwave", 1, "<i2"),
                                     ("Fresnel", 2, "u1")]:
        path = next(RAW.glob(filename + "*.tif"))
        with Image.open(path) as im:
            width, height = im.size
            tags = im.tag_v2
            x, y = tags[33922][3:5]
            dx = tags[33550][0]
            half = np.pi * tags[34736][5]
            col = round((-half-x)/dx)
            row = round((y-half/2)/dx)
            mismatch = max(abs(x+col*dx+half), abs(x+width*dx-half),
                           abs(y-row*dx-half/2), abs(y-height*dx+half/2))/dx
            print(filename, "extent residual in pixels", round(mismatch, 6))
            assert mismatch < .5 and tags[259] == 1
            source = np.memmap(path, dtype, "r", shape=(height, width), offset=tags[273][0])
        for lon, lat in [(6.46, 64.98), (93.4, -6.1), (-56.5, -7.5), (-165.4, .5), (0, 0)]:
            i, j = int((lon+180)/360*8192), int((90-lat)/180*4096)
            if channel == 0:
                a, b = round(i*width/8192), round((i+1)*width/8192)
                c, d = round(j*height/4096), round((j+1)*height/4096)
                pixels = source[c:d, a:b]
                expected = np.where(pixels == 0, 126, pixels).mean()
            else:
                raw = int(source[j+row, i+col])
                if channel == 1:
                    expected = np.clip(((raw if raw > 0 else 8501)-6501)*.064, 0, 255)
                else:
                    expected = raw or 24
            assert abs(float(material[j, i, channel])-expected) <= 1


def main():
    check_materials()
    path = next(RAW.glob("Topography*.tif"))
    with Image.open(path) as image:
        t = image.tag_v2
        width, height = image.size
        west, north = t[33922][3:5]
        dx, dy = t[33550][:2]
        radius = t[34736][5]
        assert t[259] == 1 and np.all(np.diff(t[273]) == width * 2)
        dem = np.memmap(path, "<i2", "r", offset=t[273][0], shape=(height, width))
    cooked = np.memmap(DATA / "Venus.global", "<i2", "r", shape=dem.shape)
    valid = dem != int(t[42113])
    mask = DATA / "Venus.coverage"
    if mask.exists():
        assert np.array_equal(np.packbits(valid, bitorder="little"), np.fromfile(mask, dtype="u1"))
    assert np.array_equal(dem[valid], cooked[valid])
    print("GTDR measured and filled:", valid.sum(), (~valid).sum())

    label = ET.parse(RAW / "mosaic_allstereo.xml")
    def tag(name):
        return float(label.find(".//{*}" + name).text)
    r = tag("semi_major_radius")
    x0, y0 = tag("upperleft_corner_x"), tag("upperleft_corner_y")
    pixel = tag("pixel_resolution_x")
    assert label.find(".//{*}longitude_direction").text == "Positive East"
    shape = tuple(int(e.text) for e in label.findall(".//{*}Axis_Array/{*}elements"))
    raw = np.memmap(RAW / "mosaic_allstereo.img", "<f4", "r", shape=tuple(sorted(shape)))
    print("GTDR radius and stereo radius:", radius, r)
    for name, lon, lat, base, corrected in [
        ("Ovda", 93.4, -6.1, 4018.60, 4078.78),
        ("Maxwell", 6.46, 64.98, 7441.73, 7060.04),
        ("Maat", -165.4, .5, 8195.17, None),
        ("Venera 13", -56.5, -7.5, 362, None),
        ("Orbit center", 0, 0, -308.5, None),
    ]:
        x = (radians(lon)*radius-west)/dx-.5
        y = (north-radians(lat)*radius)/dy-.5
        height_m = interpolate(dem, x, y) + radius-r
        print(name, "source global", round(height_m, 3))
        assert abs(height_m-base) < .1
        if corrected is None:
            continue
        col = (radians(lon)*r-x0)/(2*pixel)-.5
        row = (y0-radians(lat)*r)/(2*pixel)-.5
        i, j = 2*floor(col), 2*floor(row)
        posts = raw[j:j+4, i:i+4].astype(float).reshape(2, 2, 2, 2).mean((1, 3))
        stereo_m = interpolate(posts, col%1, row%1)*tag("scaling_factor")+tag("value_offset")-r
        print(name, "source stereo", round(stereo_m, 3))
        assert abs(stereo_m-corrected) < 1


if __name__ == "__main__":
    main()
