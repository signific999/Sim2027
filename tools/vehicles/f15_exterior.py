"""Cook the F-15D AF80-0007 exterior from the untouched loose RGB originals.

Run from the repository root. The default writes only build/f15-exterior/cooked.
The two .fbm folders resolve independently, so the cockpit keeps its original art.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from shutil import copyfile

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path('vehicles/F15D')
FBM = ROOT/'f15d-exterior.fbm'
WORK = Path('build/f15-exterior')
OUT = WORK/'cooked'
SKIN = 'livery.AF80-0007.jpg'
NORMAL = 'livery.AF80-0007_normaldx.png'
HARDWARE = 'common.png'
NOZZLE = 'nozzle-section.png'
ORIGINAL = {
    SKIN: '72439ce29fb53dd0663011b4e59ca54a6ee9b8959cbda44ddb71de163dd07c2d',
    HARDWARE: '391cf54f3dff4442c15dbc9ea6fd9724645f8606ae3fe8250aaf9f0bccb2a138',
    NOZZLE: '6cb72476a682465697f803c714dc2ab4239547c4982fbe8c8f3f232d3806fef1',
}
LANCZOS = Image.Resampling.LANCZOS


def digest(file):
    return sha256(file.read_bytes()).hexdigest()


def rgb(a):
    return Image.fromarray(np.clip(np.rint(a), 0, 255).astype('uint8'))


def strokes():
    """Trace existing panel centres in 2048 atlas coordinates, not across UV gutters."""
    mask = Image.new('L', (8192, 8192))
    draw = ImageDraw.Draw(mask)
    def seam(points, width=3):
        draw.line([(round(4*x), round(4*y)) for x,y in points], 240, width, joint='curve')

    # Upper and lower wing control surface boundaries, paired on opposite wings.
    for pts in (
        [(124,586),(126,759),(65,909),(17,909)], [(47,758),(126,759)],
        [(130,651),(193,651)], [(127,671),(133,671)], [(326,723),(344,628)],
        [(377,731),(419,575)], [(493,622),(424,645),(407,693)],
    ):
        seam(pts)
        seam([(794-x,1605-y) for x,y in pts])
    for pts in (
        [(786,618),(724,620),(674,779),(677,964),(759,964)],
        [(674,779),(761,778)], [(596,891),(672,891)],
        [(667,875),(672,875)], [(536,773),(515,872)],
    ):
        seam(pts)
        seam([(801-x,2026-y) for x,y in pts])

    # Dorsal engine covers and access panels. Paired across the central spine.
    for pts in (
        [(69,52),(417,54),(567,55)], [(76,54),(77,137),(219,140),(302,141),(473,147)],
        [(155,53),(157,89),(146,89),(146,114),(199,115),(200,69),(157,68)],
        [(232,56),(232,143)], [(297,56),(298,140)], [(398,56),(399,144)],
        [(477,63),(478,146),(492,163)], [(405,124),(432,124),(432,139),(406,139),(405,124)],
        [(570,57),(597,50),(659,18),(706,16)], [(725,12),(728,61),(840,65)],
    ):
        seam(pts,2)
        seam([(x,381-y) for x,y in pts],2)
    # Belly service covers.
    for pts in (
        [(1304,65),(1362,65),(1396,87),(1396,115),(1311,115),(1304,110),(1304,65)],
        [(1260,83),(1284,83),(1285,104),(1257,104),(1260,83)],
        [(1355,24),(1354,51),(1507,57)],
    ):
        seam(pts,2)
        seam([(x,370-y) for x,y in pts],2)

    # Side panels. The two atlas islands have different spacing. Keep the
    # unit patch and stencil artwork clear of height information.
    for pts in (
        [(1276,1478),(1400,1480)], [(1444,1480),(1778,1486)],
        [(1277,1546),(1424,1546),(1439,1546)], [(1511,1547),(1737,1547)],
        [(1279,1599),(1730,1599),(1800,1597)], [(1326,1516),(1326,1598)],
        [(1337,1543),(1416,1480)], [(1353,1546),(1435,1483)],
        [(1571,1484),(1571,1546)], [(1625,1485),(1625,1546)],
        [(1681,1485),(1681,1546)], [(1708,1486),(1708,1546)],
        [(1578,1548),(1578,1598)], [(1699,1548),(1699,1585)],
        [(1805,1513),(1805,1592),(1852,1592)], [(1908,1579),(1940,1579)],
        [(1369,1568),(1395,1568),(1395,1583),(1369,1583),(1369,1568)],
        [(954,1651),(1293,1654)], [(1331,1654),(1509,1654)],
        [(1040,1717),(1274,1717)], [(1355,1719),(1505,1719)],
        [(943,1766),(1506,1772)], [(1102,1653),(1102,1717)], [(1157,1654),(1157,1718)],
        [(1210,1654),(1210,1717)], [(1203,1719),(1203,1766)], [(1081,1718),(1081,1758)],
        [(1344,1654),(1418,1716)], [(1360,1653),(1439,1716)], [(1453,1677),(1453,1768)],
        [(854,1700),(889,1700),(889,1720),(854,1720),(854,1700)],
        [(1386,1733),(1412,1733),(1412,1749),(1386,1749),(1386,1733)],
    ):
        seam(pts)
    # Rudder hinge lines, staying inside the four fin islands.
    for a,b,c in (
        ((1700,470),(1655,470),(1624,603)), ((1986,478),(1955,478),(1932,588)),
        ((1477,785),(1533,785),(1572,919)), ((1761,785),(1816,785),(1849,917)),
    ):
        seam([a,b,c],3)
    return mask.resize((4096,4096),LANCZOS).filter(ImageFilter.GaussianBlur(.46))


def tail_codes(image):
    """Redraw the two existing tail codes at measured positions with clipped corners."""
    glyphs = {
        'B': [[(0,0),(77,0),(100,15),(100,41),(87,50),(100,59),(100,85),(77,100),(0,100)],
              [(25,18),(68,18),(75,23),(75,37),(68,42),(25,42)],
              [(25,58),(68,58),(75,63),(75,77),(68,82),(25,82)]],
        'T': [[(0,0),(100,0),(100,17),(63,17),(63,100),(37,100),(37,17),(0,17)]],
        'A': [[(0,100),(34,0),(66,0),(100,100),(74,100),(69,82),(31,82),(26,100)],
              [(50,30),(60,63),(40,63)]],
        'F': [[(0,0),(100,0),(100,20),(28,20),(28,42),(79,42),(79,62),(28,62),(28,100),(0,100)]],
        '0': [[(23,0),(77,0),(100,16),(100,84),(77,100),(23,100),(0,84),(0,16)],
              [(33,17),(67,17),(76,24),(76,76),(67,83),(33,83),(24,76),(24,24)]],
        '8': [[(23,0),(77,0),(100,16),(100,40),(87,50),(100,60),(100,84),(77,100),
               (23,100),(0,84),(0,60),(13,50),(0,40),(0,16)],
              [(29,20),(71,20),(71,40),(29,40)],[(29,60),(71,60),(71,80),(29,80)]],
        '7': [[(0,0),(79,0),(100,15),(100,22),(31,100),(4,100),(74,19),(0,19)]],
    }
    # Reconstruct just the narrow runs of underlying camouflage at the two
    # marking stations. Sample beyond the soft edges of the old lettering.
    for box in ((1856,487,1936,546),(1810,549,1914,592),
                (1836,785,1915,843),(1859,852,1961,899)):
        box=tuple(2*v for v in box)
        crop=np.array(image.crop(box),np.float32)
        h=len(crop)
        ramps=np.linspace(0,1,h,dtype='f')[:,None,None]
        fill=crop[:2].mean(0)*(1-ramps)+crop[-2:].mean(0)*ramps
        edge=np.clip((fill.mean(2)-crop.mean(2)-1)/10,0,1)[:,:,None]
        image.paste(rgb(crop*(1-edge)+fill*edge),box)
    def word(text, x, y, width, height, spacing, ink):
        box=(2*x-6,2*y-6,2*(x+(len(text)-1)*spacing+width)+6,2*(y+height)+6)
        w,h=box[2]-box[0],box[3]-box[1]
        m=Image.new('L',(w*4,h*4))
        draw=ImageDraw.Draw(m)
        for i,c in enumerate(text):
            for j,poly in enumerate(glyphs[c]):
                draw.polygon([(round(24+8*(i*spacing+a*width/100)),round(24+8*b*height/100))
                              for a,b in poly], fill=255 if j==0 else 0)
        image.paste((ink,ink,ink),box,m.resize((w,h),LANCZOS))
    word('BT',1859,491,33,50,41,10)
    word('BT',1839,789,33,50,41,10)
    for x,y,sx,sy,ht in ((1813,553,1842,553,34),(1861,859,1889,857,37)):
        word('AF',x,y,11,16,13,32)
        word('80',x,y+19,11,16,13,32)
        word('007',sx,sy,21,ht,24,21)


def skin(source):
    img=source.resize((4096,4096),LANCZOS)
    # Restrained contrast with a threshold to avoid lifting JPEG blocks.
    img=img.filter(ImageFilter.UnsharpMask(radius=1.8,percent=63,threshold=5))
    relief=strokes()
    seam=np.asarray(relief,dtype='f')/255
    # DirectX tangent convention. Texture V increases down the stored image.
    # Only recessed structural strokes affect normals, never text or paint.
    dx=np.gradient(seam,axis=1)*.21
    dy=np.gradient(seam,axis=0)*.21
    nz=1/np.sqrt(1+dx*dx+dy*dy)
    normal=np.empty((*nz.shape,3),'uint8')
    for k,v in enumerate((dx*nz,dy*nz,nz)):
        normal[:,:,k]=np.rint((1+v)*127.5).astype('uint8')
    Image.fromarray(normal).save(OUT/NORMAL)
    del dx,dy,nz,normal
    # Add a slight wide grime shoulder without baking a directional highlight.
    edge=np.asarray(relief.filter(ImageFilter.GaussianBlur(2.1)),dtype='f')/255
    result=rgb(np.asarray(img,dtype='f')-(seam*13+edge*7)[:,:,None])
    tail_codes(result)
    result.save(OUT/SKIN,quality=98,subsampling=0,optimize=True)


def hardware(source):
    image=source.resize((2048,2048),LANCZOS).filter(ImageFilter.UnsharpMask(1.35,43,5))
    # Supersample the boundaries and existing rows of fastener heads on the two
    # gear-door islands. Coordinates use the corresponding 1024 source grid.
    mask=Image.new('L',(4096,4096))
    draw=ImageDraw.Draw(mask)
    for x in (478,483,525,530,559,565,611,618):
        for y in range(59,244,5):
            if x in (483,525,565,611) and 94<=y<145:
                continue
            draw.ellipse((4*x-2,4*y-2,4*x+2,4*y+2),fill=90)
    image.paste((95,93,91),(0,0,2048,2048),mask.resize(image.size,LANCZOS))
    image.save(OUT/HARDWARE)


def nozzle(source):
    # Keep the original dark value groups. Vary brushed metal along the existing
    # vertical strips, fading away at each UV boundary and near the black slots.
    image=source.resize((2048,2048),LANCZOS)
    a=np.asarray(image,dtype='f')
    rng=np.random.default_rng(800007)
    b=rng.normal(size=(128,2048)).astype('f')
    texture=np.asarray(Image.fromarray(b).resize(image.size,Image.Resampling.BICUBIC))
    x=np.arange(2048)
    envelope=np.minimum(x%512,511-x%512)
    fade=np.clip(envelope/12,0,1)*np.clip(a.mean(2)/43,0,1)
    rgb(a+(texture*fade*1.2)[:,:,None]).save(OUT/NOZZLE)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--install',action='store_true',help='publish validated FBM textures')
    args=parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    for name,recipe in ((SKIN,skin),(HARDWARE,hardware),(NOZZLE,nozzle)):
        if digest(ROOT/name)!=ORIGINAL[name]:
            raise ValueError(f'Recheck UV annotations for changed source {name}')
        with Image.open(ROOT/name) as source:
            recipe(source)
            with Image.open(OUT/name) as dst:
                assert dst.mode==source.mode=='RGB' and dst.size==(2*source.width,2*source.height)
                # The first reduced mip must still match the source appearance.
                down=dst.resize(source.size,Image.Resampling.BOX)
                delta=np.abs(np.array(source,dtype='f')-np.asarray(down,dtype='f'))
                print(name,dst.size,'first mip mean absolute channel delta',float(delta.mean()))
                assert delta.mean()<2
    if not args.install:
        return
    stamp=WORK/'installed.json'
    previous=json.loads(stamp.read_text()) if stamp.exists() else {}
    cooked={n:digest(OUT/n) for n in [*ORIGINAL,NORMAL]}
    for name,new in cooked.items():
        active=FBM/name
        if active.exists() and digest(active) not in (ORIGINAL.get(name),new,previous.get(name)):
            raise ValueError(f'Unrecognized working copy at {active}')
    for name,new in cooked.items():
        active=FBM/name
        if not active.exists() or digest(active)!=new:
            copyfile(OUT/name,active)
    stamp.write_text(json.dumps(cooked,indent=2))


if __name__=='__main__':
    main()
