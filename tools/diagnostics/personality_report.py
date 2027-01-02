"""Compare verified range matrices. Usage: personality_report.py GoldRange PilotSeed17 PilotSeed83"""
import csv
import re
import statistics
import sys
from PIL import Image, ImageDraw, ImageFont
from range_trials import BASE, RANGES, PROFILES, PERSONALITIES

HZ = 60
BAND, CLEAR, CLOSE = 'In range', 'Clear', 'Too close'


def segments(log, duration, distance):
    """Reconstruct referee intervals on the simulator clock across recording boundaries."""
    chapters = log.split('Recording ')[1:]
    if 120*len(chapters) != duration:
        raise ValueError('Missing recording chapter')
    # Only 100 m starts can begin in the neutral zone. An initial band
    # entry on the very first tick replaces CLEAR at time zero.
    state = CLOSE if distance==100 else CLEAR
    start = 0
    for i, chapter in enumerate(chapters):
        if 'Verified ' not in chapter:
            raise ValueError('Unverified recording')
        trial = re.search(r'^Trial (.*)$', chapter, re.M)[1].split()
        first, end_range = float(trial[1]), float(trial[8])
        # Events describe the state AFTER a physics step. Scores include that step.
        events = [(float(t), s) for t,s in re.findall(
            r'^Event ([\d.]+) s .*?\| (Clear|Too close|In range)$', chapter, re.M)]
        if first>0:
            events.append((first, BAND))
        events.append((120, CLOSE if end_range<180 else CLEAR if end_range>500 else BAND))
        for time, next_state in sorted(events):
            tick = 120*HZ*i + round(HZ*time)-1
            if state != next_state:
                if tick>start:
                    yield start/HZ, tick/HZ, state
                state, start = next_state, tick
    yield start/HZ, duration, state


def metrics(row, spans):
    holds, escapes, returns = [], [], []
    clear = 0
    for start, stop, state in spans:
        if state==BAND:
            if len(escapes)>len(returns):
                returns.append(start-escapes[-1])
            holds.append(stop-start)
        elif state==CLEAR and holds:
            escapes.append(start)
            clear += stop-start
    # Check independently against integrated scores to catch timing or parsing drift.
    neutral = sum(b-a for a,b,s in spans if s==CLOSE)
    if abs(sum(holds)-float(row['blue_s']))>.011 or abs(neutral-float(row['close_s']))>.011:
        raise ValueError(f"Timeline disagrees with referee: {row['range_m']} {row['profile']}")
    duration = int(row['duration'])
    return dict(gold_s=round(duration-neutral-sum(holds),2),
                first_hold_s=round(holds[0],2) if holds else None,
                longest_hold_s=round(max(holds),2) if holds else None,
                clear_after_entry_s=round(clear,2) if holds else None,
                escapes=len(escapes), recoveries=len(returns),
                escape_times_s=' '.join(f'{t:.2f}' for t in escapes),
                recovery_delays_s=' '.join(f'{t:.2f}' for t in returns),
                unfinished_recovery_s=round(duration-escapes[-1],2) if len(escapes)>len(returns) else None)


def load(label):
    folder = BASE/label
    with (folder/'Scores.csv').open() as f:
        rows = list(csv.DictReader(f))
    if sorted((int(r['range_m']),r['profile']) for r in rows)!=sorted((d,p) for d in RANGES for p in PROFILES):
        raise ValueError(f'Incomplete matrix in {folder}')
    for r in rows:
        stem = f"{int(r['range_m']):04}-{r['profile']}"
        duration = int(r['duration'])
        spans = list(segments((folder/(stem+'.log')).read_text(),duration,int(r['range_m'])))
        for i in range(1,1+duration//120):
            if not (folder/f'{stem}-{i}.simrec').is_file():
                raise FileNotFoundError(f'{folder}/{stem}-{i}.simrec')
        r.update(series=label, **metrics(r,spans), first_chapter=f'{label}/{stem}-1.simrec')
        if stem=='5000-Level':
            example = spans
    return rows,example


def summary(rows):
    entered = [r for r in rows if r['first_s']]
    def median(values):
        values = list(map(float,values))
        return f'{statistics.median(values):.1f} s' if values else '—'
    def count(key):
        return sum(r[key] for r in rows)
    return {
        'Gold wins': f"{sum(r['gold_s']>float(r['blue_s']) for r in rows)} / {len(rows)}",
        'Blue reached the band': f'{len(entered)} / {len(rows)}',
        'Median time to first entry': median(r['first_s'] for r in entered),
        'Median longest hold': median(r['longest_hold_s'] for r in entered),
        'Gold escaped at least once': f"{sum(r['escapes']>0 for r in entered)} / {len(entered)}",
        'Blue recoveries / escapes': f"{count('recoveries')} / {count('escapes')}",
        'Median completed recovery': median(t for r in rows for t in r['recovery_delays_s'].split()),
        'Still clear at finish after escape': count('escapes')-count('recoveries'),
    }


def draw(labels, summaries, examples, batches):
    seeded = [r for rows in batches for r in rows if r.get('blue_personality')]
    image = Image.new('RGB',(1440,1320 if seeded else 1000),'#f3f6fa')
    canvas = ImageDraw.Draw(image)
    ink, muted = '#112f47','#496177'
    colors = {BAND:'#176aad', CLEAR:'#e5a832', CLOSE:'#b6424e'}
    def text(x,y,value,size=23,bold=False,color=ink,anchor='lm'):
        font = ImageFont.truetype('segoeuib.ttf' if bold else 'segoeui.ttf',size)
        canvas.text((x,y),str(value),font=font,fill=color,anchor=anchor)
    canvas.rectangle((0,0,1440,123),ink)
    text(55,43,'Pursuit and evasion',40,True,'white')
    text(56,91,'48 matched starts per series    /    P-51 vs P-51    /    Blue scores at 180–500 m, Gold beyond 500 m',22,False,'#d1e4ef')
    for j,name in enumerate(labels):
        text(650+294*j,166,name,26,True,ink,'mm')
    for i,key in enumerate(summaries[0]):
        y = 218+i*47
        if i%2==0:
            canvas.rounded_rectangle((42,y-23,1398,y+23),6,'white')
        text(56,y,key)
        for j,stats in enumerate(summaries):
            text(650+294*j,y,stats[key],23,True,ink,'mm')
    text(56,604,'Entry and hold medians include flights with an entry. Recovery times exclude unfinished intervals.',21,False,muted)
    text(56,678,'5 km level start',28,True)
    for j,(key,color) in enumerate(colors.items()):
        x = 720+220*j
        canvas.rectangle((x,668,x+24,688),color)
        text(x+34,678,key,21)
    for i,spans in enumerate(examples):
        y = 735+i*53
        text(56,y,labels[i],22,True)
        for a,b,s in spans:
            canvas.rectangle((260+a*3,y-16,260+b*3,y+16),colors[s])
    for sec in range(0,361,60):
        x = 260+sec*3
        canvas.line((x,717,x,867),'white',2)
        text(x,894,f'{sec//60}:00',21,False,muted,'mm')
    text(56,952,'Each two-minute recording continues the same flight. Initial clear time counts toward Gold’s score only.',20,False,muted)
    if seeded:
        canvas.line((56,990,1384,990),'#ccd8df',2)
        text(56,1033,'Blue wins / starts by personality',28,True)
        text(56,1090,'Blue pilot',21,True,muted)
        for j,trait in enumerate(PERSONALITIES):
            text(369+221*j,1090,'Gold · '+trait,21,True,muted,'mm')
        for i,blue in enumerate(PERSONALITIES):
            y = 1142+57*i
            text(56,y,blue,22,True)
            for j,gold in enumerate(PERSONALITIES):
                group = [r for r in seeded if r['blue_personality']==blue and r['gold_personality']==gold]
                wins = sum(float(r['blue_s'])>r['gold_s'] for r in group)
                x = 369+221*j
                shade = int(100*wins/len(group)) if group else 0
                canvas.rounded_rectangle((x-104,y-24,x+104,y+24),6,(232-shade,242-shade//2,251-shade//4))
                text(x,y,f'{wins} / {len(group)}' if group else '—',24,True,ink,'mm')
        text(980,1090,f'{len(seeded)} seeded flights',23,True)
        for i,line in enumerate(['Each cell groups both pilots’ traits.',
                                 'Starting distances and headings',
                                 'vary across the small samples.',
                                 'The comparisons mix personality',
                                 'effects with starting conditions.']):
            text(980,1138+i*33,line,20,False,muted)
    image.save(BASE/'PersonalityReport.png')


def main(labels):
    if len(labels)!=3:
        raise ValueError('Expected three series names')
    batches, examples = zip(*(load(name) for name in labels))
    summaries = [summary(rows) for rows in batches]
    for name, stats in zip(labels,summaries):
        print(name,stats)
    with (BASE/'PersonalityComparison.csv').open('w',newline='') as f:
        fields = ['series']+sorted(set().union(*(rows[0] for rows in batches))-{'series'})
        writer = csv.DictWriter(f,fieldnames=fields)
        writer.writeheader()
        for rows in batches:
            writer.writerows(rows)
    draw(labels,summaries,examples,batches)


if __name__=='__main__':
    main(sys.argv[1:])
