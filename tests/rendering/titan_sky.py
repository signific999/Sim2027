"""Check the default daytime foot views after Sim2027.exe --titan-test."""

from pathlib import Path
from statistics import median
import sys


def check(path):
    # At the fixed -0.12 rad pitch, both strips are above the local relief.
    # Compare green to avoid saturation around the orange solar aureole.
    rgba = path.read_bytes()
    stride = 1440 * 4
    if len(rgba) != stride * 900:
        raise ValueError(f"{path}: expected a 1440x900 RGBA capture")
    upper = rgba[12 * stride : 52 * stride]
    lower = rgba[160 * stride : 200 * stride]
    red, green, blue = (median(upper[c::4]) for c in range(3))
    fall = green - median(lower[1::4])
    clipped = upper[0::4].count(255) * 4 / len(upper)
    print(f"{path}: upper RGB {red:g}/{green:g}/{blue:g}, "
          f"green fall {fall:g}, red clipping {clipped:.2%}")
    return red > green > blue and fall > 2 and clipped < .05


if __name__ == "__main__":
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("build")
    if not all([check(root / f"titan-{i}.rgba") for i in range(3)]):
        sys.exit("Expected an amber dome darkening toward the horizon with limited clipping")
