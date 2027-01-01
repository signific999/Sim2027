"""Bounded post adjustment without installed Swiss imagery or road packs."""
import sys
import unittest

sys.path.insert(0,'tools/scenery')
from swiss_approach_fit import solve, np, csr_matrix


class ApproachFitTest(unittest.TestCase):
    def test_stable_road_and_fixed_abutments(self):
        grades=csr_matrix([[-.2,.2,0.],[0.,-.2,.2]])
        for middle in (99.8,103.,97.):
            z=np.array([100.,middle,100.])
            result=solve(z,np.array([False,True,False]),[(grades,.1,1.)])
            np.testing.assert_array_equal(result[[0,2]],z[[0,2]])
            self.assertLessEqual(abs(result[1]-100),.501)
            if middle==99.8:
                np.testing.assert_array_equal(result,z)

    def test_unachievable_grade_respects_cut_limit(self):
        z=np.array([100.,119.])
        result=solve(z,np.array([False,True]),[(csr_matrix([[-.2,.2]]),.10,2.)])
        np.testing.assert_array_equal(result,[100.,113.])


if __name__=='__main__':
    unittest.main()
