from pathlib import Path
from PIL import Image
import struct
root=Path('data/orbit')
for group in ['Jupiter Io Europa Ganymede Callisto','Saturn Mimas Enceladus Tethys Dione Rhea Titan']:
    names=group.split()
    sheet=Image.new('RGBA',(4096,4096))
    for i,name in enumerate(names):
        with (root/(name+'.orb')).open('rb') as f:
            w,h,_=struct.unpack('<III',f.read(12))
            side=1024 if i else 4096
            while w>=side*2:
                f.seek(w*h*4,1)
                w//=2
                h//=2
            im=Image.frombytes('RGBA',(w,h),f.read(w*h*4))
            sheet.paste(im.resize((side,side//2),Image.Resampling.LANCZOS),((i-1)%4*1024,2048+(i-1)//4*512) if i else (0,0))
    with (root/(names[0]+'System.orb')).open('wb') as f:
        f.write(struct.pack('<III',4096,4096,9))
        for i in range(9):
            f.write(sheet.tobytes())
            sheet=sheet.resize((sheet.width//2,sheet.height//2),Image.Resampling.BOX)

