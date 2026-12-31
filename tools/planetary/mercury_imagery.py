"""Cook MESSENGER MDIS low-incidence imagery in bounded strips."""
from pathlib import Path
import argparse, concurrent.futures, math, struct, time, urllib.request
import numpy as np
from PIL import Image

root=Path("build/mercury-input")
out=Path("data/orbit")
url="https://asc-pds-services.s3.us-west-2.amazonaws.com/mosaic/Mercury_MESSENGER_MDIS_Basemap_LOI_Mosaic_Global_166m.tif"
etag='"7156f92a0e45a617ea2929573405cf55-507"'
length=4247471083
chunk=8*1024*1024

def fetch(i):
    start=i*chunk
    end=min(length,start+chunk)-1
    path=root/f"loi-{i:04}.bin"
    if path.exists() and path.stat().st_size==end-start+1:
        return
    req=urllib.request.Request(url,headers={"Range":f"bytes={start}-{end}","If-Match":etag})
    for attempt in range(5):
        try:
            with urllib.request.urlopen(req,timeout=65) as r:
                if r.status!=206 or r.headers["Content-Range"]!=f"bytes {start}-{end}/{length}":
                    raise ValueError("Unexpected MDIS range")
                data=r.read(chunk+1)
                if len(data)!=end-start+1:
                    raise OSError("Incomplete MDIS transfer")
                path.write_bytes(data)
            return
        except OSError:
            if attempt==4:raise
            time.sleep(2**attempt)

def download():
    root.mkdir(parents=True,exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        for i,_ in enumerate(pool.map(fetch,range(math.ceil(length/chunk)))):
            if i%50==0:print(i,flush=True)

def polar_flux(x,y,w,h):
    # North polar stereographic. Store 1 for no direct sunlight in the
    # modeled cycle and 0 for no coverage. Values above one encode flux.
    import zipfile,io
    with zipfile.ZipFile(root/"polar.zip") as archive:
        flux=np.asarray(Image.open(io.BytesIO(archive.read("maxincflx_1h_Prokofiev_SfS.tif"))))
    lat=(np.arange(h)+y+.5)/256
    lon=np.radians((np.arange(w)+x+.5)/256-180)
    rho=4880000*np.tan(np.radians(lat[:,None])/2)
    i=np.floor((rho*np.sin(lon)-95000)/125).astype(int)
    j=np.floor((rho*np.cos(lon)-10000)/125).astype(int)
    mask=(i>=0)&(j>=0)&(i<1080)&(j<1080)
    result=np.zeros((h,w),"u1")
    a=flux[j[mask],i[mask]]
    result[mask]=np.where(a<0,0,1+np.ceil(np.clip(a/10500,0,1)*254))
    return result


def cook():
    # Equirectangular, -180 to +180 east. 0 is no-data. Suppress saturated
    # and strongly directional polar radiometry in the natural material.
    import io
    Image.MAX_IMAGE_PIXELS=None
    head=Image.open(io.BytesIO((root/"loi-0000.bin").read_bytes()))
    tags=head.tag_v2
    offsets=tags[273]
    if head.size!=(92160,46080) or tags[259]!=1 or tags[34736][1]!=0 or not np.all(np.diff(offsets)==92160):
        raise ValueError("Unexpected Mercury projection or row layout")
    def rows(start,count):
        pos=offsets[start]
        left=count*92160
        buf=bytearray()
        while left:
            i,skip=divmod(pos,chunk)
            n=min(left,chunk-skip)
            with (root/f"loi-{i:04}.bin").open("rb") as f:
                f.seek(skip)
                data=f.read(n)
                if len(data)!=n:raise ValueError("Truncated MDIS strip")
                buf.extend(data)
            pos+=n
            left-=n
        return np.frombuffer(buf,"u1").reshape(count,92160)
    target=out/"Mercury.regions"
    with target.with_suffix(".regions.tmp").open("wb") as f:
        sites=[("plains",162.7,32.57,2048,1024,1),("polar",62.92,85.15,8192,512,2),
               ("scarp",-38.02,-56.3,2048,1024,3)]
        f.write(struct.pack("<4sI",b"REG1",len(sites)))
        for name,lon,lat,w,h,kind in sites:
            x,y=round((lon+180)*256-w/2),round((90-lat)*256-h/2)
            a=polar_flux(x,y,w,h) if kind==2 else rows(y,h)[:,x:x+w]
            print(name,np.percentile(a,[0,10,50,90,100]),flush=True)
            f.write(struct.pack("<16s4d3I",name.encode(),x/256-180,90-y/256,w/256,h/256,w,h,kind))
            a.tofile(f)
    Path(f.name).replace(target)
    # The global mip chain replaces the previous orbital texture. Keep the
    # original as fallback. Alpha encodes datum-relative relief in 64 m steps.
    gray=np.empty((4096,8192),"u1")
    for i in range(64):
        a=rows(i*720,720).copy()
        a[(a==0)|(a==255)]=105
        gray[i*64:(i+1)*64]=Image.fromarray(a).resize((8192,64),Image.Resampling.BOX)
    path=out/"MercuryDEM.tif"
    with Image.open(path) as survey:
        tags=survey.tag_v2
        offsets=tags[273]
        if (survey.size!=(23040,11520) or tags[259]!=1 or tags[34736][1]!=180
                or offsets[0]!=92981 or not np.all(np.diff(offsets)==46080)):
            raise ValueError("Expected the same MESSENGER v2 grid used for contact")
    dem=np.memmap(path,"<i2","r",offset=offsets[0],shape=(11520,23040))
    rgba=np.empty((4096,8192,4),"u1")
    for i in range(64):
        sl=slice(i*64,(i+1)*64)
        # DEM starts at 0 east. Convert half metres from R=2439400 to R=2439700.
        z=np.roll(dem[i*180:(i+1)*180],11520,axis=1).astype("f")*.5-300
        z=np.asarray(Image.fromarray(z).resize((8192,64),Image.Resampling.BOX))
        rgba[sl,:,3]=np.clip(np.rint(128+z/64),0,255)
        confidence=np.clip((82-abs(90-(i+.5)*180/64))/15,0,1)
        t=np.clip(116+confidence*(gray[sl].astype("f")-105)*.39,72,175)
        rgba[sl,:,:3]=np.rint(t[:,:,None]*np.array([1.025,1,.965]))
    target=out/"MercuryMDIS.orb"
    with target.with_suffix(".orb.tmp").open("wb") as f:
        f.write(struct.pack("<III",8192,4096,13))
        while True:
            rgba.tofile(f)
            h,w=rgba.shape[:2]
            if h==1:break
            rgba=((rgba[::2,::2].astype("u2")+rgba[1::2,::2]+rgba[::2,1::2]+rgba[1::2,1::2]+2)//4).astype("u1")
    Path(f.name).replace(target)

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--fetch",action="store_true")
    if parser.parse_args().fetch:download()
    cook()
