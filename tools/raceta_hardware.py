"""Offline fixture cook for the cruiser. Run in the installation root using
python tools/raceta_hardware.py [path/to/original/geometry.bin].
The native cache and all coordinates here are forward, left, up in metres.
Use the original cook before adding fixtures. No source geometry is changed.
"""
import json
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import numpy as np


def unit(v):
    return np.array(v) / np.linalg.norm(v)


def vec(v):
    return " ".join(f"{s:.6f}" for s in v)


def hits(point, direction, triangles):
    """Two-sided ray hit parameters. No BVH needed for the cropped station."""
    a,b,c = triangles.transpose(1,0,2)
    u,v = b-a,c-a
    p = np.cross(direction,v)
    q = np.cross(point-a,u)
    dot = lambda x,y: (x*y).sum(axis=-1)
    det = dot(u,p)
    with np.errstate(divide="ignore",invalid="ignore"):
        i,j,t = dot(point-a,p)/det,dot(direction,q)/det,dot(v,q)/det
        return t[(i>=-1e-7) & (j>=-1e-7) & (i+j<=1.0000001)]


def ring(centre, axis, radius, count, box=False):
    # Start with a fore-aft tangent for rectangular work lamps.
    u = unit(np.cross([0,1,0] if abs(axis[1])<.95 else [0,0,1],axis))
    v = np.cross(axis,u)
    if box:
        corners = np.array([[.82,.52],[-.82,.52],[-1,.34],[-1,-.34],
                            [-.82,-.52],[.82,-.52],[1,-.34],[1,.34]])
    else:
        theta = (np.arange(count)+.5)*2*np.pi/count
        corners = np.array([np.cos(theta),np.sin(theta)]).T
    return centre + (corners @ np.array([u,v])) * radius


class Station:
    def __init__(self, mesh, point, normal, radius):
        self.axis = unit(normal)
        # Cast onto the real skin. Do not anchor any new light to a retracted
        # door or landing strut. These are reference stations on fixed hull.
        self.skin = mesh[(mesh.min(1)<np.array(point)+.75).all(1) &
                         (mesh.max(1)>np.array(point)-.75).all(1)]
        contact = hits(point,self.axis,self.skin)
        self.origin = point + self.axis*min(contact,key=abs)
        assert np.linalg.norm(self.origin-point)<.03, self.origin
        self.r = radius
        self.faces = []
        self.data = {"triangles":self.faces}

    def join(self, first, second, kind):
        def tri(a,b,c):
            self.faces.append([kind,*np.array([a,b,c]).round(6).tolist()])
        for j in range(len(first)):
            tri(first[j-1],first[j],second if second.ndim==1 else second[j])
            if second.ndim>1:
                tri(first[j-1],second[j],second[j-1])

    def revolve(self, axis, count, profile, box=False, anchor=True, moving=False):
        # Each profile station is (radius, height, material of incoming band).
        # Positive profile progression creates outward-facing triangles.
        previous = None
        for scale, height, kind in profile:
            centre = self.origin + self.r*height*axis
            points = ring(centre,axis,self.r*scale,count,box) if scale else centre
            if previous is None and anchor:
                # Sink the full skirt 12 mm into the skin, sampling each
                # foot independently including at a hull crease.
                for p in points:
                    contact = hits(p,self.axis,self.skin)
                    t = min(contact,key=abs)
                    assert abs(t)<self.r*.85, (self.origin,p,t)
                    p += self.axis*(t-.012)
            if previous is not None:
                if previous.ndim==1:
                    self.join(points[::-1],previous,kind+10*moving)
                else:
                    self.join(previous,points,kind+10*moving)
            if kind==2 and scale==0:
                self.data["At"] = vec(centre)
                self.data["Diameter"] = round(2*last*self.r*(.74 if box else 1),6)
            previous,last = points,scale

    def gimbal(self, beam, count, search=False, target=None):
        # Ball and socket projector. The overlap is wholly inside the body,
        # permitting search rotation without a visible slit at shallow angles.
        if target is None:
            self.revolve(self.axis,count,[(1.,0,0),(.96,.175,0),(.86,.25,1),
                                         (.80,.25,3),(.74,.70,0)])
            self.origin += self.axis*self.r*1.13
        else:
            # Fixed hull wash stations preserve the baked reflector position.
            centre = target - .6*self.r*beam
            self.axis = unit(centre-self.origin)
            h = np.linalg.norm(centre-self.origin)/self.r
            self.revolve(self.axis,count,[(.68,0,0),(.62,.45,0),(.49,.55,1),
                (.40,h-1.29,0),(.49,h-1.16,1),(.49,h-.67,3)])
            self.origin = centre
        if search:
            self.data.update(Pivot=vec(self.origin),Rest=vec(beam))
        self.revolve(beam,count,[(0,-1,0),(.65,-.76,0),(.97,-.23,0),
                                 (1,.20,0),(.87,.51,0),(.80,.58,1),
                                 (.73,.58,3),(.66,.52,1),(0,.60,2)],
                     anchor=False,moving=search)

    def dome(self, flash):
        self.revolve(self.axis,12,[(1,0,0),(.96,.23,0),(.84,.32,1),
            (.77,.32,3),(.73,.47 if flash else .63,2),
            (.49,.59 if flash else .88,2),(0,.63 if flash else .99,2)])
        self.data["Diameter"]=round(1.50*self.r,6)

    def work(self):
        self.revolve(self.axis,8,[(1,0,0),(.98,.14,0),(.91,.21,1),
                                  (.78,.21,3),(.74,.18,1),(0,.205,2)],box=True)

    def nozzle(self, lift):
        # Tapered reaction ports. Keep lift axes downward even when the
        # underside slopes. Retain a shadow gap between metal and hot throat.
        self.revolve(unit([0,0,-1]) if lift else self.axis,16 if lift else 10,
            [(1,0,0),(.96,.47,0),(.88,.54,1),(.76,.54,3),
             (.62,.42,1),(.55,.39,3),(0,.40,2)])


def cook(mesh, lights):
    out={}
    # Stations measured at the fixed-contact locations, not beam origins.
    # Side-specific signs are applied after selecting the station.
    for i,f in enumerate(lights):
        c = f.get("Circuit")
        x,y,z = map(float,f.get("At").split())
        side = 1 if y>=0 else -1
        def mount(point,normal,r):
            sign=np.array([1,side,1])
            return Station(mesh,sign*point,sign*normal,r)
        def beam():
            return unit([float(v) for v in f.get("Axis").split()])
        if c=="Landing":
            s=mount([19.12,1.43,-2.623],[.34,.43,-.84],.149)
            s.gimbal(beam(),14)
        elif c=="Corner":
            s=mount([15.02,3.94,-2.669],[.073,.331,-.94],.093)
            s.gimbal(beam(),10)
        elif c=="Taxi":
            s=mount([20.15,0,-2.664],[.13,0,-.99],.119)
            s.gimbal(beam(),12)
        elif c=="Search":
            s=mount([18.4,0,-2.813],[0,0,-1],.196)
            s.gimbal(unit([0,0,-1]),18,True)
        elif c=="Hull":
            if x<-11:
                s=mount([-13.01,2.26,2.10],[-.34,0,.94],.072)
            else:
                s=mount([-9.123,5.54,1.809],[.014,.329,.944],.068)
            s.gimbal(beam(),10,target=np.array([x,y,z]))
        elif c=="Beacon":
            s=(mount([-3.96,0,2.94],[0,0,1],.098) if z>0 else
               mount([-3.96,0,-3.079],[0,0,-1],.098))
            s.dome(False)
        elif c=="Strobe" and not y:
            if f.get("Phase")!="0":
                # Second pulse drives the very same switched lens.
                out[str(i)]={**out[str(i-1)],"triangles":[]}
                continue
            s=mount([-13.017,0,1.696],[-1,0,0],.073)
            s.dome(True)
        elif c in ("ForeLeft","ForeRight"):
            s=mount([8.067,4.997,-1.299],[-.303,.016,-.953],.135)
            s.work()
        elif c in ("AftLeft","AftRight"):
            s=mount([-8.64,5.2,-2.215],[-.01,.028,-1],.135)
            s.work()
        elif c=="Bay":
            s=mount([-6.3,4.055,.074],[0,.028,-1],.10)
            s.work()
        elif c=="Roll":
            s=mount([0,3.982,.07],[-.054,.737,.674],.089)
            s.nozzle(False)
        elif c=="Pitch":
            s=(mount([9.70,0,2.172],[.203,0,.978],.089) if x>0 else
               mount([-10,0,2.189],[0,0,1],.089))
            s.nozzle(False)
        elif c=="Yaw":
            s=(mount([10,5.611,-1.36],[.034,.981,-.191],.111) if x>0 else
               mount([-10,7.589,-.685],[-.289,.957,-.010],.082))
            s.nozzle(False)
        elif c in ("Jet0","Jet1","Jet2","Jet3"):
            s=(mount([8,3,-1.12],[-.287,-.034,-.957],.229) if x>0 else
               mount([-5.65,2.96,-3.29],[0,0,-1],.177))
            s.nozzle(True)
        else:
            continue
        assert s.faces and s.data["Diameter"]>0
        out[str(i)]=s.data
    return out


if __name__=="__main__":
    source=Path(sys.argv[1]) if len(sys.argv)>1 else Path("reference/geometry.bin")
    original=np.fromfile(source,"<f4").reshape(-1,12)
    # Read the fixed opaque hull only. The wheel wells are concealed by the
    # retracted gear, and the open bay ceiling must support the work lamp.
    index=iter(source.with_name("index.txt").read_text().splitlines())
    for _ in range(3):  # colour maps, normal maps, node table
        for _ in range(int(next(index).split()[-1])):
            next(index)
    fixed=[]
    for _ in range(int(next(index))):
        mesh_id,node,glass,first,count,*_=map(int,next(index).split())
        if (mesh_id,node,glass)==(0,-1,0):
            fixed.append(original[first:first+count,:3])
    mesh=np.concatenate(fixed).reshape(-1,3,3).astype(float)
    definition=Path("vehicles/Raceta/Raceta.veh")
    baseline=Path("baseline")/definition
    lights=ET.parse(baseline if baseline.exists() else definition).findall("Lights/AircraftLight")
    records=cook(mesh,lights)
    for key,record in records.items():
        if not record["triangles"]:
            assert lights[int(key)].get("Circuit")=="Strobe"
            assert record["At"]==records[str(int(key)-1)]["At"]
            continue
        triangles=np.array([abc for _,*abc in record["triangles"]])
        a,b,c=triangles.transpose(1,0,2)
        normals=np.cross(b-a,c-a)
        assert np.linalg.norm(normals,axis=1).min()>1e-6, key
        centres=np.array([v for kind,*abc in record["triangles"] if kind%10==2 for v in abc])
        point=np.fromstring(record["At"],sep=" ")
        assert np.linalg.norm(centres-point,axis=1).min()<1e-6, key
    print(len(records),"light entries",sum(len(r["triangles"]) for r in records.values()),"triangles")
    Path("tools/hardware.json").write_text(json.dumps(records,separators=(",",":"))+"\n")
