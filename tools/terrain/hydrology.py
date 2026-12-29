"""Build HydroLAKES v1.0 center-sampled runs and 3DEP reservoir masks."""
import sys, struct
sys.path[:0]=['build/hydro-tools','build/water-tools']
import numpy as np
from scipy import ndimage as nd
from PIL import Image,ImageDraw
import shapefile
src='build/HydroLAKES_polys_v10_shp/HydroLAKES_polys_v10'
db=np.memmap(src+'.dbf','u1','r')
start,width=struct.unpack_from('<HH',db,8)
rows=db[start:-1][:((len(db)-start)//width)*width].reshape(-1,width)
def field(a,b):
    return rows[:,a:b].copy().view('S'+str(b-a)).ravel()
ids=field(1,10).astype('i4')
assert np.all(ids==np.arange(1,len(ids)+1))
reader=shapefile.Reader(src,encoding='latin1')
a=sum(f.size for f in reader.fields[:17])
elev=field(a,a+4).astype('i4')
print(len(ids),elev[:5],flush=True)
names={9181:'Jordanelle Reservoir',112084:'Deer Creek Reservoir',111972:'Rockport Reservoir'}
with open('data/lake-names.tsv','w',encoding='utf8') as out:
    for i,n in enumerate(field(10,50),1):
        name=names.get(i,n.decode('cp1252',errors='replace').strip())
        if name: print(i,name,sep='\t',file=out)
def regional():
    dem=np.memmap('data/slc.bin','<i2','r',shape=(10240,12288))[1::2,1::2]
    with open('data/reservoirs.bin','wb') as out:
        for obj in reader.iterShapeRecords(bbox=(-112.45,40.09,-111.3,40.96)):
            i=obj.record[0]
            if i in (67,788): continue
            def xy(lon,lat): return round((lon+112.5)*6144/1.25),round((41-lat)*5120/.95)
            w,s,e,n=obj.shape.bbox
            x,y=xy(w,n);end,bottom=xy(e,s)
            x=max(0,x-12);y=max(0,y-12)
            z=dem[y:bottom+12,x:end+12]
            mask=Image.new('L',z.shape[::-1])
            for start,endpart in zip(obj.shape.parts,list(obj.shape.parts[1:])+[len(obj.shape.points)]):
                ring=obj.shape.points[start:endpart]
                ImageDraw.Draw(mask).polygon([(u-x,v-y) for u,v in (xy(*p) for p in ring)],int(shapefile.signed_area(ring)<0))
            inside=np.asarray(mask)>0
            if inside.sum()<60: continue
            v,c=np.unique(z[inside],return_counts=True)
            level=int(v[c.argmax()])
            if c.max()<max(35,.12*inside.sum()) or abs(level/8-elev[i-1])>60: continue
            flat=(abs(z.astype(int)-level)<=1)&nd.binary_dilation(inside,iterations=10)
            labels,num=nd.label(flat)
            keep=np.bincount(labels[inside],minlength=num+1)>=20
            keep[0]=False
            wet=keep[labels]
            depth=np.minimum(6,np.ceil(nd.distance_transform_edt(wet))).astype(int)
            yy,xx=np.where(wet)
            print(i,level/8,len(xx),flush=True)
            np.column_stack(((yy+y)*6144+xx+x,level+depth[yy,xx]*65536,np.full_like(xx,i))).astype('<i4').tofile(out)
regional()
if '--regional' in sys.argv: sys.exit()
# Vectorize scanline crossings across batches of shapefile records.
shp=np.memmap(src+'.shp','u1','r')
offset=np.memmap(src+'.shx','>i4','r',offset=100)[::2].astype('i8')*2
assert len(offset)==len(ids)
def ints(pos):
    return shp[pos[:,None]+np.arange(4)].view('<i4').ravel()
parts=ints(offset+44)
counts=ints(offset+48)
def sequence(count):
    return np.arange(count.sum())-np.repeat(count.cumsum()-count,count)
runs=[]
for lo in range(0,len(ids),10000):
    sl=slice(lo,lo+10000)
    off=offset[sl]+52
    p=parts[sl];c=counts[sl]
    ix=np.repeat(np.arange(len(c)),c)
    addr=(off+4*p)[ix]+sequence(c)*16
    ends=ints(np.repeat(off,p)+sequence(p)*4)+np.repeat(c.cumsum()-c,p)
    def coord(pos):
        return shp[pos[:,None]+np.arange(8)].view('<f8').ravel()
    y=(90-coord(addr+8))*240-.5
    line=np.ceil(y).astype(int)
    delta=abs(np.diff(line,prepend=line[0]))
    delta[ends]=0
    k=np.repeat(np.arange(len(y)),delta)
    row=np.minimum(line[k-1],line[k])+sequence(delta)
    x=(coord(addr)+180)*240-.5
    col=np.ceil(x[k-1]+(row-y[k-1])*(x[k]-x[k-1])/(y[k]-y[k-1])).astype(int).clip(0,86400)
    lake=ix[k]+lo
    order=np.lexsort((col,row,lake))
    left,right=order[::2],order[1::2]
    assert np.all(row[left]==row[right]) and np.all(lake[left]==lake[right])
    ok=col[left]<col[right]
    idx=lake[left[ok]]
    runs.append(np.column_stack((row[left[ok]],col[left[ok]],col[right[ok]],4000+4*elev[idx].clip(-500,6500),idx+1)).astype('<i4'))
r=np.concatenate(runs)
r=r[r[:,0].argsort(kind='stable')]
print(len(r),'global runs')
# Align with the simulator DEM where multiple interior samples agree.
y,x,end,code,body=r.T
mid=(x+end)//2
tile=y//3600*24+mid//3600
order=tile.argsort()
sample=np.empty(len(r),dtype=int)
for k,indices in enumerate(np.split(order,np.bincount(tile,minlength=288).cumsum()[:-1])):
    if not len(indices): continue
    dem=np.memmap('data/earth/'+str(k)+'.bin','<i2','r',shape=(3600,3600))
    sample[indices]=dem[y[indices]%3600,mid[indices]%3600]
order=np.lexsort((sample,body))
b,count=np.unique(body,return_counts=True)
median=sample[order[count.cumsum()-1-count//2]]
ok=(count>=3)&(abs(median-elev[b-1])<=15)
elev[b[ok]-1]=median[ok]
for i,h in {5:183,6:176,7:75,8:176,9:174,11:456,16:1135,17:773,1432:-430,67:1278.625,788:1367}.items():
    elev[i-1]=round(h)
code[:]=4000+4*elev[body-1].clip(-500,6500)
code[body==67]=9114
r.tofile('data/hydrolakes.bin')
