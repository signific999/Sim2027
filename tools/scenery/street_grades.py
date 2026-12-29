"""Offline street smoothing on the same control posts used by rendering and tires."""
import sys
sys.path[:0]=['build/taxi-tools','deps/python']
import numpy as np
from scipy.ndimage import minimum_filter, uniform_filter

def smooth_streets(path, shape, origin, routes):
    raw=np.memmap(path,'<f4','r+')
    pages=raw[:np.prod(shape)].view('<u4').reshape(shape)
    data=raw[pages.size:]
    # Read every tile from the original grade so chunk order cannot affect seams.
    source=data.copy()
    track=np.vstack([np.fromfile(path.parent/(name+'-route.bin'),'<f8').reshape(-1,2)
                     for name in routes])
    x,y=np.rint((track-origin)*16384).astype(int).T
    passes=6
    block=96
    halo=6 # 24 posts, wider than the complete relaxation stencil
    changed=0
    for row in range(0,shape[0],block):
        for col in range(0,shape[1],block):
            if not pages[row:row+block,col:col+block].any():continue
            top,left=max(0,row-halo),max(0,col-halo)
            tile=pages[top:row+block+halo,left:col+block+halo]
            j,i=np.nonzero(tile)
            addr=tile[j,i,None]*4+4+np.arange(16)
            u=i[:,None]*4+np.arange(16)%4
            v=j[:,None]*4+np.arange(16)//4
            z=np.zeros((tile.shape[0]*4,tile.shape[1]*4),np.float64)
            z[v,u]=source[addr]
            # Anchor the outside edge, coastline and every 4x4 contact stencil
            # on the continuous routes. Leave space for deck edges and rails.
            fixed=z<=1
            inside=(x>=left*4)&(x<left*4+z.shape[1])&(y>=top*4)&(y<top*4+z.shape[0])
            if inside.any():
                line=np.zeros_like(fixed)
                line[y[inside]-top*4,x[inside]-left*4]=True
                fixed |= ~minimum_filter(~line,size=7)
            free=minimum_filter(z>0,size=3,mode='constant') & ~fixed
            if not free.any():continue
            # A shared 2D stencil preserves planar slopes and reconciles side
            # streets at junctions. Bound cut/fill on steep terrain.
            current=z.copy()
            temp=np.empty_like(z)
            for _ in range(passes):
                uniform_filter(current,size=3,output=temp)
                np.copyto(current,temp,where=free)
            delta=current-z
            # Limit broad offsets, then smooth the limiting correction itself.
            excess=delta-delta/np.sqrt(1+(delta/.7)**2)
            result=current-uniform_filter(excess,size=5)
            result[~free]=z[~free]
            result=np.clip(result,z-1,z+1)
            result[free]=np.maximum(result[free],1.)
            own=(j>=row-top)&(j<row-top+block)&(i>=col-left)&(i<col-left+block)
            data[addr[own]]=result[v[own],u[own]]
            changed+=np.count_nonzero(abs((result-z)[v[own],u[own]])>.001)
    raw.flush()
    print(path,changed,'street posts adjusted over 1 mm')

