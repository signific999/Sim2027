"""Synthetic CPU profile and road audit checks, independent of the Swiss cook."""
from pathlib import Path
import struct
import sys
import tempfile
from types import SimpleNamespace
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'tools/scenery'))
from swiss_road_audit import deck_contact, decks, measure, profile


class RoadAudit(unittest.TestCase):
    def test_raised_support(self):
        heights = np.array([110.,110.])
        deck_contact(np.array([[.5,.5],[2.,2.]]), heights,
                     np.array([[[0,0,120],[2,0,122],[0,2,124]]]))
        np.testing.assert_allclose(heights, [121.5,110.])

    def setUp(self):
        # One metre per post, with 100 m of flat fallback terrain.
        self.s = SimpleNamespace(scale=np.full(2,16384.), origin=np.zeros(2),
                                 corner=np.array([-200.,200.]), spacing=np.array([1.,-1.]),
                                 grid=np.full((400,400),600,np.int16),
                                 pages=np.zeros((10,10),np.uint32), data=np.zeros(2004))
        for y,x in np.ndindex(self.s.pages.shape):
            key = 1+5*(y*10+x)
            self.s.pages[y,x] = key
            dy,dx = np.indices((4,4))
            z = 104+.12*(4*x+dx)+.08*(4*y+dy)
            self.s.data[4*key+4:4*key+20] = z.ravel()
        self.line = [(None, 15., np.array([[5,10],[10,10],[15,10],[20,10]]))]

    def test_slope_and_crossfall(self):
        _, _, _, values, source, valid = measure(self.s, self.line, None)
        np.testing.assert_allclose(values, [[12,8,0]]*3, atol=1e-8)
        self.assertTrue(valid.all() and (source=='spline').all())

    def test_dem_fallback(self):
        self.s.pages[:,3:] = 0
        z, taps = profile(self.s, self.line[0][-1])
        self.assertEqual(taps[0],16)
        self.assertTrue(0<taps[1]<16)
        self.assertEqual(taps[-1],0)
        self.assertEqual(z[-1],100)

    def test_deck_exclusion(self):
        with tempfile.TemporaryDirectory(dir='.') as tmp:
            path = Path(tmp)/'roadside.bin'
            header = struct.pack('<4sIIIiiI', b'RDS1',0,0,1,0,0,1)
            face = np.array([[11,9,110,20],[12,9,110,20],[11,11,110,20]],'<f4')
            path.write_bytes(header+face.tobytes())
            *_, valid = measure(self.s,self.line,decks(path))
            self.assertEqual(valid.tolist(),[True,False,True])
            path.write_bytes(header)
            with self.assertRaises(ValueError):
                decks(path)


if __name__=='__main__':
    unittest.main()
