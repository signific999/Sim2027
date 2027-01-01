"""Check a cooked Swiss survey without loading the simulator or GPU."""
from pathlib import Path
import struct
import sys
import unittest

sys.path[:0]=['tools/terrain','deps/python']
import numpy as np
import swiss_dem as dem


@unittest.skipUnless(dem.DEST.is_file(),'install the Swiss survey')
class Survey(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with dem.DEST.open('rb') as f:
            fields=struct.unpack('<4siiidd',f.read(32))
        cls.fields=fields
        cls.grid=np.memmap(dem.DEST,'<i2','r',offset=32,shape=(dem.H,dem.W))
        cls.outer=np.memmap(dem.DEST,'<i2','r',offset=32+cls.grid.nbytes,
                            shape=(dem.H//5,dem.W//5))

    def test_layout(self):
        self.assertEqual(self.fields,(b'DEM1',dem.W,dem.H,dem.PPD,dem.WEST,dem.NORTH))
        self.assertEqual(dem.DEST.stat().st_size,32+self.grid.nbytes+self.outer.nbytes)
        self.assertGreater(self.grid.min(),0)
        self.assertLess(self.grid.max(),5400*6)

    def test_shoreline(self):
        for x,y,wet,z in ((8.549,47.348,True,404.5),(8.54,47.378,False,420),
                           (8.549,47.46,False,420),(6.45,46.41,True,368),
                           (9.35,47.65,True,394),(8.0053,46.5775,False,3949)):
            j,i=round((dem.NORTH-y)*dem.PPD),round((x-dem.WEST)*dem.PPD)
            value=int(self.grid[j,i])
            self.assertEqual(bool(value&1),wet,(x,y))
            self.assertAlmostEqual(value/6,z,delta=2)
            if wet:
                far=int(self.outer[j//5,i//5])
                self.assertTrue(far&1)
                self.assertAlmostEqual(far/6,z,delta=.5)

    @unittest.skipUnless(dem.tile(8,47).exists(),'requires original GLO-30 files')
    def test_input_grid_joins(self):
        import rasterio
        checked=0
        for x in range(5,11):
            for y in range(45,48):
                with rasterio.open(dem.tile(x,y)) as src:
                    for a,b in ((0,1800),(3599,1800),(1800,0),(1800,3599)):
                        lon,lat=src.xy(a,b)
                        j=round((dem.NORTH-lat)*dem.PPD)
                        i=round((lon-dem.WEST)*dem.PPD)
                        if not (0<=j<dem.H and 0<=i<dem.W):continue
                        height=int(self.grid[j,i])
                        if height&1:continue
                        source=float(src.read(1,window=((a,a+1),(b,b+1)))[0,0])
                        self.assertAlmostEqual(height/6,source,delta=.251)
                        checked+=1
        self.assertGreater(checked,20)


if __name__=='__main__':
    unittest.main()
