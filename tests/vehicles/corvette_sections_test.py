"""Run from the repository root using Python with NumPy."""
from pathlib import Path
import sys
import unittest
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"tools/vehicles"))
from corvette_sections import cut, metrics


class SectionTests(unittest.TestCase):
    def test_box(self):
        corners = np.array([[x,y,z] for x in (-10,10) for y in (-20,20) for z in (-30,30)])
        faces = []
        for axis in range(3):
            for side in (-1,1):
                a,b,c,d = corners[corners[:,axis]*side>0]
                faces.extend([[a,b,c],[b,c,d]])
        for axis,area in enumerate((24,12,8)):
            lines = cut(np.array(faces),axis,0)
            m = metrics(lines,lines)
            self.assertEqual(m["original_envelope_cm2"],area)
            self.assertEqual(m["shared_pct"],100)
            self.assertEqual(m["max_mm"],0)
            offset = metrics(lines,lines+[4,0])
            self.assertEqual(offset["max_mm"],4)
            self.assertLess(offset["shared_pct"],100)
            missing = metrics(lines,cut(np.array(faces),axis,100))
            self.assertIsNone(missing["mean_mm"])
            self.assertEqual(missing["shared_pct"],0)


if __name__ == "__main__":
    unittest.main()
