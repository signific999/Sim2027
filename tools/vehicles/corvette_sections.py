"""Matched plane cuts of the C6 FBXs. Coordinates in simulator millimeters."""
import csv
import json
from pathlib import Path
from xml.etree import ElementTree
import numpy as np

AXES = "XYZ"
PITCH = 2


def cut(triangles, axis, level):
    """Use half-open edges. Ignore coplanar faces and isolated point touches."""
    above = triangles[:, :, axis] > level
    chosen = above.any(1) & ~above.all(1)
    tri = triangles[chosen]
    mask = above[chosen]
    crossing = mask != np.roll(mask, -1, axis=1)
    a, b = tri[crossing], np.roll(tri, -1, axis=1)[crossing]
    hits = a + (b-a)*((level-a[:,axis])/(b[:,axis]-a[:,axis]))[:,None]
    segments = np.delete(hits, axis, axis=1).reshape(-1,2,2)
    return segments[np.linalg.norm(segments[:,1]-segments[:,0],axis=1)>1e-6]


def envelope(lines, start, count):
    """First and last surface hit on each equally spaced vertical scan line."""
    a,b = lines.transpose(1,0,2)
    x,y = a.T
    u,v = b.T
    lo = np.ceil((np.minimum(x,u)-start)/PITCH).astype(int)
    hi = np.ceil((np.maximum(x,u)-start)/PITCH).astype(int)
    n = hi-lo
    ids = np.repeat(np.arange(len(n)),n)
    bins = np.arange(len(ids))+(hi-n.cumsum())[ids]
    values = y[ids]+(v-y)[ids]*(start+PITCH*bins-x[ids])/(u-x)[ids]
    low,high = np.full(count,np.inf),np.full(count,-np.inf)
    np.minimum.at(low,bins,values)
    np.maximum.at(high,bins,values)
    return low,high


def metrics(original, shell):
    result = {}
    for name,lines in zip(("original","shell"),(original,shell)):
        for i,key in enumerate(("horizontal","vertical")):
            result[name+"_"+key+"_mm"] = float(np.ptp(lines[:,:,i])) if len(lines) else None
    errors = []
    shared = total = 0
    for direction in (1,-1):
        both = np.concatenate((original,shell))[:,:,::direction]
        start = np.floor(both[:,:,0].min()/PITCH)*PITCH+PITCH/2
        count = int(np.ceil((both[:,:,0].max()-start)/PITCH))+1
        a,b = envelope(original[:,:,::direction],start,count)
        c,d = envelope(shell[:,:,::direction],start,count)
        common = np.isfinite(a)&np.isfinite(c)
        shared += int(common.sum())
        total += int((np.isfinite(a)|np.isfinite(c)).sum())
        errors.extend([np.abs(a[common]-c[common]), np.abs(b[common]-d[common])])
        if direction == 1:
            # Directional envelope areas bridge internal holes and disconnected surfaces.
            for key,low,high in (("original",a,b),("shell",c,d)):
                result[key+"_envelope_cm2"] = float(np.maximum(0,high-low).sum()*PITCH/100)
    e = np.concatenate(errors)
    result.update(shared_pct=100*shared/total if total else None,
                  mean_mm=float(e.mean()) if e.size else None,
                  p95_mm=float(np.percentile(e,95)) if e.size else None,
                  max_mm=float(e.max()) if e.size else None)
    return {key:round(v,3) if v is not None else None for key,v in result.items()}


def write_sections(folder, original, shell):
    data = {}
    records = []
    wheels = ElementTree.parse("vehicles/Corvette/CorvetteC6.veh").findall(".//XMLWheel")
    for axis,name in enumerate(AXES):
        planes = set(range(-2250,2251,50))
        for wheel in wheels:
            val = float(wheel.findtext("Position/"+"ZXY"[axis]))*304.8
            planes.add(round(-val if axis==1 else val,6))
        data[name] = []
        for station in sorted(planes):
            pair = [cut(mesh,axis,station) for mesh in (original,shell)]
            if not any(map(len,pair)):
                continue
            row = dict(axis=name,station_mm=station,plane=AXES.replace(name,""),**metrics(*pair))
            records.append(row)
            data[name].append([row,*[lines.round(2).reshape(-1).tolist() for lines in pair]])
    with (folder/"sections.csv").open("w",newline="",encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=records[0].keys())
        writer.writeheader()
        writer.writerows(records)
    template = Path(__file__).with_suffix(".html").read_text(encoding="utf-8")
    (folder/"sections.html").write_text(template.replace("SECTION_DATA",json.dumps(data,separators=(",",":"))),
                                         encoding="utf-8")
