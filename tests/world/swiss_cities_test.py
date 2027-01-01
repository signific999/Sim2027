"""Small synthetic Swiss road cook checks, independent of regional assets."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, 'tools/scenery')
import swiss_cities as cook
from swiss_cities import np


class SwissRoadTests(unittest.TestCase):
    def test_approach_selection(self):
        # OSM may reverse a way without changing its endpoints.
        ways=[('residential',False,'','','','asphalt',0,[(2,170,100),(1,100,100)])]
        args=(ways,np.zeros(2),np.ones(2),np.full(2,300*4096))
        control=dict(abutment=1,junction=2,half_width_m=3.7,landing_m=8)
        self.assertEqual(list(cook.bridge_approaches(*args,[])),[])
        path,*_=next(cook.bridge_approaches(*args,[control]))
        np.testing.assert_array_equal(path,[[100,100],[170,100]])
        for controls in ([control,control],[dict(control,landing_m=-1)]):
            with self.assertRaises(ValueError):
                list(cook.bridge_approaches(*args,controls))

    def test_bridge_vertical_curves_and_shoulders(self):
        size=np.array([14,14])
        pages=1+5*np.arange(size.prod(),dtype='<u4').reshape(tuple(size))
        raw=np.zeros(4+20*size.prod(),dtype='<f4')
        y,x=np.mgrid[:56,:56]
        offsets=pages[y//4,x//4]*4+4+x%4+4*(y%4)
        raw[offsets]=np.where(x<=22,100,110)
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'roads.bin'
            with path.open('wb') as f:
                pages.tofile(f)
                raw.tofile(f)
            cook.fit_approach(path,size,np.array([5.,5.]),
                              lambda p:np.full(len(p),105.),np.array([[100,100],[170,100]]),3.7,8.)
            output=np.fromfile(path,'<f4')[size.prod():][offsets]
        z=output[20,20:35]
        self.assertEqual(z[0],100)
        self.assertEqual(z[-1],105)
        self.assertLessEqual(np.max(abs(np.diff(z)))/5,.12)
        self.assertLess(z[-1]-z[-2],z[8]-z[7])
        np.testing.assert_array_equal(output[19,20:35],z)
        self.assertTrue(z[8]<output[23,28]<output[24,28]==110)

    def test_clip_without_joining_outside_bend(self):
        pts = [(1,0,90),(2,160,90),(3,160,130),(4,0,130)]
        ways = [('primary',False,'','','2','asphalt',0,pts)]
        parts = list(cook.interior_lines(ways,np.zeros(2),np.ones(2),np.full(2,200*4096)))
        self.assertEqual(len(parts),2)
        np.testing.assert_allclose(parts[0][0], [[60,90],[140,90]])
        np.testing.assert_allclose(parts[1][0], [[140,130],[60,130]])

    def test_jump_between_pages(self):
        raw = np.zeros(46,dtype='<f4')
        raw.view('<u4')[:2] = [1,6]
        raw[10:26],raw[30:46] = 100,110
        raw[10] = 0
        tree = cook.cKDTree([[x,1] for x in range(8)])
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/'roads.bin'
            raw.tofile(path)
            cook.limit_posts(path,(2,1),np.ones(2),tree,np.ones(8))
            result = np.fromfile(path,'<f4')
            self.assertEqual(result[10],0)
            self.assertLess(abs(result[17]-result[34]),.15)
            self.assertTrue(104 < result[17] < 106)


if __name__ == '__main__':
    unittest.main()
