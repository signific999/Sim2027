"""Exercise ET01 layout and seams without requiring the simulator data pack."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import unittest
import hashlib
import json
import numpy as np
from PIL import Image

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools/planetary'))
from earth_package import cook, HEADER


class EarthPackage(unittest.TestCase):
    def test_gutters(self):
        with TemporaryDirectory() as root:
            src=Path(root)/'layer.png'
            dest=Path(root)/'renamed.etile'
            data=np.zeros((512,1024,4),np.uint8)
            data[:,:,0]=np.arange(1024)%251
            data[:,:,1]=np.arange(512)[:,None]%239
            data[:,:,3]=255
            data[50,20,3]=0
            Image.fromarray(data).save(src)
            cook(src,dest,[-2,1,0,0],7)
            raw=dest.read_bytes()
            meta=json.loads(dest.with_suffix('.json').read_text())
            self.assertEqual(meta['sha256'],hashlib.sha256(raw).hexdigest())
            self.assertEqual(HEADER.unpack_from(raw),(b'ET01',2,1,7,-2.,1.,2.,1.,0))
            sizes=[520,260,130]
            stride=sum(n*n*4 for n in sizes)
            self.assertEqual(len(raw),HEADER.size+stride*2)
            pos=HEADER.size
            for n in sizes:
                def tile(i):
                    return np.frombuffer(raw,np.uint8,n*n*4,pos+i*stride).reshape(n,n,4)
                gutter=n//130
                np.testing.assert_array_equal(tile(0)[:,-2*gutter:],tile(1)[:,:2*gutter])
                if n==520:
                    self.assertEqual(tile(0)[54,24,3],0)
                    np.testing.assert_array_equal(tile(0)[4:-4,4:-4],data[:,:512])
                pos+=n*n*4

    def test_invalid_extent(self):
        with self.assertRaises(ValueError):
            cook(Path('unused.png'),Path('unused.etile'),[160,10,-160,0],0)


if __name__=='__main__':
    unittest.main()
