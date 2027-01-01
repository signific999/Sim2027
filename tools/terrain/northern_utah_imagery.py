"""Build optional ET01 aerial insets from USGS NAIP Plus and local TXY2 bounds.

Run from the repository root after generating the airport ground maps.
Use --fields KBMC KSPK 42U KTVY KENV to refresh only the second group.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import io
import json
import math
import struct
import sys

import numpy as np
from PIL import Image
import requests

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "planetary"))
from earth_package import cook

SERVICE = "https://imagery.nationalmap.gov/arcgis/rest/services/USGSNAIPPlus/ImageServer/exportImage"
ROOT = Path("PlanetaryContent/Earth/Regions/NorthernUtah")
STAGING = Path("build")
FIELDS = ("KOGD", "KLGU", "KBTF", "KSVR", "KHCR", "KBMC", "KSPK", "42U", "KTVY", "KENV")
# Centre the broader mosaics on the published airport reference points so
# apron edits do not shift them. WGS84 degrees N/E from AirNav location
# tables at https://www.airnav.com/airport/<identifier>.
APPROACH_CENTRES = {
    "KBMC": (41.5543056, -112.0622500),
    "42U": (41.1486756, -111.7671486),
    "KENV": (40.7187253, -114.0286736),
}
APPROACHES = {"KOGD", "KLGU", *APPROACH_CENTRES}


def frame(code, approach):
    if approach and code in APPROACH_CENTRES:
        lat, lon = APPROACH_CENTRES[code]
        angle = math.radians(lat)
        q = math.sqrt(1 - .00669438 * math.sin(angle)**2)
        east_scale = math.radians(6378137) * math.cos(angle) / q
        north_scale = math.radians(6335439.327) / q**3
        return 0, 0, lon, lat, east_scale, north_scale
    with (Path("airports") / code / "Ground.bin").open("rb") as stream:
        tag, _, w, h, west, north, east_scale, north_scale = struct.unpack("<4sIII2d2f", stream.read(40))
    if (tag != b"TXY2" or not (w and h and east_scale > 0 and north_scale > 0)
            or not all(map(math.isfinite, (west, north, east_scale, north_scale)))):
        raise ValueError("Expected north-up local map")
    return w, h, west, north, east_scale, north_scale


def layout(code, approach):
    w, h, west, north, east_scale, north_scale = frame(code, approach)
    # Leave at least 128 metres around the field for the blend to global colour.
    width, height = [((v+256+511)//512)*512 for v in (w,h)]
    step = 6 if approach else 1
    if approach:
        width = height = 2560
    if max(width,height)>4000:
        raise ValueError("Inset exceeds USGS request limit")
    west -= (step*width-w)/2/east_scale
    north += (step*height-h)/2/north_scale
    east, south = west+step*width/east_scale, north-step*height/north_scale
    if not (-180 <= west < east <= 180 and -90 <= south < north <= 90):
        raise ValueError("Invalid geographic extent")
    return width, height, (west, north, east, south)


def download(width, height, west, north, east, south):
    params = dict(bbox=f"{west},{south},{east},{north}", bboxSR=4326, imageSR=4326,
                  size=f"{width},{height}", adjustAspectRatio="false", format="jpg",
                  compressionQuality=95, interpolation="RSP_BilinearInterpolation", f="image")
    response = requests.get(SERVICE, params=params, timeout=(15, 150))
    response.raise_for_status()
    if not response.headers.get("Content-Type","").startswith("image/"):
        raise ValueError(response.text[:300])
    image = Image.open(io.BytesIO(response.content)).convert("RGB")
    if image.size != (width,height) or max(hi-lo for lo,hi in image.getextrema())<32:
        raise ValueError("Missing or incomplete imagery")
    return image, response.url


def build(code, approach=False, split=False):
    width, height, (west, north, east, south) = layout(code, approach)
    name = code.lower() + ("-approach" if approach else "")
    if not split:
        try:
            image, url = download(width, height, west, north, east, south)
        except requests.HTTPError as err:
            if err.response.status_code not in (502, 503, 504):
                raise
            split = True
        except requests.Timeout:
            split = True
    if split:
        # Some USGS exports hit gateway timeouts. Subdivide on exact pixel
        # edges and apply the alpha falloff only to the assembled image.
        image = Image.new("RGB", (width, height))
        url = []
        cols = 4 if width > 2560 else 2
        rows = 4 if height > 2560 else 2
        dx, dy = (east-west)/cols, (north-south)/rows
        for j in range(rows):
            for i in range(cols):
                tile, link = download(width//cols, height//rows, west+i*dx, north-j*dy,
                                      west+(i+1)*dx, north-(j+1)*dy)
                image.paste(tile, (i*width//cols, j*height//rows))
                url.append(link)
    y,x = np.ogrid[:height,:width]
    distance = np.minimum(np.minimum(x,width-1-x),np.minimum(y,height-1-y))
    image.putalpha(Image.fromarray(np.minimum(255,distance*2).astype("uint8")))
    STAGING.mkdir(exist_ok=True)
    source = STAGING / f"USGS-NAIPPlus-{name.upper()}.png"
    image.save(source)
    dest = ROOT / (name+".etile")
    cook(source,dest,[west,north,east,south],5 if approach else 10)
    meta = dest.with_suffix(".json")
    data = json.loads(meta.read_text())
    data.update(request=url, attribution="USGS, USDA, The National Map: Orthoimagery")
    meta.write_text(json.dumps(data,indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--split", action="store_true", help="Request smaller sections to avoid gateway timeouts")
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--approaches-only", action="store_true")
    selection.add_argument("--insets-only", action="store_true")
    parser.add_argument("--fields", nargs="+", type=str.upper, choices=FIELDS,
                        help="Only refresh the named fields (default: all)")
    args = parser.parse_args()
    fields = dict.fromkeys(args.fields or FIELDS)
    jobs = [(code, False) for code in fields if not args.approaches_only]
    if not args.insets_only:
        jobs.extend((code, True) for code in fields if code in APPROACHES)
    if not jobs:
        parser.error("No approach imagery is defined for these airports")
    with ThreadPoolExecutor(max_workers=3) as pool:
        pending = [pool.submit(build, code, approach, args.split) for code, approach in jobs]
        for task in pending:
            task.result()
