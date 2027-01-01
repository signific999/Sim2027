"""Exercise ET01 mode 2 reprojection and mip gutters without a network request."""
from pathlib import Path
import json
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'tools/terrain'))
import swiss_imagery as imagery


class SwissImageryTest(unittest.TestCase):
    def test_frontier_weight(self):
        mask, transform = imagery.border_mask()
        def weight(easting,northing):
            from rasterio.transform import rowcol
            return mask[rowcol(transform,easting,northing)]
        for northing in (1089950,1090050):
            self.assertGreater(weight(2615000,northing),0.95)
        self.assertEqual(weight(2615000,1093000),0)
        self.assertEqual(weight(2615000,1075000),0)
        self.assertLess(np.abs(np.diff(mask,axis=0)).max(),0.07)

    @patch.object(imagery,'border_source')
    def test_frontier_preserves_coverage(self, source):
        from rasterio.transform import from_origin
        source.return_value = (np.full((3,41,72),200,np.uint8), np.ones((41,72),np.float32),
                               from_origin(2585000,1112000,1000,1000))
        x,y = map(int,imagery.project(7.6,45.96,15))
        src = Image.new('RGBA',(64,64),(10,15,20,47))
        imagery.correct_border(src,x,y,15,True)
        self.assertEqual(src.getcolors(),[(4096,(200,200,200,47))])

    def test_frontier_rejects_missing_and_corrupt_bands(self):
        with TemporaryDirectory() as tmp, patch.object(imagery,'CACHE',Path(tmp)):
            with self.assertRaisesRegex(ValueError,'Missing cached band'):
                imagery.band_file('LR','B04','invalid',True)
            (Path(tmp)/'LR-B04.tif').write_bytes(b'incomplete')
            with self.assertRaisesRegex(ValueError,'Invalid Sentinel band'):
                imagery.band_file('LR','B04','invalid',True)

    def test_georeference_and_gutters(self):
        z = 12
        x0, y0 = imagery.project(8.50,47.5,z)
        x,y = int(x0),int(y0)
        # Derive a small 2 x 2 domain from known Web Mercator pixel edges.
        def inverse(u,v):
            return u*360/(256<<z)-180, float(np.degrees(np.arctan(np.sinh(np.pi*(1-2*v/(256<<z))))))
        bounds = (*inverse(x,y),*inverse(x+1024,y+1024))
        source = np.random.default_rng(12).integers(0,256,(1088,1088,4),dtype=np.uint8)
        source[...,3] = 255
        source[400:445,400:445,3] = 0
        data = Image.fromarray(source),x-32,y-32,2,2
        with TemporaryDirectory() as tmp, patch.object(imagery,'DEST',Path(tmp)), \
                patch.dict(imagery.LAYERS,fixture=(z,bounds)), patch.object(imagery,'mosaic',return_value=data):
            imagery.build('fixture',True)
            dest = Path(tmp)/'fixture.etile'
            raw = dest.read_bytes()
            self.assertEqual(imagery.HEADER.unpack_from(raw)[:4],(b'ET01',2,2,z))
            self.assertEqual(imagery.HEADER.unpack_from(raw)[-1],2)
            meta = json.loads(dest.with_suffix('.json').read_text())
            self.assertIs(meta['pyramid'],True)
            self.assertEqual(meta['bounds'],list(bounds))
            pages = np.frombuffer(raw,np.uint8,offset=imagery.HEADER.size).reshape(2,2,-1)
            offset = 0
            for n in (520,260,130):
                side = 2*(n//130)
                level = pages[:,:,offset:offset+n*n*4].reshape(2,2,n,n,4)
                np.testing.assert_array_equal(level[0,:,-side:],level[1,:,:side])
                np.testing.assert_array_equal(level[:,0,:,-side:],level[:,1,:,:side])
                if n==520:
                    self.assertEqual(level[0,0,394,394,3],0)
                    self.assertEqual(level[0,0,4,4,3],0)
                    self.assertEqual(level[0,0,256,256,3],255)
                offset += n*n*4

    def test_missing_cache(self):
        with TemporaryDirectory() as tmp, patch.object(imagery,'CACHE',Path(tmp)):
            with self.assertRaisesRegex(ValueError,'Missing cached range'):
                imagery.fetch(0,16384,True)


if __name__=='__main__':
    unittest.main()
