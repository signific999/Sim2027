"""Check the supplemental RDS1 fixture format and graded shoulder placement."""
from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import sys
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/scenery"))
import utah_roadside_regions as fixtures


def read_blocks(path):
    with path.open("rb") as stream:
        tag, cuts, walks, count = struct.unpack("<4sIII",stream.read(16))
        if (tag,cuts,walks)!=(b"RDS1",0,0):
            raise ValueError("Bad fixture header")
        for _ in range(count):
            i,j,n=struct.unpack("<iiI",stream.read(12))
            yield (i,j), np.frombuffer(stream.read(n*48),"<f4").reshape(n,12)
        if stream.read(1):
            raise ValueError("Unexpected fixture data")


class RoadsideTests(unittest.TestCase):
    def test_signed_lattice_height_and_offset(self):
        # A synthetic ramp in a negative x cell exercises floor division,
        # the cell's last grade page, and both interpolation diagonals.
        with TemporaryDirectory() as tmp:
            root=Path(tmp)
            (root/"index.txt").write_text("-1 0\n")
            (root/"-1_0").mkdir()
            d=np.zeros(fixtures.SIDE**2,"<u4")
            d[511]=1
            record=np.zeros(32,"<f4")
            record[4]=1
            record[8:24]=np.arange(16)+1300
            record[24:32]=[-15,10,10,0,4,0,0,0]
            with (root/"-1_0/roads.bin").open("wb") as out:
                d.tofile(out)
                record.tofile(out)
            ground=fixtures.Ground(root)
            for u,v in [(.1,.6),(.8,.7)]:
                p=np.array([-4+u,v])*fixtures.TILE/4
                self.assertAlmostEqual(ground.height(p),1300+u+4*v)
            self.assertIsNone(ground.height(np.array([-1,1])))
            self.assertAlmostEqual(ground.edge(np.array([-10,15])),1)
            self.assertLess(ground.edge(np.array([-10,10])),0)
            ground.maps.clear()  # release the Windows mapping before cleanup

    @unittest.skipUnless((fixtures.OUT/"index.txt").is_file(),"Utah extension absent")
    def test_installed_fixtures(self):
        ground=fixtures.Ground(fixtures.OUT)
        for x,y in ground.maps:
            path=fixtures.OUT/f"{x}_{y}"/"fixtures.bin"
            if not path.is_file():
                continue
            for key,tris in read_blocks(path):
                with self.subTest(file=path,block=key):
                    self.assertTrue(np.isfinite(tris).all())
                    self.assertTrue(np.isin(tris[:,3],[21,22,25]).all())
                    self.assertTrue(np.array_equal(tris[:,11],np.tile([0,1],len(tris)//2)))
                    signs=np.flatnonzero(tris[:,3]==25)
                    if signs.size:
                        self.assertFalse((tris[signs[0]:,3]==22).any())
                    for row in tris[::2]:
                        a,b=row[:3],row[4:7]
                        if row[3]==22:
                            self.assertLess(np.abs(a[:2]-b[:2]).sum(),12)
                            points=((a[:2],a[2]),(b[:2],b[2]))
                            bottom=.51
                        elif row[3]==25:
                            self.assertTrue(15<=row[7]<=85)
                            points=(((a[:2]+b[:2])*.5,a[2]),)
                            bottom=1.66
                        else:
                            continue
                        for point,expected in points:
                            self.assertGreater(ground.edge(point),.5)
                            height=ground.height(point)
                            self.assertIsNotNone(height)
                            self.assertAlmostEqual(float(expected)-bottom,height,delta=.025)


if __name__=="__main__":
    unittest.main()
