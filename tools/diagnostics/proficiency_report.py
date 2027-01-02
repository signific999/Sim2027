"""Matched Blue/Gold aircraft swaps, paired scores and separation checks."""
import csv
import sys
from statistics import mean
from PIL import Image, ImageDraw, ImageFont
from proficiency_trials import BASE, STARTS, SETS, PAIRS

def read(name):
    folder=BASE/name
    with (folder/'Scores.csv').open() as f:
        rows={row['case']:row for row in csv.DictReader(f)}
    assert len(rows)==72
    for stem,row in rows.items():
        assert (folder/(stem+'-1.simrec')).stat().st_size>100000
        assert 'Verified ' in (folder/(stem+'.log')).read_text()
        assert float(row['duration'])==120
    return rows

def report(labels):
    series=[read(label) for label in labels]
    with (BASE/'ProficiencyComparison.csv').open('w',newline='') as f:
        writer=csv.writer(f)
        writer.writerow(['series',*next(iter(series[0].values())),'change_s','recording'])
        for key,row in series[0].items():
            for name,batch in zip(labels,series):
                assert (BASE/name/(key+'.xml')).read_bytes()==(BASE/labels[0]/(key+'.xml')).read_bytes()
                writer.writerow([name,*batch[key].values(),round(float(batch[key]['blue_s'])-float(row['blue_s']),2),
                                 f'{name}/{key}-1.simrec'])
    for name,batch in zip(labels,series):
        rows=list(batch.values())
        print(name,'Mean seconds',round(mean(float(r['blue_s']) for r in rows),2),
              'Entries',sum(bool(r['first_s']) for r in rows),'Too close',sum(float(r['close_s'])>0 for r in rows),
              'Nearest',min(float(r['nearest_m']) for r in rows),
              'Wins',sum(2*float(r['blue_s'])+float(r['close_s'])>120 for r in rows))
    img=Image.new('RGB',(1280,920),'#f2f5f8')
    draw=ImageDraw.Draw(img)
    def text(x,y,s,size=23,bold=False,anchor='lm',color='#122f46'):
        face='segoeuib' if bold else 'segoeui'
        draw.text((x,y),str(s),font=ImageFont.truetype('C:/Windows/Fonts/'+face+'.ttf',size),anchor=anchor,fill=color)
    draw.rectangle((0,0,1280,142),'#122f46')
    text(48,48,'Blue   /   Aircraft proficiency',39,True,color='white')
    text(48,104,'Mean seconds in the 180–500 m band per 120 s flight    •    Three pilot pairings per cell',23,color='#bee6ec')
    for j,label in enumerate(['Blue','Gold','350 m level','750 m crossing','1,500 m low','All starts']):
        text([52,175,412,648,884,1120][j],188,label,23,True,'lm' if j<2 else 'mm')
    for i,(b,g) in enumerate(dict.fromkeys((r['blue'],r['gold']) for r in series[0].values())):
        y=248+65*i+(22 if i>=4 else 0)
        text(52,y,b,24,True)
        text(175,y,g)
        for j,profile in enumerate([p for _,p in STARTS]+[None]):
            x=412+236*j
            keys=[k for k,r in series[0].items() if (r['blue'],r['gold'])==(b,g) and (profile is None or r['profile']==profile)]
            assert len(keys)==len(PAIRS)*(1 if profile else 3)
            a,z=[mean(float(batch[k]['blue_s']) for k in keys) for batch in (series[0],series[-1])]
            fill='#efc4ae' if z<a-.05 else ['#e1e7ec','#c4e6e2','#87cec5','#43b2a8'][min(3,int((z-a+0.1)/20))]
            draw.rounded_rectangle((x-111,y-28,x+111,y+28),6,fill)
            text(x,y,f'{a:.1f}   →   {z:.1f}',23,True,'mm')
    text(48,812,'Original → revised    /    Deeper teal means more time gained. Peach marks a decrease.',22,True)
    text(48,862,'Propeller starts use 120 m/s at 3,500 m. Jet starts use 205 m/s at 4,500 m. Compare within each group.',21)
    img.save(BASE/'Proficiency.png')

if __name__=='__main__':
    report(sys.argv[1:])
