"""Derive a continuous metre grid from Magellan GTDR v02, preserving valid cells."""
from pathlib import Path
import numpy as np
from PIL import Image
root = Path('data/orbit')
with Image.open(root/'Magellan.tif') as src:
    assert src.size==(8192,4096) and src.tag_v2[259]==1
    offsets=src.tag_v2[273]
    assert np.all(np.diff(offsets)==16384)
dem=np.memmap(root/'Magellan.tif',mode='r',offset=offsets[0],dtype='<i2',shape=(4096,8192))
def expand(a):
    # Linear interpolation to cell centres, periodic longitude.
    left=.75*a+.25*np.roll(a,1,1)
    right=.75*a+.25*np.roll(a,-1,1)
    wide=np.empty((len(a),a.shape[1]*2),dtype='f')
    wide[:,0::2]=left;wide[:,1::2]=right
    out=np.repeat(wide,2,axis=0)
    out[2::2]=.75*wide[1:]+.25*wide[:-1]
    out[1:-1:2]=.75*wide[:-1]+.25*wide[1:]
    return out
def fill(values,weights):
    if weights.min()>0:return values/weights
    def reduce(a):return a.reshape(len(a)//2,2,-1,2).sum((1,3))
    coarse=fill(reduce(values),reduce(weights))
    out=expand(coarse)
    np.divide(values,weights,out=out,where=weights>0)
    return out
valid=dem!=-32768
h=fill(np.where(valid,dem,0).astype('f'),valid.astype('f'))
for side in (h,h[::-1]):
    t=np.linspace(0,1,87,dtype='f')[:,None]
    side[:87]=side[:87].mean()+(side[:87]-side[:87].mean())*t*t*(3-2*t)
result=np.rint(h).astype('<i2')
assert np.array_equal(result[valid],dem[valid]) and result.min()>-30000
print('Interpolated',int((~valid).sum()),'missing pixels. Measured heights preserved.')
result.tofile(root/'Venus.global')
