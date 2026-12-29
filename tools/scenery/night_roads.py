"""Generate simulation lighting along Census TIGER/Line 2024 road centerlines."""
from pathlib import Path
import sys, random, math
from urllib.request import urlretrieve
sys.path[:0]=['build/taxi-tools','deps/python']
import shapefile
from PIL import Image, ImageDraw, ImageFilter, ImageChops

Path('build').mkdir(exist_ok=True)
atlas=Image.new('L',(8192,8192))
rng=random.Random(917)
regions=[
    ([49035,49011,49049,49057],-112.24,41.42,.77,1.46),
    ([15003],-158.32,21.75,.70,.52),
    ([15009],-156.76,21.07,.84,.51),
    ([15007],-159.84,22.29,.58,.42),
    ([15001],-156.14,20.32,1.36,1.48)]
for i,(counties,west,north,w,h) in enumerate(regions):
    height=2048 if i else 8192
    im=Image.new('L',(4096,height))
    pen=ImageDraw.Draw(im)
    for county in counties:
        path=Path(f'build/roads-{county}.zip')
        if not path.exists():
            urlretrieve(f'https://www2.census.gov/geo/tiger/TIGER2024/ROADS/tl_2024_{county}_roads.zip',path)
        with shapefile.Reader(str(path)) as reader:
            for item in reader.iterShapeRecords():
                code=item.record.MTFCC
                if code not in ('S1100','S1200','S1400','S1630'):continue
                arterial=code in ('S1100','S1200')
                points=[((lon-west)*4096/w,(north-lat)*height/h) for lon,lat in item.shape.points]
                first=list(item.shape.parts)+[len(points)]
                for j,k in zip(first,first[1:]):
                    pathPoints=points[j:k]
                    if len(pathPoints)<2:continue
                    pen.line(pathPoints,fill=53 if arterial else rng.randint(3,17))
                    skip=rng.uniform(0,4)
                    for (a,b),(x,y) in zip(pathPoints,pathPoints[1:]):
                        d=math.hypot(x-a,y-b)
                        while skip<d:
                            pen.point((a+(x-a)*skip/d,b+(y-b)*skip/d),fill=rng.randint(175 if arterial else 50,255))
                            skip+=rng.uniform(2,4 if arterial else 7)
                        skip-=d
        print(county,flush=True)
    # A tight source core and two progressively dimmer pools of light.
    im=ImageChops.add(im,im.filter(ImageFilter.GaussianBlur(1.6)))
    im=ImageChops.add(im,im.filter(ImageFilter.GaussianBlur(6)),1.25)
    atlas.paste(im,(4096,2048*(i-1)) if i else (0,0))
with Path('data/night-roads.r8').open('wb') as out:
    for _ in range(11):
        out.write(atlas.tobytes())
        atlas=atlas.resize((atlas.width//2,atlas.height//2),Image.Resampling.BOX)
