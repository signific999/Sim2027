"""Recheck the original Swiss bridge-near steep runs at unchanged map stations.

Supply --before with an archived swiss_road_audit flags.csv, *-spans.json
and swiss/*/roads.bin and roadside.bin from that same baseline. --after
selects the new road pack root. The DEM and cached OSM extract are shared.
Run from the repository root. See the generated report for scope.
"""
import argparse
from collections import defaultdict, Counter
import csv
import gzip
import heapq
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'scenery'))
from swiss_road_audit import CACHE, TAGS, LIMITS, MAJOR, Survey, deck_faces, decks, layouts, measure, sample_line
import shapely as sh


def nearby(rows):
    return [r for r in rows if float(r['nearest_deck_end_m'] or 'inf')<=75
            and float(r['run_max_grade_pct'])>LIMITS[0]]


def key(row):
    return int(row['node_a']), int(row['node_b'])


def network(s, selected, tags):
    # Only OSM nodes connect roads. Never join geometrically crossing
    # ways, e.g. Eyenweg and the Goldswil viaduct.
    focus={key(r) for _,r in selected}
    streets=defaultdict(list)
    spans=[]
    edges=defaultdict(list)
    with gzip.open(CACHE/(s.city+'.gz'), 'rt') as src:
        for line in src:
            if not line.startswith('["street"'):
                continue
            _,kind,_,name,ref,_,_,layer,pts,_=json.loads(line)
            if len(pts)<2: continue
            nodes=[p[0] for p in pts]
            pair=tuple(sorted((nodes[0],nodes[-1])))
            xy=(np.asarray(pts)[:,1:]-s.origin)*s.scale
            if pair in tags:
                if kind.removesuffix('_link') in MAJOR or kind=='unclassified':
                    spans.append((name or ref, nodes, sh.LineString(xy), tags[pair]))
                continue
            if layer not in ('0',''): continue
            lengths=np.linalg.norm(np.diff(xy,axis=0),axis=1)
            if pair in focus:
                streets[pair].append((nodes,xy,np.r_[0,np.cumsum(lengths)]))
            for a,b,d in zip(nodes,nodes[1:],lengths):
                edges[a].append((b,d))
                edges[b].append((a,d))
    return streets,spans,edges


def route_lengths(edges, starts, limit=150.):
    queue=[(0.,n) for n in starts]
    heapq.heapify(queue)
    distance={}
    while queue:
        d,n=heapq.heappop(queue)
        if n in distance or d>limit: continue
        distance[n]=d
        for adj,length in edges.get(n,()):
            if adj not in distance and d+length<=limit:
                heapq.heappush(queue,(d+length,adj))
    return distance


def relation(point, nodes, xy, stations, reports, tagged, edges, mesh):
    # A cooked deck can cover multiple consecutive or parallel OSM ways.
    # Match by name/ref and require most of each tagged line inside the
    # actual deck corridor. Merged lanes use the wider cooked half-width.
    name,width,path=min(reports,key=lambda r:min(
        np.linalg.norm(point-np.asarray(r[2][i][:2])) for i in (0,-1)))
    footprint=sh.LineString(np.asarray(path)[:,:2]).buffer(width)
    alt=''
    starts=set()
    ids=[]
    for label,refs,line,(tags,way) in tagged:
        if label!=name or line.length<=0: continue
        if line.intersection(footprint).length >= .8*line.length:
            starts.update((refs[0],refs[-1]))
            ids.append(way)
            if not name and tags.get('alt_name'): alt=tags['alt_name']
    if not starts: raise ValueError(f'Cannot trace deck {name} to tagged ways')
    road=sh.LineString(xy)
    target=road.project(sh.Point(point))
    lengths=route_lengths(edges,starts)
    distance=min(abs(st-target)+lengths.get(n,np.inf) for n,st in zip(nodes,stations))
    if starts.intersection(nodes): status='direct'
    elif distance<=150: status='linked'
    elif len(mesh.query(road.intersection(footprint),predicate='intersects')): status='overlap'
    else: status='nearby'
    return dict(connection=status, deck=name or alt,
                bridge_ways=' '.join(map(str,sorted(ids))),
                network_m=round(distance,1) if distance<=150 else '')


def original_run(s,row,point,candidates,mesh):
    for nodes,xy,stations in candidates:
        samples=sample_line(xy,5.)
        batch=[(None,stations[-1],samples)]
        _,centres,run,values,_,valid=measure(s,batch,mesh)
        gap=np.linalg.norm(centres-point,axis=1)
        i=gap.argmin()
        if gap[i]>.02: continue
        bad=valid & (values>LIMITS).any(axis=1)
        if not bad[i]: continue
        lo=hi=i
        while lo and bad[lo-1]:lo-=1
        while hi+1<len(bad) and bad[hi+1]:hi+=1
        indices=slice(lo,hi+1)
        previous=values[indices].max(axis=0)
        if abs(run[indices].sum()-float(row['run_m']))>.051: continue
        if not np.allclose(previous,[float(row['run_max_'+k]) for k in
                           ('grade_pct','cross_pct','change_pp')],atol=.0051): continue
        return nodes,xy,stations,batch,indices,previous
    raise ValueError(f'Cannot reconstruct baseline run {row}')


def review(args):
    with (args.before/'flags.csv').open(encoding='utf8') as f:
        sites=nearby(csv.DictReader(f))
    with TAGS.open(encoding='utf8') as f:
        tags={tuple(sorted((a,b))):(t,w) for a,b,t,w in map(json.loads,f)}
    findings=[]
    for layout in layouts():
        pack=Path(layout[-1]).name
        selected=[(i,r) for i,r in enumerate(sites,1) if r['pack']==pack]
        if not selected or (args.only and args.only!=pack): continue
        before=Survey(layout,args.before,args.dem)
        after=Survey(layout,args.after,args.dem)
        reports=json.loads((args.before/(pack+'-spans.json')).read_text())
        streets,tagged,edges=network(before,selected,tags)
        mesh=decks(args.before/layout[-1]/'roadside.bin')
        previous=deck_faces(args.before/layout[-1]/'roadside.bin')
        current=deck_faces(args.after/layout[-1]/'roadside.bin')
        if not np.array_equal(current[:len(previous)],previous):
            raise ValueError('Original deck geometry changed')
        added=current[len(previous):]
        for i,row in selected:
            point=(np.array([float(row['lon']),float(row['lat'])])-before.origin)*before.scale
            nodes,xy,station,batch,where,old=original_run(before,row,point,streets[key(row)],mesh)
            link=relation(point,nodes,xy,station,reports,tagged,edges,mesh)
            terrain=measure(after,batch,mesh)[3][where].max(axis=0)
            now=measure(after,batch,mesh,added)[3][where].max(axis=0)
            entry=dict(site=i,**{k:row[k] for k in ('pack','name','class','node_a','node_b',
                       'lon','lat','nearest_deck_end_m','run_m')},**link)
            for side,stats in (('before',old),('after',now),('terrain_only',terrain)):
                for metric,value in zip(('grade_pct','cross_pct','change_pp'),stats):
                    entry[side+'_'+metric]=round(float(value),3)
            entry['grade_pass']=bool(now[0]<=LIMITS[0])
            entry['all_pass']=bool(np.all(now<=LIMITS))
            findings.append(entry)
    if not findings: raise ValueError('No baseline sites found')
    return sorted(findings,key=lambda r:r['site'])


def write(rows,dest):
    dest.mkdir(exist_ok=True,parents=True)
    with (dest/'approaches.csv').open('w',newline='',encoding='utf8') as f:
        out=csv.DictWriter(f,fieldnames=rows[0])
        out.writeheader()
        out.writerows(rows)
    groups=Counter(r['connection'] for r in rows)
    grades=sum(r['grade_pass'] for r in rows)
    passes=sum(r['all_pass'] for r in rows)
    print(len(rows),groups,'grade pass',grades,'all pass',passes)
    lines=['# Swiss road runs near bridge ends','',
           f'Of the {len(rows)} original runs, **{grades}** now stay within 15% longitudinal grade '
           f'and **{passes}** pass all three review checks. Each row compares exactly the same '
           'intervals on the same mapped street, even when the new peak is elsewhere. '
           'See [full station-run results](approaches.csv) for WGS84 coordinates, OpenStreetMap '
           'node and bridge way IDs, network distances and slope changes.','',
           '## Connection to the nearest deck end','',
           f"- Direct ({groups['direct']}) means the mapped street shares a node with the end of a tagged bridge way.",
           f"- Linked ({groups['linked']}) means the review point can reach a tagged bridge end along other surface streets within 150 m.",
           f"- Overlap ({groups['overlap']}) means the street intersects the deck footprint in plan without either connection. Check clearance before any grade adjustment.",
           f"- Nearby ({groups['nearby']}) means none of those relationships was found.",'',
           'Distances use the undirected public street graph and ignore turn restrictions. '
           'Bridge matching uses the mapped name or reference and the cooked span corridor. '
           'Proximity alone does not imply that the street leads onto the bridge.','',
           '## Before and after','',
           'Values are absolute peak percentages of the estimated contact surface within each original '
           'run. Samples use at most 5 m spacing, 3 m across the road and the original deck exclusions. '
           'The review limits are 15% grade, 10% crossfall and an 8 percentage point change between '
           'successive grades. Includes added quay surfaces. CSV retains terrain-only values. Water and airport overrides require separate simulator checks.','',
           '| ID | Region | Street | Deck | Connection | Grade % | Crossfall % | Remaining flags |',
           '|---:|---|---|---|---|---:|---:|---|']
    for r in rows:
        flags=', '.join(label for label,metric,limit in zip(
            ('grade','crossfall','change'),('grade_pct','cross_pct','change_pp'),LIMITS)
            if r['after_'+metric]>limit)
        fields=[str(r['site']),r['pack'],r['name'] or r['class'],r['deck'],r['connection']]
        for metric in ('grade_pct','cross_pct'):
            fields.append(f"{r['before_'+metric]:.2f} → {r['after_'+metric]:.2f}")
        fields.append(flags or '—')
        lines.append('| '+' | '.join(field.replace('|',r'\|') for field in fields)+' |')
    (dest/'approaches.md').write_text('\n'.join(lines)+'\n',encoding='utf8')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before',type=Path,default=Path('build/network-grade/before'))
    parser.add_argument('--after',type=Path,default=Path('data'))
    parser.add_argument('--dest',type=Path,default=Path('build/network-grade'))
    parser.add_argument('--dem',type=Path,default=Path('data/surveys/switzerland.dem'))
    parser.add_argument('--only',choices=[Path(r[-1]).name for r in layouts()])
    args=parser.parse_args()
    write(review(args),args.dest)
