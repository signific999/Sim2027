from pathlib import Path
import numpy as np
def prepare(folder,name,x,z):
    # Keep a level vehicle footprint at the selected natural low-slope site.
    # C2-continuous feather into the surrounding procedural relief.
    path=folder/(name+'.height')
    field=np.memmap(path,dtype='<i2',mode='r+',shape=(4096,4096))
    tile=field[2048+z-21:2048+z+22,2048+x-21:2048+x+22]
    v,u=np.ogrid[-21:22,-21:22]
    t=np.clip((np.hypot(u,v)-6)/15,0.,1.)
    tile[:]=np.rint(tile[21,21]+(tile.astype(float)-tile[21,21])*t**3*(10+t*(-15+6*t)))
    field.flush()
if __name__=='__main__':
    for n,x,z in [('Europa',6,17),('Enceladus',-123,-18),('Titan0',14,12),('Titan1',-8,34),('Titan2',-25,-156)]:
        prepare(Path('data/orbit'),n,x,z)
