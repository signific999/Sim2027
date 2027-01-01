"""Extract CC0 Poly Haven foliage cutouts for the 4 × 2 Sim2027 foliage atlas.

Run at the repository root with Python 3 and Pillow. The optional --fetch
downloads the pinned material inputs into the cache. No network at runtime.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from urllib.request import Request, urlopen

from PIL import Image, ImageDraw, ImageFilter


SOURCE = {
    "fern_02": (
        "f8f504bce117647f1df386cd7bc99a79c664bb49f82d1dd6412c83a700c48e94",
        "ea3c64284c7ebdeedf484d2d816eae92825ec526140c3bb83859ddc7a64001f9"),
    "periwinkle_plant": (
        "57a211cafe1898a48a13bcbf509e19d3a690466554eeab9df98a2f16a9bbb70a",
        "e1dc2746b641606ae2772667c719e2b593b548759a51d86ce093322c22e903de"),
    "nettle_plant": (
        "bd67027f682398bdf91c59d72194fa40b63d886e943977b63f3a56383e57fec1",
        "61d98e886a20e401f7eb6e2d64e8513b2409e54feb41e83ecbf3b10aaa035810"),
    "grass_medium_01": (
        "420dfd0fe7392244360b6f9ae1ada8893512941f73091d94718c8409e8658106",
        "711a8e49af758d6a6ce1f610db858899a27be19da6d1866bd35c13bc7b8ffeff"),
}


def material(path, url, digest, fetch):
    if fetch and not path.exists():
        with urlopen(Request(url, headers={"User-Agent": "Sim2027 offline plant cook"}), timeout=60) as reply:
            data = reply.read(64 * 1024 * 1024)
        if sha256(data).hexdigest() != digest:
            raise ValueError(f"Unexpected input at {url}")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    if sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected material {path}")


def maps(asset, cache, fetch):
    images = []
    mask = "opacity" if asset == "periwinkle_plant" else "alpha"
    for kind, digest in zip(("diff", mask), SOURCE[asset]):
        filename = f"{asset}_{kind}_1k.png"
        path = cache / filename
        url = f"https://dl.polyhaven.org/file/ph-assets/Models/png/1k/{asset}/{filename}"
        material(path, url, digest, fetch)
        images.append(Image.open(path).convert("RGB" if kind == "diff" else "L"))
    return images


def cutout(pair, point, angle, region=None):
    rgb, alpha = pair
    # Select only the requested connected island of the shared UV sheet.
    mask = alpha.point(lambda p: 255 if p > 128 else 0)
    if region:
        clipped = Image.new("L", mask.size)
        clipped.paste(mask.crop(region), region)
        mask = clipped
    if mask.getpixel(point) != 255:
        raise ValueError(f"No cutout at {point}")
    ImageDraw.floodfill(mask, point, 128)
    mask = mask.point(lambda p: 255 if p == 128 else 0)
    image = rgb.convert("RGBA")
    image.putalpha(mask)
    image = image.crop(mask.getbbox()).rotate(angle, Image.Resampling.BICUBIC, expand=True)
    image = image.crop(image.getbbox()).resize((246, 250), Image.Resampling.LANCZOS)
    tile = Image.new("RGBA", (256, 256))
    tile.paste(image, (5, 4))
    # Dilate the colour only. Preserve transparent margins for bilinear sampling.
    alpha = tile.getchannel("A")
    rim = tile.convert("RGB").filter(ImageFilter.MaxFilter(3))
    rim.paste(tile.convert("RGB"), mask=alpha.point(lambda p: 255 if p else 0))
    rim.putalpha(alpha)
    coverage = sum(alpha.histogram()[65:]) / (256 * 256)
    if not .05 < coverage < .9:
        raise ValueError(f"Invalid cutout at {point}")
    return rim


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=Path("build/plant-maps"))
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--tree-inputs", action="store_true",
                        help="Verify the optional scanned tree inputs, fetching if --fetch is set")
    parser.add_argument("--output", type=Path, default=Path("scenarios/undergrowth.rgba"))
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    if args.tree_inputs:
        manifest = Path(__file__).with_name("island_tree_01.json")
        for name, asset in json.loads(manifest.read_bytes()).items():
            path = args.cache / name
            if not path.resolve().is_relative_to(args.cache.resolve()):
                raise ValueError(f"Invalid cache path {path}")
            material(path, asset["url"], asset["sha256"], args.fetch)
    atlas = {asset: maps(asset, args.cache, args.fetch) for asset in SOURCE}
    tiles = [
        cutout(atlas["fern_02"], (180, 500), 1),
        cutout(atlas["periwinkle_plant"], (220, 560), 13),
        cutout(atlas["grass_medium_01"], (360, 880), 0, (199,759,508,905)),
        cutout(atlas["nettle_plant"], (500, 755), 4, (372,640,604,888)),
        cutout(atlas["periwinkle_plant"], (730, 915), 62),
    ]
    args.output.write_bytes(b"".join(tile.tobytes() for tile in tiles))
    tree = args.cache / "broadleaf.png"
    if tree.is_file():
        photo = Image.open(tree).convert("RGBA")
        photo = photo.crop(photo.getbbox()).resize((248, 254), Image.Resampling.LANCZOS)
        tile = Image.new("RGBA", (256, 256))
        tile.paste(photo, (4, 2))
        args.output.with_name("broadleaf.rgba").write_bytes(tile.tobytes())


if __name__ == "__main__":
    main()
