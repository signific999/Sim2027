"""Cook regional radar strips from the USGS Magellan FMAP BigTIFF."""
import argparse
import concurrent.futures
from functools import partial
import hashlib
import math
import struct
from pathlib import Path

import numpy as np

import venus_radar as source

# name, longitude, latitude, material (1 folded, 2 impact, 3 volcanic, 4 rift,
# 5 highland thrust belts, 6 crater floor and broken rim)
sites = [
    ("maxwell", 3.4, 65.15, 5), ("cleopatra", 7, 65.9, 6),
    ("mead", 57.4, 12.5, 2), ("maat", -165.4, .5, 3),
    ("ovda", 93.4, -6.1, 1), ("artemis", 135, -40, 4),
    ("alpha", 11.8, -30, 3), ("venera13", -56.5, -7.5, 3)
]
checksums = {
    "alpha": "99fec84ba9a20d20bde5c0d14c797d9d1c0b49972d9906a0716babf245c08427",
    "artemis": "ac1399f2f8e20f666eb059fea3cf0b7aecad5e208d9d5b2e08673f14d7e2e1e9",
    "cleopatra": "83b14ee12099501a1d0b5db61fb9508ba92677b639ceeb522df8205ec54c0399",
    "maat": "26c4479b0662ac126977da6cafd8c3600f783f24af227418d92cb8fd39140467",

    "maxwell": "317f640559ba9a9010ff6d6cfe0a9fbba892cce80176846c129f570c4cb8a40a",
    "mead": "48006108aeb05110e677deffd5a61b1b8de339fab272c39cbd53ac9e7315a67f",
    "ovda": "ff0d3792bd1413f4ed33159142e80283709f8de38fc9ae8ddaa0f85225750ac8",
    "venera13": "56b9e33990e70ce65ba4469ea0039f323ab003435aae6ba7c74e762db0be57c0",
}
root = Path("build/venus-input/regions")
scale = math.pi*6051000/180/75
cx, cy = 19009775.9367/75, 8871191.6025/75


def radar_fill(pixels, x, y, w, h, download, look, etag, length, north):
    """Use a second radar acquisition only where the primary has gaps."""
    cache = root/look.lower()
    cache.mkdir(parents=True,exist_ok=True)
    path = cache/f"fill-{x}-{y}-{w}-{h}.raw"
    if download and not path.exists():
        fetch = partial(source.fetch, url=source.URL.replace("LeftLook",look+"Look"),
                        etag=etag, cache=cache, length=length)
        tags = {tag: value for tag, _, _, value in struct.iter_unpack("<HHQQ", fetch(0,4096)[24:364])}
        geo = struct.unpack("<9d",fetch(tags[33550],72))
        if geo != (75,75,0,0,0,0,-19009775.9367,north,0) or tags[259]!=1 or tags[278]!=1:
            raise ValueError(f"Unexpected {look}Look geometry")
        # StereoLook starts 732300 metres south of LeftLook.
        top = y-round((8871191.6025-geo[7])/75)
        offsets = struct.unpack(f"<{h}Q", fetch(tags[273]+top*8,h*8))
        def row(i):
            line = pixels[i*w:(i+1)*w]
            if 0 not in line:
                return bytes(w)
            left,right = line.index(0),line.rindex(0)+1
            return bytes(left)+fetch(offsets[i]+x+left,right-left)+bytes(w-right)
        with concurrent.futures.ThreadPoolExecutor(14) as pool:
            fill = b"".join(pool.map(row,range(h)))
        path.write_bytes(fill)
    fill = path.read_bytes()
    if len(fill)!=w*h:
        raise ValueError("Invalid stereo radar fill")
    a = np.frombuffer(pixels,"u1")
    return np.where(a,a,np.frombuffer(fill,"u1")).tobytes()


def cook(download):
    root.mkdir(parents=True, exist_ok=True)
    source.CACHE.mkdir(parents=True, exist_ok=True)
    if download:
        header = source.fetch(0, 4096)
        tags = {tag: value for tag, _, _, value in struct.iter_unpack("<HHQQ", header[24:364])}
        if tags[256] != 506928 or tags[278] != 1 or tags[259] != 1:
            raise ValueError("Unexpected USGS layout")
    entries = []
    for name, lon, lat, kind in sites:
        w, h = (3072 if lat > 60 else 2048), 1024
        if name == "maxwell":
            w, h = 11392, 3328
        x, y = round(cx+lon*scale-w/2), round(cy-lat*scale-h/2)
        path = root/f"{name}-{x}-{y}-{w}-{h}.raw"
        if download and not path.exists():
            offsets = struct.unpack(f"<{h}Q", source.fetch(tags[273]+y*8, h*8))
            with concurrent.futures.ThreadPoolExecutor(14) as pool:
                pixels = b"".join(pool.map(lambda offset: source.fetch(offset+x, w), offsets))
            path.write_bytes(pixels)
        pixels = path.read_bytes()
        if len(pixels) != w*h or (name in checksums and hashlib.sha256(pixels).hexdigest() != checksums[name]):
            raise ValueError(f"Unexpected FMAP data for {name}")
        print(name, round(100*(1-pixels.count(0)/len(pixels)),2), "% valid", flush=True)
        if name == "maxwell":
            pixels = radar_fill(pixels,x,y,w,h,download,"Stereo",
                                '"3d85cbd3b9e191fa7cd112dacff65ec9-5237"',87856944601,8138891.6025)
            if hashlib.sha256(pixels).hexdigest() != "bf5982d358be78e4d40bd252a6d4bb8d2f87d3448da0a473755b66a7bf87c0ea":
                raise ValueError("Unexpected combined Maxwell radar data")
            print("combined Maxwell",round(100*(1-pixels.count(0)/len(pixels)),2),"% valid")
            # Two overlapping strips keep the three-slot texture cache within
            # D3D12 limits, with both halves and Cleopatra resident together.
            for suffix, start in [("W", 0), ("E", 5504)]:
                tile = b"".join(pixels[i:i+5888] for i in range(start,len(pixels),w))
                entries.append((name+suffix,x+start,y,5888,h,kind,tile))
        elif pixels.count(0) < len(pixels)*.9:
            entries.append((name,x,y,w,h,kind,pixels))
    if not source.OUTPUT.exists():
        raise FileNotFoundError("Cook Eastern Ovda first with python tools/terrain/venus_radar.py --fetch")
    entries.append(("eastovda",398000,139400,1024,768,1,source.OUTPUT.read_bytes()))
    target = Path("data/orbit/Venus.regions")
    with target.with_suffix(".tmpregions").open("wb") as f:
        f.write(struct.pack("<4sI", b"REG1",len(entries)))
        for name,x,y,w,h,kind,pixels in entries:
            if len(pixels)!=w*h:
                raise ValueError(name)
            f.write(struct.pack("<16s4d3I",name.encode(),(x-cx)/scale,(cy-y)/scale,
                                w/scale,h/scale,w,h,kind))
            f.write(pixels)
    Path(f.name).replace(target)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--fetch",action="store_true")
    cook(parser.parse_args().fetch)
