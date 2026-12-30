"""Extract a 76.8 by 57.6 km FMAP left-look chip in eastern Ovda.

Uses bounded range reads of the public USGS BigTIFF. No global TIFF download.
Run from the repo root with --fetch to cache, then offline to recook.
"""
import argparse
import concurrent.futures
import hashlib
import struct
import time
import urllib.request
from pathlib import Path

import numpy as np

URL = ("https://asc-pds-services.s3.us-west-2.amazonaws.com/mosaic/"
       "Venus_Magellan_LeftLook_mosaic_global_75m.tif")
CACHE = Path("build/venus-input/east-ovda")
OUTPUT = Path("data/orbit/Venus.ovda")
WIDTH, HEIGHT = 1024, 768
# Image offsets in original equirectangular 75 m pixels, positive-east.
LEFT, TOP = 398000, 139400
ETAG = '"f242b14ace35ace3f9c81422c9c1a2ee-6979"'


def fetch(start, n, *, url=URL, etag=ETAG, cache=CACHE, length=117077703715):
    end = start + n - 1
    path = cache / f"{start}-{n}.bin"
    if path.exists() and path.stat().st_size == n:
        return path.read_bytes()
    request = urllib.request.Request(url, headers={"Range": f"bytes={start}-{end}", "If-Match": etag})
    for attempt in range(4):
        try:
            with urllib.request.urlopen(request, timeout=20) as response:
                if response.status != 206 or response.headers["Content-Range"] != f"bytes {start}-{end}/{length}":
                    raise ValueError("Unexpected range. Refusing a whole-mosaic download.")
                data = response.read(n+1)
                if len(data) != n:
                    raise OSError("Short FMAP row")
            path.write_bytes(data)
            return data
        except OSError:
            if attempt == 3:
                raise
            time.sleep(2**attempt)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fetch", action="store_true")
    args = parser.parse_args()
    chip = CACHE / "fmap.raw"
    if args.fetch:
        CACHE.mkdir(parents=True, exist_ok=True)
        header = fetch(0, 4096)
        tags = {tag: value for tag, _, _, value in struct.iter_unpack("<HHQQ", header[24:364])}
        assert header[:4] == b"II+\0" and tags[256] == 506928 and tags[257] == 230948
        assert tags[258] == 8 and tags[259] == 1 and tags[278] == 1
        geo = fetch(tags[33550], 72)
        assert struct.unpack("<9d", geo) == (75,75,0,0,0,0,-19009775.9367,8871191.6025,0)
        offsets = struct.unpack(f"<{HEIGHT}Q", fetch(tags[273]+TOP*8, HEIGHT*8))
        with concurrent.futures.ThreadPoolExecutor(max_workers=5) as pool:
            pixels = b"".join(pool.map(lambda offset: fetch(offset+LEFT, WIDTH), offsets))
        chip.write_bytes(pixels)
    pixels = chip.read_bytes()
    if len(pixels) != WIDTH*HEIGHT:
        raise ValueError("Wrong FMAP chip size")
    if hashlib.sha256(pixels).hexdigest() != "4b233a585794d67be68311a5b24a4476e75215fbd113fe12c6a986b19aa9cb08":
        raise ValueError("Unexpected USGS FMAP region checksum")
    a = np.frombuffer(pixels, np.uint8)
    if np.count_nonzero(a) < .5*a.size:
        raise ValueError("Not enough valid FMAP coverage")
    print(hashlib.sha256(pixels).hexdigest(), "valid", np.count_nonzero(a), "quantiles",
          np.percentile(a, [1, 25, 50, 75, 99]))
    temp = OUTPUT.with_suffix(".ovda.tmp")
    temp.write_bytes(pixels)
    temp.replace(OUTPUT)


if __name__ == "__main__":
    main()
