"""Build deterministic Earth camera sweeps and compare two --earth-route runs."""
import argparse, csv, json, math, statistics
from pathlib import Path

ROOT = Path('build-earth')
SLC = (-111.977,40.788)
OAHU = (-157.922,21.316)
ALTITUDES = (100,150,200,249,250,251,400,650,1000,2000,10000,35786)


def unit(lon,lat):
    a,b = map(math.radians,(lon,lat))
    return math.cos(a)*math.cos(b), math.sin(a)*math.cos(b), math.sin(b)


def point(p):
    x,y,z = p
    return math.degrees(math.atan2(y,x)), math.degrees(math.atan2(z,math.hypot(x,y)))


def arc(a,b,t):
    u,v = unit(*a),unit(*b)
    angle=math.acos(max(-1,min(1,sum(i*j for i,j in zip(u,v)))))
    return point([math.sin((1-t)*angle)*i+math.sin(t*angle)*j for i,j in zip(u,v)])


def orbit(t,alt):
    # Circular two-body reference in a rotating Earth frame. Start above SLC.
    radius=6371000+alt
    phase=t*math.sqrt(3.986004418e14/radius**3)
    x,y,z=unit(*SLC)
    lng=math.radians(SLC[0])
    a,b=math.cos(phase),math.sin(phase)
    lon,lat=point((a*x-b*math.sin(lng),a*y+b*math.cos(lng),a*z))
    return (lon-t*360/86164.09+180)%360-180,lat


def routes(suite):
    # Seconds are replay time, independent of rendering throughput.
    for i in range(32):
        yield 'warm',*SLC,2400,87,-16,18,1,0,int(i==31)
    if suite=='windows':
        # Move in page units, then reverse over the same positions. Fix
        # solar and animation time for comparisons against a cold reload.
        moves=[(0,0),(2,0),(4,0),(8,0),(8,4),(12,4),(16,4),(16,-4)]
        for x,y in moves+moves[-2::-1]:
            yield 'window',SLC[0]+x*.116/32,SLC[1]+y*.060/22,1520,95,-60,20,1,10,2
        yield 'drop',*SLC,400000,95,-60,20,1,10,2
        yield 'reload',*SLC,1520,95,-60,20,1,10,2
        return
    if suite=='forecast':
        # Lateral entry across each regional boundary, then a straight
        # accelerated drop. The scheduler has no access to future rows.
        for site in (OAHU,SLC):
            for j in range(181):
                t=j/180
                x,y=arc((site[0]+8,site[1]+1),site,1-(1-t)**2)
                yield 'inbound',x,y,2500+397500*(1-t)**3,270,-45,20,1,j/60,int(j in (0,90,150,180)),6
            yield 'settled',*site,2500,270,-45,20,1,4,2
        for site in (OAHU,SLC):
            for j in range(121):
                yield 'fast',*site,2500+397500*(1-j/120)**4,90,-40,20,1,j/60,int(j in (0,60,120)),5
            yield 'settled',*site,2500,90,-40,20,1,2,2
        # Reverse an initial dive before reaching regional detail.
        for j in range(81):
            yield 'abort',*OAHU,400000-6000*min(j,80-j),90,-90,20,1,j/60,int(j==40),3
        yield 'settled',*OAHU,400000,90,-90,20,1,2,2
        return
    if suite=='approach':
        # Let asynchronous I/O progress for at least 10 seconds per descent.
        # Include runway, shoreline and island edges at constant resolution.
        for site in (OAHU,SLC):
            for i in range(501):
                yield 'paced',*site,2500+397500*(1-i/500)**4,90,-40,20,1,i/50,int(i in (0,250,450,500)),20
            yield 'settled',*site,2500,90,-40,20,1,10,2
            x,y=site
            for dx,dy in ((0,0),(.001,0),(.004,.002),(-.01,-.01)):
                yield 'surface',x+dx,y+dy,1400 if site==SLC else 130,110,-25,20,1,11,2
        return
    for km in (ALTITUDES if suite=='matrix' else (400,)):
        count=120 if suite=='matrix' else 40
        for reverse in (False,True):
            a,b=(OAHU,SLC) if reverse else (SLC,OAHU)
            for i in range(-4,count+5):
                t=i/count
                yield ('east' if reverse else 'west')+str(km),*arc(a,b,t),km*1000,65 if reverse else 245,-90,20,1,600*t+60,int(i in (0,count//2,count))
    if suite!='quick':
        for alt in (200000,400000,650000):
            for i in range(241):
                yield 'circular',*orbit(i*24,alt),alt,90,-38,18,1,i*24,int(i%60==0)
        for site in (SLC,OAHU):
            for hour in (6,19,26):
                for i in range(100):
                    yield 'zoom',*site,400000,0,-90,hour,1+60*math.sin(math.pi*i/99)**2,i/60,int(i in (0,50,99))
        for a,b in [((179,25),(-179,25)),((0,86),(180,86)),(OAHU,(-155.3,19.7)),(SLC,(-111.65,40.23))]:
            for i in range(101):
                yield 'cross',*arc(a,b,i/100),150000,170,-24,19,1,i,int(i%50==0)
    for site in (OAHU,SLC):
        for i in range(120):
            yield 'descent',*site,2500+397500*(1-i/119)**4,90,-40,20,1,i,int(i in (0,50,119))
        for i in range(120):
            yield 'approach',*site,2500,90,-40,20,1,120+i/60,int(i==119)
        yield 'settled',*site,2500,90,-40,20,1,122,2


def global_height(grid,lon,lat):
    # Independent bilinear check of the raw 30-sample/degree base grid.
    # It intentionally excludes lakes, grading and all regional surveys.
    import struct
    u=(float(lon)+180)*30-.5
    v=max(0,min(5399,(90-float(lat))*30-.5))
    x,y=math.floor(u),math.floor(v)
    height=0
    for j,wy in enumerate((1-(v-y),v-y)):
        for i,wx in enumerate((1-(u-x),u-x)):
            offset=2*(min(y+j,5399)*10800+(x+i)%10800)
            height+=struct.unpack_from('<h',grid,offset)[0]*wx*wy
    return height


def compare():
    from PIL import Image,ImageChops,ImageStat
    dirs=[ROOT/'classic',ROOT/'shared']
    logs=[list(csv.DictReader((d/'frames.csv').open())) for d in dirs]
    if any(None in row.values() for rows in logs for row in rows):
        raise ValueError('Truncated replay')
    if not logs[0] or len(logs[0])!=len(logs[1]):
        raise ValueError('Incomplete replay pair')
    result={}
    for d,rows in zip(dirs,logs):
        measured=[r for r in rows if r['case'] not in ('warm','settled','surface')]
        result[d.name]={}
        for key in ('stream_ms','frame_ms','gpu_ms','local_mib'):
            x=sorted(float(r[key]) for r in measured)
            result[d.name][key]=[round(x[math.ceil(len(x)*p)-1],4) for p in (.5,.95,.99,.999,1)]
        if 'completion_ms' in measured[0]:
            worst=max(measured,key=lambda r:float(r['frame_ms']))
            result[d.name]['worst_frame']={key:worst[key] for key in
                ('frame','case','alt','frame_ms','stream_ms','camera_ms','record_ms',
                 'submit_ms','completion_ms','gpu_ms','regional_job','optical_job','dem_job')}
            result[d.name]['frames_over_25ms']=sum(float(r['frame_ms'])>25 for r in measured)
    shared=logs[1]
    if any(r['case']=='abort' for r in shared):
        end=shared[-1]
        if (int(end['island_skip'])!=-1 or int(end['utah_skip'])!=5
                or int(end['windows'])!=0 or int(end['regional_job'])!=0):
            raise ValueError('Aborted descent retained regional imagery')
    for r in shared:
        if 'completion_ms' not in r:
            continue
        accounted=sum(float(r[k]) for k in ('stream_ms','camera_ms','record_ms','submit_ms','completion_ms'))
        if abs(accounted-float(r['frame_ms']))>.01:
            raise ValueError('Incomplete CPU timing at '+r['frame'])
    captures=[]
    errors=0
    remote=[]
    for d,rows in zip(dirs,logs):
        result[d.name]['settle_ms']=[round(float(r['settle_ms']),2) for r in rows if r['capture']=='2']
        result[d.name]['max_windows']=max(int(r['windows']) for r in rows)
        result[d.name]['discarded']=int(rows[-1]['discarded'])
        for key in ('pages_uploaded','pages_copied'):
            if key in rows[-1]:
                result[d.name][key]=int(rows[-1][key])
        if 'patch_active' in rows[-1]:
            result[d.name]['inactive_frames']=sum(r['patch_active']=='0' for r in rows)
    if any(r['case']=='window' for r in logs[1]):
        windows=[r for r in logs[1] if r['case']=='window']
        if any(int(r['windows']) for r in windows):
            if int(windows[-1]['pages_copied'])==0:
                raise ValueError('No overlapping pages were reused on the window route')
            if int(logs[1][-2]['windows']) or not int(logs[1][-1]['windows']):
                raise ValueError('Optical pages failed to evict or reload')
            first=dirs[1]/(windows[0]['frame']+'.rgba')
            last=dirs[1]/(logs[1][-1]['frame']+'.rgba')
            returned=dirs[1]/(windows[-1]['frame']+'.rgba')
            def delta(a,b):
                images=[Image.frombytes('RGBA',(1280,720),f.read_bytes()).convert('RGB') for f in (a,b)]
                return round(statistics.mean(ImageStat.Stat(ImageChops.difference(*images)).mean),4)
            result['return_vs_reload']=delta(returned,last)
            result['initial_vs_reload']=delta(first,last)
            if result['return_vs_reload']>result['initial_vs_reload']+0.5:
                raise ValueError('Retained imagery differs from cold reload')
    for a,b in zip(*logs):
        if any(a[k]!=b[k] for k in ('frame','case','lon','lat','alt','zoom','capture')):
            raise ValueError('Camera mismatch')
        if abs(float(a['ground'])-float(b['ground']))>.05 or a['wet']!=b['wet']:
            # An orbital subpoint is a surface probe, not a contact test.
            # Report all differences including asynchronous DEM residency.
            if min(float(a['alt']),float(b['alt']))<50000 or a['capture']=='2':
                errors+=1
            else:
                remote.append([int(a['frame']),a['case'],float(a['ground']),float(b['ground']),a['wet'],b['wet']])
        if a['capture']=='0':continue
        n=a['frame']
        frames=[]
        for d in dirs:
            im=Image.frombytes('RGBA',(1280,720),(d/(n+'.rgba')).read_bytes()).convert('RGB')
            im.save(d/(n+'.png'))
            frames.append(im)
        diff=ImageChops.difference(*frames)
        diff.point(lambda x:min(255,x*5)).save(ROOT/('diff'+n+'.png'))
        captures.append([n,a['case'],round(statistics.mean(ImageStat.Stat(diff).mean),3)])
    result['contact_mismatches']=errors
    result['orbital_probe_mismatches']=len(remote)
    if remote and 'patch_active' in logs[1][0]:
        import mmap
        differences=[]
        with Path('data/base.bin').open('rb') as src, mmap.mmap(src.fileno(),0,access=mmap.ACCESS_READ) as grid:
            for frame,_,_,level,_,_ in remote:
                sample=logs[1][frame]
                if sample['patch_active']=='0':
                    differences.append(abs(level-global_height(grid,sample['lon'],sample['lat'])))
        result['orbital_deltas_with_inactive_patch']=len(differences)
        result['inactive_matches_raw_base']=sum(e<=.05 for e in differences)
        result['inactive_max_raw_base_difference_m']=max(differences,default=0)
    result['orbital_water_mismatches']=sum(a!=b for _,_,_,_,a,b in remote)
    result['max_orbital_delta_m']=max((abs(a-b) for _,_,a,b,_,_ in remote),default=0)
    (ROOT/'orbital_probes.json').write_text(json.dumps(remote))
    result['captures']=captures
    result['frames']=len(logs[0])
    result['shared_policy_mib']=max(float(r.get('policy_mib') or 0) for r in logs[1])
    result['checkpoints']=[dict(frame=r['frame'],case=r['case'],lon=r['lon'],lat=r['lat'],
        alt=r['alt'],zoom=r['zoom'],wait_ms=round(float(r['settle_ms']),2),
        utah_skip=r['utah_skip'],island_skip=r['island_skip']) for r in logs[1] if r['capture']!='0']
    (ROOT/'comparison.json').write_text(json.dumps(result,indent=2))
    (ROOT/'comparison.html').write_text("""<!doctype html><meta charset=utf-8>
<title>Earth renderer comparison</title><style>body{background:#13181d;color:#ecebe7;font:16px system-ui;max-width:1280px;margin:3vh auto}div{position:relative}img,input{width:100%}#left{position:absolute;left:0}select,button{padding:8px;background:#294454;color:white}pre{white-space:pre-wrap}</style>
<h1>Earth | Classic / Shared</h1><select id="pick"></select> <button id="toggle">Show difference x5</button>
<p id="label"></p><div><img id="right"><img id="left"></div><input type="range" id="slide">
<p>p50 / p95 / p99 / p99.9 / maximum</p><pre id="stats"></pre><script>
const data="""+json.dumps(result)+""";
const $=id=>document.getElementById(id);let heat=false;
for(const [n,name,err] of data.captures)$('pick').add(new Option(name+' | '+n+' | mean difference '+err,n));
function paint(){let n=$('pick').value;
const row=data.checkpoints.find(r=>r.frame===n);
$('label').textContent=(heat?'Amplified difference':'Classic left / Shared right')+' | '+row.lat+', '+row.lon+' | '+row.alt+' m | zoom '+row.zoom+' | detail wait '+row.wait_ms+' ms';
$('right').src=heat?'diff'+n+'.png':'shared/'+n+'.png';$('left').src='classic/'+n+'.png';$('left').style.clipPath='inset(0 '+(100-$('slide').value)+'% 0 0)';$('left').hidden=heat;$('toggle').textContent=heat?'Compare':'Show difference x5'}
$('pick').onchange=$('slide').oninput=paint;$('toggle').onclick=()=>{heat=!heat;paint()};paint();
const {captures,checkpoints,...summary}=data;
$('stats').textContent=JSON.stringify(summary,null,2)</script>""",encoding="utf8")
    print({k:v for k,v in result.items() if k not in ('captures','checkpoints')})
    print('Settled image differences', [r for r in captures if r[1]=='settled'])
    if errors:raise SystemExit('Contact parity failed')


def repeatability(paths):
    runs=[]
    for path in paths:
        with path.open() as f:
            rows=list(csv.DictReader(f))
        if not rows or any(None in row.values() for row in rows):
            raise ValueError(f'Incomplete telemetry in {path}')
        runs.append(rows)
    a,b=runs
    if len(a)!=len(b):
        raise ValueError('Different frame counts')
    mismatches=[]
    maximum=0
    for p,q in zip(a,b):
        if any(p[key]!=q[key] for key in ('frame','case','lon','lat','alt','zoom','capture')):
            raise ValueError('Camera mismatch at frame '+p['frame'])
        delta=abs(float(p['ground'])-float(q['ground']))
        if not math.isfinite(delta):
            raise ValueError('Invalid elevation at frame '+p['frame'])
        maximum=max(maximum,delta)
        if delta>.05 or p['wet']!=q['wet']:
            mismatches.append([p['frame'],p['case'],delta,p['wet'],q['wet']])
    report=dict(frames=len(a),max_delta_m=maximum,differences=mismatches)
    (ROOT/'repeatability.json').write_text(json.dumps(report,indent=2))
    print(len(a),'frames, maximum elevation difference',maximum,'m, mismatches',len(mismatches))
    if mismatches:
        raise SystemExit('Surface repeatability failed')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('action',choices=['quick','matrix','approach','windows','forecast','compare','repeat'])
    parser.add_argument('--logs',nargs=2,type=Path)
    args=parser.parse_args()
    if args.action=='repeat':
        if not args.logs:parser.error('repeat requires --logs FIRST.csv SECOND.csv')
        repeatability(args.logs)
    elif args.action=='compare':compare()
    else:
        ROOT.mkdir(exist_ok=True)
        with (ROOT/'earth.route').open('w') as out:
            for row in routes(args.action):print(*row,file=out)
