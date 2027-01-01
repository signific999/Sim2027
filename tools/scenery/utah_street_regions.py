"""Build optional visual street and simulated lamp files for Utah road cells.

Run after utah_road_regions.py from the simulator root. The indexed drivable
cells define the coverage. Street paint uses 64 m pages and 1/8 m endpoints.
Lamp records use 0.3125 m units, with a biased 0.625 m elevation packed in
the high 12 bits of the first word. Both share the local cell's southwest origin
and the scale of the Utah road atlas. Neither changes elevation or contact.
"""
import argparse
import gzip
import json
import math
from pathlib import Path

import numpy as np
import street_pages
import streetlights
from utah_road_regions import ORIGIN, SCALE, SIDE, SOURCE, OUT, Elevation
from utah_roadside_regions import Ground

WEST, SOUTH = map(float, ORIGIN)
EAST_M, NORTH_M = map(float, SCALE)
STEP = SIDE / 4096
LEGACY = 2816 / 4096


def cells(index):
    result = set()
    for line in index.read_text(encoding="utf-8").splitlines():
        line = line.partition("#")[0].strip()
        if not line:
            continue
        i, j = map(int, line.split())
        if 0 <= i and 0 <= j and (max(i,j)+1)*STEP <= LEGACY:
            continue
        result.add((i,j))
    return result


def ways_by_cell(source, keys):
    """Keep crossing ways even when neither endpoint falls inside a cell."""
    grouped = {key: [] for key in keys}
    # The largest stroke has 11.75 m half-width and a 5 m shoulder.
    pad_x, pad_y = 18/EAST_M, 18/NORTH_M
    with gzip.open(source, "rt", encoding="utf-8") as file:
        for line in file:
            way = json.loads(line)
            kind, _, _, _, _, surface, layer, pts = way
            if (kind in ("service", "road") or layer not in ("", "0") or
                    surface in ("dirt", "gravel", "unpaved", "compacted", "ground", "sand", "grass")):
                continue
            _, xs, ys = zip(*pts)
            i0 = math.floor((min(xs)-WEST-pad_x)/STEP)
            i1 = math.floor((max(xs)-WEST+pad_x)/STEP)
            j0 = math.floor((min(ys)-SOUTH-pad_y)/STEP)
            j1 = math.floor((max(ys)-SOUTH+pad_y)/STEP)
            for i in range(i0,i1+1):
                for j in range(j0,j1+1):
                    if (i,j) in grouped:
                        grouped[i,j].append(way)
    return grouped


class LampTerrain(Elevation):
    def __init__(self,root):
        super().__init__()
        self.ground = Ground(root)
        cells = np.fromfile("data/reservoirs.bin", "<u4").reshape(-1,3)
        self.reservoirs = np.zeros(6144*5120, "<u2")
        self.reservoirs[cells[:,0]] = cells[:,1] & 65535

    def encode(self, key, records):
        if not records:
            return []
        packed = np.asarray(records, dtype="<u4")
        uv = np.column_stack((packed[:,0], packed[:,1] & 0xffffff))
        if (uv >= 65536).any():
            raise ValueError("Lamp outside 16-bit regional coordinates")
        points = (uv+.5)*.3125 + np.asarray(key)*STEP*SCALE
        h = self.sample(points)
        # A graded climb or causeway can diverge significantly from the
        # coarse DEM. Use exactly the same triangle as the rail supports.
        for i,point in enumerate(points):
            grade = self.ground.height(point)
            if grade is not None:
                h[i] = grade
        wet = self.sample(points,water=True)
        lon,lat = (points/SCALE+ORIGIN).T
        local = (lon > -112.45)&(lon < -111.3)&(lat > 40.09)&(lat < 40.96)
        x = ((lon[local]+112.5)*6144/1.25).astype(int)
        y = ((41-lat[local])*5120/.95).astype(int)
        reservoir = self.reservoirs[y*6144+x]/8.
        wet[local] |= (reservoir>0)&(h[local]<reservoir+1)
        wet |= local&(lat<40.4)&(lon>-111.94)&(lon< -111.64)&(h<1367.09)
        # Quantize with the same positive half-up convention as std::round.
        z = np.clip(np.floor(h*1.6+.5)+32,1,4095).astype("<u4")
        packed[:,0] |= z << 20
        return packed[(h<=2530)&~wet]


def cook(key, ways, output, terrain):
    i, j = key
    name = f"{i}_{j}"
    west, south = WEST + i*STEP, SOUTH + j*STEP

    def covered(x,y):
        return 0 <= i*STEP+x/EAST_M < LEGACY and 0 <= j*STEP+y/NORTH_M < LEGACY

    options = dict(output=output, prefiltered=True, exclude=covered)
    street_pages.cook((SIDE,SIDE,west,south,EAST_M,NORTH_M,name), ways, **options)
    streetlights.cook((name,west,south,EAST_M,NORTH_M,SIDE,SIDE), ways,
                      encode=lambda records: terrain.encode(key,records), **options)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=OUT)
    parser.add_argument("--index", type=Path, help="Defaults to index.txt in the output folder")
    parser.add_argument("--source", type=Path, default=SOURCE)
    args = parser.parse_args()
    index = args.index or args.output/"index.txt"
    keys = cells(index)
    grouped = ways_by_cell(args.source, keys)
    terrain = LampTerrain(index.parent)
    for key in sorted(keys):
        cook(key, grouped.pop(key), args.output, terrain)


if __name__ == "__main__":
    main()
