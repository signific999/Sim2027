"""Small atlas and network tests without a Swiss scenery installation."""
from pathlib import Path
from types import SimpleNamespace
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools/scenery'))
from swiss_local_grades import grade_rows, fit, write_pack, np, regressions


def lattice():
    cell=np.array([4.5,6.75])
    x,y=np.meshgrid(np.arange(20),np.arange(8))
    samples=np.c_[np.arange(2.,17.,.5),np.full(30,3.3)]
    cols=np.floor(samples).astype(int)@[1,20]
    cols=cols[:,None]+np.arange(16)%4-1+(np.arange(16)//4-1)*20
    xy=samples*cell
    tangent=np.tile([1.,0.],(len(xy),1))
    return x.ravel()*cell[0],y.ravel()*cell[1],(xy,tangent,cell,cols)


class TestLocalGrade(unittest.TestCase):
    def test_cubic_derivatives_and_turns(self):
        x,y,params=lattice()
        xy,tangent,cell,cols=params
        tangent[::2]=[.6,.8]
        longitudinal,lateral=grade_rows(*params,len(x))
        z=422+.1*x+.03*y
        np.testing.assert_allclose(longitudinal@z,tangent@[.1,.03],atol=1e-10)
        np.testing.assert_allclose(lateral@z,tangent@[-.03,.1],atol=1e-10)

    def test_fit_preserves_anchors_and_limits_displacement(self):
        x,y,params=lattice()
        z=420+3*(x>40)+.18*y
        free=(x>12)&(x<70)
        pair=np.arange(1,len(params[0]))
        adjusted=fit(z,*params,pair,free)
        np.testing.assert_equal(adjusted[~free],z[~free])
        self.assertLessEqual(abs(adjusted-z).max(),6.)
        longitudinal,lateral=grade_rows(*params,len(x))
        self.assertLess(abs(longitudinal@adjusted).max(),.15)
        self.assertLess(abs(lateral@adjusted)[8:-8].max(),.08)
        np.testing.assert_equal(fit(z,*params,pair,np.zeros_like(free)),z)

    def test_height_pages_preserve_segments_and_zero_posts(self):
        s=SimpleNamespace(city='fixture',pages=np.array([[1,0]],dtype='<u4'),
                          data=np.zeros(32,dtype='<f4'))
        s.data[4]=1
        s.data[24:32]=[10,10,0,5,3.7,-2,0,0]
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'roads.bin'
            write_pack(s,path,np.array([0,5,6]),np.array([1,1,2]),np.array([430.,431.,432.]))
            f=np.fromfile(path,dtype='<f4')
        self.assertEqual(f.nbytes%65536,0)
        a,b=f[:2].view('<u4')
        self.assertEqual((a,b),(1,8))
        data=f[2:]
        np.testing.assert_equal(data[24:32],s.data[24:32])
        self.assertEqual(data[a*4+8],430)
        self.assertEqual(data[b*4],0)
        self.assertEqual(data[b*4+9],431)
        self.assertEqual(data[b*4+14],432)
        self.assertEqual(data[b*4+15],0)

    def test_new_steep_face_next_to_mixed_terrain(self):
        s=SimpleNamespace(pages=np.zeros((6,6),dtype='<u4'),
                          data=np.zeros(24,dtype='<f4'),
                          grid=np.full((360,360),600,dtype='<i2'),
                          origin=np.zeros(2),corner=np.array([-.01,.011]),
                          spacing=np.array([16384,-16384]),
                          scale=np.full(2,16384*5.))
        xy=np.array([[40.,45.]])
        check=[(xy,np.array([[5.,0.]]),np.array([5.]),np.zeros((1,3)),
                np.ones(1,bool),np.zeros(1,bool))]
        self.assertFalse(len(regressions(s,check)))
        s.pages[2,2]=1
        s.data[8:24]=110
        np.testing.assert_equal(regressions(s,check),xy)


if __name__=='__main__':
    unittest.main()
