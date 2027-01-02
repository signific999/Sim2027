"""Compare verified range trials and render Blue's share of each flight."""
import csv
import sys
from range_trials import BASE, RANGES, PROFILES
from PIL import Image, ImageDraw, ImageFont


def read(label):
    folder = BASE/label
    with (folder/'Scores.csv').open() as f:
        data = {(int(row['range_m']),row['profile']):row for row in csv.DictReader(f)}
    assert len(data)==48
    for (distance,profile),row in data.items():
        stem = f'{distance:04}-{profile}'
        parts = int(row['duration'])//120
        assert (folder/(stem+'.log')).read_text().count('Verified ')==parts
        for i in range(1,parts+1):
            assert (folder/f'{stem}-{i}.simrec').stat().st_size>100000
            assert (folder/f'{stem}-{i}.cmd').is_file()
    return data


def gold_metrics(row):
    # The first interval before entry is clear except on 100 m starts,
    # where all time before reaching the band is neutral.
    duration = int(row['duration'])
    clear = duration-float(row['blue_s'])-float(row['close_s'])
    row['gold_s'] = round(clear,2)
    row['escape_s'] = row['escape_pct'] = ''
    if row['first_s']:
        prior = max(0,float(row['first_s'])-1/60)
        after = clear if int(row['range_m'])==100 else clear-prior
        row['escape_s'] = round(max(0,after),1)
        row['escape_pct'] = round(100*row['escape_s']/max(.1,duration-prior))


def compare(before,after,mode='blue'):
    if mode not in ('blue','gold'):
        raise ValueError(mode)
    gold = mode=='gold'
    names = [before,after]
    sets = [read(label) for label in names]
    # Regression checks for the revised Mustang pursuit controller.
    updated = sets[1]
    assert all(float(row['close_s'])==0 for (d,p),row in updated.items() if d>=200)
    assert float(updated[8000,'Level']['seen_s'])>1
    assert float(updated[8000,'Level']['first_s'])<300
    if gold:
        for data in sets:
            for row in data.values():
                gold_metrics(row)
        assert updated[350,'Level']['escape_s']>30
    else:
        assert all(float(updated[5000,p]['blue_s'])>180 for p in PROFILES)
    image = Image.new('RGB',(1320,1000),'#f4f6f8')
    canvas = ImageDraw.Draw(image)
    def label(x,y,value,size=20,bold=False,color='#183451',anchor='mm'):
        face = 'segoeuib' if bold else 'segoeui'
        font = ImageFont.truetype('C:/Windows/Fonts/'+face+'.ttf',size)
        canvas.text((x,y),str(value),font=font,fill=color,anchor=anchor)
    label(48,50,'Gold   /   Time clear after first pursuit' if gold else 'Blue   /   Time in scoring range',36,True,anchor='lm')
    label(48,102,'Share of remaining flight beyond 500 m after Blue first enters the 180-500 m band' if gold else
          'Share of flight at 180-500 m separation    |    120 s through 2 km    |    360 s from 3 km',22,anchor='lm')
    colors = ['#ebedf0','#f3cbb0','#f5e5ad','#ade2d7','#4baaa4','#075e69']
    for i,title in enumerate(['0%','1-24%','25-49%','50-74%','75-94%','95-100%']):
        x = 50+202*i
        canvas.rounded_rectangle((x,143,x+30,169),5,colors[i])
        label(x+42,156,title,18,anchor='lm')
    for j,data in enumerate(sets):
        x = 165+j*558
        label(x+261,215,['Original','Revised'][j],25,True)
        for k,p in enumerate(PROFILES):
            label(x+65+131*k,258,p,19,True)
        for i,d in enumerate(RANGES):
            y = 305+51*i+(12 if d>=3000 else 0)
            if not j:
                label(143,y,f'{d:,} m',19,True,anchor='rm')
            for k,p in enumerate(PROFILES):
                row = data[d,p]
                value = (row['escape_pct'] or 0) if gold else round(100*float(row['blue_s'])/int(row['duration']))
                bucket = sum(value>=edge for edge in [1,25,50,75,95])
                left = x+k*131
                canvas.rounded_rectangle((left,y-22,left+126,y+22),6,colors[bucket])
                text = f'{value}%' if row['seen_s'] else 'Unseen'
                if gold and row['seen_s'] and not row['first_s']:
                    text = 'Never in'
                label(left+63,y,text,20,True,
                      'white' if bucket==5 else '#102f43')
    label(48,940,'P-51 vs P-51    /    Nominal initial separation at left. Unseen means no sensor contact.',19,anchor='lm')
    label(48,973,'Low starts slower and below. Crossing starts faster and above. Away starts angled off course.',18,anchor='lm')
    prefix = 'Gold' if gold else 'Range'
    image.save(BASE/(prefix+'Heatmap.png'))
    with (BASE/(prefix+'Comparison.csv')).open('w',newline='') as f:
        out = csv.writer(f)
        out.writerow(['series',*next(iter(sets[0].values())), 'first_chapter'])
        for d,p in sets[0]:
            stem = f'{d:04}-{p}'
            assert (BASE/before/(stem+'.xml')).read_bytes()==(BASE/after/(stem+'.xml')).read_bytes()
            for name,data in zip(names,sets):
                out.writerow([name,*data[d,p].values(),f'{name}/{stem}-1.simrec'])
            a,b = (float(data[d,p]['gold_s' if gold else 'blue_s']) for data in sets)
            if abs(a-b)>.1:
                print(stem,a,b,round(b-a,1))


if __name__=='__main__':
    compare(*sys.argv[1:])
