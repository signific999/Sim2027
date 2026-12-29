"""Prepare the local orbit imagery listed in data/orbit/*.url.txt."""
from PIL import Image
from pathlib import Path
import struct, sys
Image.MAX_IMAGE_PIXELS=210000000
folder=Path(__file__).resolve().parents[2]/'data/orbit'
names="Mercury Venus Jupiter Io Europa Ganymede Callisto Saturn Mimas Enceladus Tethys Dione Rhea Uranus Neptune Rings".split()
files="8k_mercury.jpg 4k_venus_atmosphere.jpg 8k_jupiter.jpg iomap europamap ganymedemap callistomap 8k_saturn.jpg mimas enceladus tethys dione rhea 2k_uranus.jpg 2k_neptune.jpg 8k_saturn_ring_alpha.png".split()
for name,file in zip(names,files):
    if len(sys.argv)>1 and name not in sys.argv[1:]:continue
    src=folder/file
    dst=folder/(name+'.orb')
    if dst.exists() and dst.stat().st_mtime>max(src.stat().st_mtime,Path(__file__).stat().st_mtime):continue
    with Image.open(src) as im:
        print(name,im.size,im.mode,flush=True)
        w=min(8192,im.width)
        h=w//2 if name!='Rings' else 4
        mip=im.resize((w,h),Image.Resampling.LANCZOS).convert('RGBA')
    if name=='Europa':
        # USGS simple cylindrical centred on 180 E. Rotate to the renderer's
        # central meridian. Synthetic southern polar fill from nearby terrain.
        import numpy as np
        a=np.roll(np.asarray(mip),w//2,axis=1).copy()
        cap=a[-640:]
        mask=Image.fromarray(np.uint8(cap[:,:,0]<16)*255)
        from PIL import ImageFilter
        edge=np.asarray(mask.filter(ImageFilter.GaussianBlur(12)),dtype='f')/255
        weight=np.maximum(np.asarray(mask)/255.,np.minimum(1,edge*2.5))
        donor=a[-1280:-640, :, 0].astype('f')
        donor=148+(donor-donor.mean())*.63
        donor=donor+(148-donor)*np.clip(np.linspace(-12,1,len(cap)),0,1)[:,None]
        cap[:,:,:3]=np.rint(cap[:,:,:3]*(1-weight[:,:,None])+(donor*weight)[:,:,None]).astype('uint8')
        # Remove the dark resampling fringe along the old file boundary.
        c=w//2
        for j in range(-1,3):
            t=(j+2)/5
            a[:,c+j]=np.rint((1-t)*a[:,c-2]+t*a[:,c+3]).astype('uint8')
        mip=Image.fromarray(a)
    with dst.with_suffix('.tmp').open('wb') as out:
        out.write(struct.pack('<III',w,h,min(w,h).bit_length()))
        while True:
            out.write(mip.tobytes())
            if min(mip.size)==1:break
            mip=mip.resize((mip.width//2,mip.height//2),Image.Resampling.BOX)
    dst.with_suffix('.tmp').replace(dst)
