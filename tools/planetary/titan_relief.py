"""Build shared Titan relief. Source archives and units documented in OrbitalAtlas.md."""
from pathlib import Path
import struct, zipfile
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

root = Path('data/orbit')
W, H = 4096, 2048
with zipfile.ZipFile('build/titan-corlies.zip') as archive:
    raw = archive.read('topo_4PPD_interp.cub')
# ISIS tiled float cube, positive east, upper left (-179.875, 89.875).
assert b'TileSamples = 480' in raw[:2048] and b'TileLines   = 360' in raw[:2048]
grid = np.frombuffer(raw, '<f4', 1440*720, 65536).reshape(2,3,360,480).transpose(0,2,1,3).reshape(720,1440)
assert np.isfinite(grid).all() and abs(grid).max() < 3000
x = (np.arange(W)+.5)*1440/W-1
y = np.clip((np.arange(H)+.5)*720/H-1,0,719)
def interp(t, a, b):
    return a+(b-a)*(t-np.floor(t))
i = np.floor(x).astype(int)
j = np.floor(y).astype(int)
rows = interp(x,grid[:,i],grid[:,(i+1)%1440])
height = interp(y[:,None],rows[j],rows[np.minimum(j+1,719)])
# Shapefile PolyLine, plate carree, central meridian 180 E.
with zipfile.ZipFile('build/titan-channels.zip') as archive:
    shp = archive.read('global_channels.shp')
mask = Image.new('L',(W*3,H*3))
draw = ImageDraw.Draw(mask)
pos = 100
segments = 0
while pos < len(shp):
    size = struct.unpack_from('>i',shp,pos+4)[0]*2
    pos += 8
    kind, = struct.unpack_from('<i',shp,pos)
    if kind == 3:
        parts,n = struct.unpack_from('<ii',shp,pos+36)
        start = list(struct.unpack_from('<%di'%parts,shp,pos+44))+[n]
        xy = np.frombuffer(shp,'<f8',2*n,pos+44+4*parts).reshape(n,2)
        pts = xy*[1,-1]*(3*W/(2*np.pi*2575000)) + [0,1.5*H]
        for k in range(parts):
            path = pts[start[k]:start[k+1]]
            if len(path)<2: continue
            for shift in (0,3*W):
                draw.line([tuple(p) for p in path+[shift,0]],255,width=2)
            segments += 1
    pos += size
assert segments>100
channel = np.asarray(mask.filter(ImageFilter.GaussianBlur(1.2)).resize((W,H),Image.Resampling.BOX),dtype=float)/150
# The resolved valley is a proxy for a drainage corridor, not measured bathymetry.
height -= 85*channel
for row in (height[0],height[-1]):
    row[:] = row.mean()
np.rint(height).astype('<i2').tofile(root/'Titan.global')
# Preserve original infrared data. Store elevation in the surface atlas alpha.
with (root/'Titan.orb').open('rb') as src,(root/'TitanSurface.orb').open('wb') as out:
    header = src.read(12)
    assert struct.unpack('<III',header)==(W,H,12)
    out.write(header)
    albedo = np.frombuffer(src.read(W*H*4),'u1').reshape(H,W,4).copy()
    albedo[:,:,:3] = np.clip(albedo[:,:,:3]*(1-.28*channel[:,:,None]),0,255)
    albedo[:,:,3] = np.clip(np.rint((height+2048)/12),0,255)
    level = Image.fromarray(albedo,'RGBA')
    for k in range(12):
        out.write(level.tobytes())
        level = Image.merge('RGBA',[band.resize((level.width//2,max(1,level.height//2)),Image.Resampling.BOX) for band in level.split()])
print('Channel paths',segments,'elevations',height.min(),height.max())
