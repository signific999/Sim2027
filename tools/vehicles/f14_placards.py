"""Generate the Tomcat near-field placard tiles from type, independent of source UV resolution."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

def bake():
    sheet = Image.new('RGB', (1024, 1024), (18, 21, 19))
    draw = ImageDraw.Draw(sheet)
    face = 'C:/Windows/Fonts/bahnschrift.ttf'
    def legend(x, y, w, h, words, ink, bg, limit):
        draw.rectangle((x, y, x+w-1, y+h-1), fill=bg)
        for size in range(limit, 7, -1):
            font = ImageFont.truetype(face, size)
            bounds = draw.multiline_textbbox((0,0), words, font, spacing=1, align='center')
            if bounds[2]-bounds[0] < w*.85 and bounds[3]-bounds[1] < h*.81:
                break
        center = (x+(w-bounds[2]-bounds[0])/2,y+(h-bounds[3]-bounds[1])/2)
        draw.multiline_text(center, words, ink, font, spacing=1, align='center')

    modes = ['RDR','IR','IFF','RWS','SPL','TRS','PD\nSTT','PULSE\nSTT','PD\nSRCH',
             'TWS\nAUTO','TWS\nMAN','PULSE\nSRCH','ALT\nDHF']
    for i,label in enumerate(modes):
        legend(i%4*192, i//4*192, 192,192,label,(145,153,134),(24,28,24),51)
    for i,label in enumerate(('5','10','20','50','100','200')):
        legend(768,128*i,128,128,label,(225,222,204),(17,18,17),53)
    for i,label in enumerate(('ADJ A/C','LANDING CHK','ACL READY','AP CPLR','CMD CONTROL',
                              '10 SECONDS','TILT','VOICE')):
        ink = (158,182,94) if i<3 else (205,128,65)
        legend(512*(i%2),768+(i//2)*50,336,50,label,ink,(32,31,29),39)
    target=Path('build/f14-interior/legends.png')
    target.parent.mkdir(parents=True,exist_ok=True)
    sheet.save(target)

if __name__=='__main__':
    bake()
