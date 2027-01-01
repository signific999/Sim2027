"""Exercise visual road and simulated lamp files using the native packed units."""
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import gzip
import json
import struct
import sys
import unittest
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/scenery"))
import utah_street_regions as streets


class Flat(streets.LampTerrain):
    def __init__(self):
        self.ground = SimpleNamespace(height=lambda p: None)
        # Our synthetic roads are inside the regional reservoir bounds.
        self.reservoirs = np.broadcast_to(0,6144*5120)

    def sample(self, points, water=False):
        return np.full(len(points), False if water else 1660.)


def route(x, y, points, start=1):
    nodes = [[start+k, streets.WEST+x*streets.STEP+u/streets.EAST_M,
              streets.SOUTH+y*streets.STEP+v/streets.NORTH_M] for k,(u,v) in enumerate(points)]
    return ["residential",False,"","","","asphalt","0",nodes]


def page(data, x, y):
    # Same two-level address lookup as shaders/terrain/roads.hlsli.
    k, j = int(x//64), int(y//64)
    block = struct.unpack_from("<I", data, ((j//8)*256+k//8)*8)[0]
    if not block:
        return 0
    return struct.unpack_from("<I", data, block*8+((j%8)*8+k%8)*4)[0]


class UtahStreets(unittest.TestCase):
    def test_cell_selection(self):
        with TemporaryDirectory() as tmp:
            index = Path(tmp)/"index.txt"
            index.write_text("0 0\n4 4\n5 4\n-1 2\n4 5\n")
            self.assertEqual(streets.cells(index), {(5,4),(-1,2),(4,5)})

    def test_segment_crossing_cell_without_interior_node(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            graph = root/"ways.gz"
            width = streets.STEP*streets.EAST_M
            with gzip.open(graph,"wt") as f:
                f.write(json.dumps(route(6,2,[(-50,320),(width+50,320)]))+"\n")
            grouped = streets.ways_by_cell(graph,{(6,2),(7,2)})
            for key,ways in grouped.items():
                streets.cook(key,ways,root,Flat())
            data = (root/"6_2/street-pages.bin").read_bytes()
            adjacent = (root/"7_2/street-pages.bin").read_bytes()
            for x in (1,width/2,width-1):
                self.assertGreater(page(data,x,320)>>24, 0)
            self.assertGreater(page(adjacent,1,320)>>24, 0)

    def test_partial_legacy_overlap_and_lamp_centres(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            boundary = streets.STEP*streets.EAST_M/2
            ways = [route(5,2,[(boundary+x,j*50+100) for x in range(-375,400,25)],100*j)
                    for j in range(8)]
            streets.cook((5,2),ways,root,Flat())
            data = (root/"5_2/street-pages.bin").read_bytes()
            self.assertEqual(page(data,boundary-250,150),0)
            self.assertGreater(page(data,boundary+250,150)>>24,0)
            lamps = (root/"5_2/streetlights.bin").read_bytes()
            self.assertGreater(len(lamps),0)
            for u,v in struct.iter_unpack("<II",lamps):
                self.assertEqual(u>>20,2688)
                self.assertGreaterEqual(((u&65535)+.5)/3.2,boundary)
                self.assertLess(v>>26,16)
            streets.cook((5,2),ways,root,Flat())
            self.assertEqual(data,(root/"5_2/street-pages.bin").read_bytes())
            self.assertEqual(lamps,(root/"5_2/streetlights.bin").read_bytes())

    def test_no_coverage(self):
        with TemporaryDirectory() as tmp:
            streets.cook((-6,4),[],Path(tmp),Flat())
            self.assertFalse(list(Path(tmp).rglob("*.bin")))

    def test_wet_and_high_lamps_omitted(self):
        terrain = Flat()
        terrain.sample = lambda points, water=False: (
            np.array([False, True, False]) if water else np.array([2530.,1700.,2530.5]))
        values = terrain.encode((6,7),[(3,1),(8,2),(10,4)])
        self.assertEqual(values.tolist(), [[3|(4080<<20),1]])

    def test_packed_grade_precedes_dem(self):
        terrain = Flat()
        terrain.ground.height = lambda p: 1500.
        self.assertEqual(terrain.encode((6,7), [(3,1)]).tolist(), [[3|(2432<<20),1]])

    @unittest.skipUnless((streets.OUT/"index.txt").is_file(),"Utah extension absent")
    def test_installed_lamp_alignment(self):
        ground = streets.Ground(streets.OUT)
        for key in ground.maps:
            path = streets.OUT/f"{key[0]}_{key[1]}"/"streetlights.bin"
            if not path.is_file():
                continue
            with self.subTest(file=path):
                packed = np.fromfile(path,"<u4").reshape(-1,2)
                uv = np.column_stack((packed[:,0]&0xfffff,packed[:,1]&0xffffff))
                self.assertTrue((uv < streets.SCALE*streets.STEP*3.2).all())
                self.assertTrue((packed[:,1]>>30==0).all())
                z = ((packed[:,0]>>20).astype(int)-32)/1.6
                points = (uv+.5)*.3125 + np.asarray(key)*streets.STEP*streets.SCALE
                for point,height in zip(points,z):
                    grade = ground.height(point)
                    if grade is not None:
                        self.assertLessEqual(abs(height-grade),.3125)


if __name__ == "__main__":
    unittest.main()
