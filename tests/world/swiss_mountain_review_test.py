"""Synthetic mountain grade selection checks, independent of local surveys."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools/scenery'))
from swiss_mountain_review import category, hairpin_mask, mountain_batch


class MountainSelection(unittest.TestCase):
    def test_hairpin_holds_only_turn(self):
        # Two 100 m legs separated by a narrow return.
        run = np.arange(0,101,5)
        p = np.vstack((np.c_[run,run*0],np.c_[run[::-1],run*0+5]))
        held = hairpin_mask(p,5)
        self.assertTrue(held[16:26].all())
        self.assertFalse(held[:10].any() or held[-10:].any())
        np.testing.assert_array_equal(held,hairpin_mask(p[::-1],5)[::-1])
        self.assertEqual(category(p,np.arange(len(p)),5),'hairpin')

    def test_corner_is_not_hairpin(self):
        p = np.array([[0,0],[5,0],[10,0],[10,5],[10,10]])
        self.assertFalse(hairpin_mask(p,5).any())

    def test_sustained_vs_spike(self):
        x = np.arange(0,101,5)
        p = np.c_[x,x*0]
        z = 1500+x*.16
        self.assertEqual(category(p,z,5),'steady climb')
        self.assertEqual(category(p[::-1],z[::-1],5),'steady climb')
        self.assertEqual(category(p[:6],z[:6],5),'review')
        z[8] += 4
        self.assertEqual(category(p,z,5),'review')
        z[8] = np.nan
        with self.assertRaises(ValueError):
            category(p,z,5)

    def test_mountain_and_foothill_context(self):
        survey = SimpleNamespace(scale=np.ones(2),origin=np.zeros(2),
            corner=np.array([-100.,100.]),spacing=np.array([1.,-1.]),
            grid=np.full((200,200),600*6,np.int16))
        batch = [(None,5.,np.array([[0.,0.],[5.,0.]]))]
        self.assertEqual(list(mountain_batch(survey,batch)),[])
        survey.grid[:,150:] += 50*6
        self.assertEqual(len(list(mountain_batch(survey,batch))),1)
        survey.grid[:] = 1300*6
        self.assertEqual(len(list(mountain_batch(survey,batch))),1)


if __name__=='__main__':
    unittest.main()
