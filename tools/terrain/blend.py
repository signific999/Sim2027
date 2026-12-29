"""Build nested imagery. All geographic bounds refer to texel edges."""
from PIL import Image,ImageFilter
import numpy as np

def smooth(x):
    x=np.clip(x,0,1)
    return x*x*(3-2*x)

def outer(p,scenes,mosaic,color,rio):
    # A shared overlap of the same Sentinel scenes lets spatial detail fall off
    # independently of the transition to the global radiometry.
    w=h=4096
    bounds=(-113.25,39.75,-111,41.5)
    transform=rio.transform.from_bounds(*bounds,w,h)
    a=mosaic(scenes,3,'uint8',w,h,transform).transpose(1,2,0)
    valid=a.any(axis=2)
    print('Transition coverage',valid.mean())
    mask=Image.fromarray(valid.astype('uint8')*255).resize((256,256),Image.Resampling.BOX)
    mask=mask.filter(ImageFilter.MinFilter(9)).filter(ImageFilter.GaussianBlur(3))
    alpha=np.asarray(mask.resize((w,h),Image.Resampling.BILINEAR))*valid
    bridge=Image.fromarray(a)
    bridge.putalpha(Image.fromarray(alpha))
    color('basin.rgba',bridge)
    with Image.open(p/'august.jpg') as source:
        assert source.size==(21600,10800)
        globe=source.resize((10800,5400),Image.Resampling.LANCZOS)
    # Align the Utah observations exactly with the 240 samples/degree NASA grid.
    with Image.open(p/'america.jpg') as source:
        assert source.size==(21600,21600)
        west=source.crop((13920,9600,18720,14400))
    ref=np.array(bridge.resize((540,420),Image.Resampling.BOX))
    target=ref[:,:,:3].astype(float)
    original=np.array(west.crop((2100,2040,2640,2460))).astype(float)
    # Extrapolate broad color differences beyond the Sentinel swath. This
    # prevents the transition from simply moving to the next tile boundary.
    residual=(target-original)*(ref[:,:,3:4]/255.)
    low=Image.fromarray(np.uint8(np.clip(128+residual,0,255))).filter(ImageFilter.GaussianBlur(19))
    delta=np.pad(np.array(low,float)-128,((240,240),(240,240),(0,0)),mode='edge')
    y,x=np.mgrid[-240:660,-240:780]
    dist=np.hypot(np.maximum(0,np.maximum(-x,x-539)),np.maximum(0,np.maximum(-y,y-419)))
    crop=np.array(west.crop((1860,1800,2880,2700)),float)
    crop+=delta*smooth(1-dist/230)[:,:,None]
    center=crop[240:660,240:780]
    edge=np.minimum.reduce([x,539-x,y,419-y])[240:660,240:780]
    mix=smooth((edge-2)/49)*ref[:,:,3]/255
    center+=mix[:,:,None]*(target-center)
    west.paste(Image.fromarray(np.uint8(np.clip(crop,0,255))),(1860,1800))
    color('west.rgba',west)
    # Downsample the already matched regional parent into the globe. This
    # keeps every coarser mip consistent with the fine color map below it.
    coarse=west.resize((600,600),Image.Resampling.BOX)
    globe.paste(coarse,(1740,1200))
    color('earth.rgba',globe)
    ref=np.array(bridge.resize((67,52),Image.Resampling.BOX,box=(w*.5/67.5,0,w,h*52/52.5)))
    yy,xx=np.mgrid[1455:1507,2003:2070]
    u=(xx+.5-2002.5)/67.5
    v=(yy+.5-1455)/52.5
    border=(u>.333)&(u<.889)&(v>.286)&(v<.829)&(np.minimum.reduce([u-.333,.889-u,v-.286,.829-v])<.05)
    def error(img):
        return round(float(np.abs(np.asarray(img,float)-ref[:,:,:3])[border].mean()),2)
    print('Matched boundary RGB MAE',error(globe.crop((2003,1455,2070,1507))))
    if (p/'NE2_50M_SR_W/NE2_50M_SR_W.tif').exists():
        with rio.open(p/'NE2_50M_SR_W/NE2_50M_SR_W.tif') as old:
            print('Natural Earth MAE',error(old.read(window=((1455,1507),(2003,2070))).transpose(1,2,0)))

def aerial(p,mosaic,color,rio,tiles=('sw','se'),bounds=(-111.999,40.751,-111.883,40.811),name='aerial.rgba'):
    w,h=16384,11264
    transform=rio.transform.from_bounds(*bounds,w,h)
    a=mosaic(tiles,3,'uint8',w,h,transform).transpose(1,2,0)
    assert (a.any(axis=2)).mean()>.999
    # Transfer only broad color variation from Sentinel to the NAIP detail.
    base=np.memmap(p/'slc.rgba','uint8','r',shape=(10240,12288,4))
    x0,y0,x1,y1=bounds
    box=(round((x0+112.5)*12288/1.25), round((41-y1)*10240/.95),
         round((x1+112.5)*12288/1.25), round((41-y0)*10240/.95))
    lo=Image.fromarray(base[box[1]:box[3],box[0]:box[2],:3])
    def low(im):
        return np.array(im.resize((256,176),Image.Resampling.BOX).filter(ImageFilter.GaussianBlur(4)),float)
    correction=np.clip(low(lo)-low(Image.fromarray(a)),-45,45)
    delta=Image.fromarray((128+correction).astype('uint8')).resize((w,h),Image.Resampling.BILINEAR)
    for start in range(0,h,256):
        drift=np.array(delta.crop((0,start,w,start+256)),dtype=np.int16)-128
        a[start:start+256]=np.clip(a[start:start+256]+drift,0,255)
    color(name,a)
