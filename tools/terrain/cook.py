import sys
sys.path.insert(0,'deps/python')
from pathlib import Path
import numpy as np, rasterio as rio
from rasterio.warp import reproject, Resampling
from PIL import Image,ImageFilter
Image.MAX_IMAGE_PIXELS=500000000
p=Path('data')
def color(name,a):
    im=Image.fromarray(a).convert('RGBA') if isinstance(a,np.ndarray) else a.convert('RGBA')
    tmp=p/(name+'.tmp')
    with tmp.open('wb') as f:
        for _ in range(10):
            f.write(im.tobytes())
            im=im.resize((im.width//2,im.height//2),Image.Resampling.BOX)
    tmp.replace(p/name)
if __name__=='__main__':
 with rio.open(p/'global.tif') as d:
    a=d.read(1,out_shape=(5400,10800),resampling=Resampling.average)
    np.rint(a).astype('<i2').tofile(p/'base.bin')
w,h=12288,10240
transform=rio.transform.from_bounds(-112.5,40.05,-111.25,41,w,h)
def mosaic(names,bands,dtype,w=w,h=h,transform=transform):
    a=np.zeros((bands,h,w),dtype)
    for name in names:
        print(name,flush=True)
        with rio.open(p/(name+'.tif')) as d:
            reproject(rio.band(d,list(range(1,bands+1))),a,dst_transform=transform,
                dst_crs='EPSG:4326',resampling=Resampling.bilinear,init_dest_nodata=False,
                src_nodata=d.nodata,num_threads=6)
    return a
scenes=['bUK','bUL','bVK','bVL','aUK','aVK','aUL','aVL','UK','VK','UL','slc']
if __name__=='__main__':
    a=mosaic(['n41w113','n41w112'],1,'float32')[0]
    assert a.min()>1000 and a.max()<4000,(a.min(),a.max())
    np.rint(a*8).astype('<i2').tofile(p/'slc.bin')
    b=mosaic(scenes,3,'uint8')
    print('blank pixels',np.sum(~b.any(axis=0)))
    missing=~b.any(axis=0)
    assert missing.sum()<1000
    while missing.any():
        for axis in [1,2]:
            for step in [-1,1]:
                q=np.roll(b,step,axis)
                b[:,missing]=q[:,missing]
                missing=~b.any(axis=0)
    color('slc.rgba' ,b.transpose(1,2,0))
    from blend import outer,aerial
    outer(p,scenes,mosaic,color,rio)
    aerial(p,mosaic,color,rio)