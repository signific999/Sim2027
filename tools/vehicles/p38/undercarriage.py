"""Geometry shared by the close cockpit and the permanent airframe."""
import bpy
import bmesh
from math import sqrt, cos, sin, pi
from mathutils import Vector as V, Quaternion
from fit import LEGS, SCALE, LEG_TIMES, DOOR_TIMES

X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))


def shape(o, select, cuts, lift):
    """Split the original skins in aircraft space, preserving livery UVs."""
    bm=bmesh.new()
    bm.from_mesh(o.data)
    mat=o.matrix_world.copy()
    for v in bm.verts:
        v.co=(mat@v.co)*1000
    for axis,stations in cuts:
        for value in stations:
            faces=[f for f in bm.faces if select(f) and
                   min(v.co[axis] for v in f.verts)<value<max(v.co[axis] for v in f.verts)]
            if faces:
                geom=faces+list({e for f in faces for e in f.edges})+list({v for f in faces for v in f.verts})
                normal=(X,Y,Z)[axis]
                bmesh.ops.bisect_plane(bm,geom=geom,dist=.001,plane_co=normal*value,plane_no=normal)
    verts={v for f in bm.faces if select(f) for v in f.verts}
    assert verts,o.name
    for v in verts:
        v.co.z+=lift(*v.co)
    inv=mat.inverted()
    for v in bm.verts:
        v.co=inv@(v.co*.001)
    bm.normal_update()
    bm.to_mesh(o.data)
    bm.free()
    o.data.update()


def crown(x,y,z=0):
    # Both sides of the same pressing. The heel tracks stay on the old datum.
    arc=sqrt(max(0,375**2-(x-757)**2))
    return max(0,arc-205)*max(0,1-(y/140)**6)**.7


def wells(obj):
    cuts=[(0,[440,*range(457,1070,25),1074]),(1,[-140,-132,-122,-106,-84,-53,0,53,84,106,122,132,140])]
    def floor(f):
        return all(-91<v.co.z<-89 and 310<v.co.x<1110 for v in f.verts)
    def nose(f):
        return all(-100<v.co.z<-91 and 210<v.co.x<1080 and abs(v.co.y)<200 for v in f.verts)
    shape(obj['interiorinterieur'],floor,cuts,crown)
    shape(obj['p38trous'],nose,cuts,crown)
    # Delay the taper on the port side until the fork shoulder has passed.
    # The door, belly opening and well liner share this edge.
    for key in ('p38porteA','p38fuselage','p38trous'):
        o=obj[key]
        mat=o.matrix_world
        inv=mat.inverted()
        for v in o.data.vertices:
            p=(mat@v.co)*1000
            if 189<p.y<194 and 1073<p.x<1104 and p.z<0:
                p.x=1230
                v.co=inv@(p*.001)
        o.data.update()
    def roof(f):
        return all(470<v.co.z<473 and -2670<v.co.x<-1760 and 2080<abs(v.co.y)<2725 for v in f.verts)
    def pocket(x,y,z):
        dy=abs(abs(y)-2404)
        arc=sqrt(max(0,486**2-(x+2195)**2))
        return max(0,arc-315)*min(1,max(0,(250-dy)/130))
    shape(obj['p38trous'],roof,[(0,range(-2575,-1810,36)),
          (1,[s*(2404+d) for s in [-1,1] for d in [-250,-165,-120,120,165,250]])],pocket)
    def fairing(x,y,z):
        u=(x+2285)/376
        dy=abs(abs(y)-2404)
        return -90*max(0,1-u*u)**2*min(1,max(0,(300-dy)/140))
    for side in 'GD':
        for panel in 'EI':
            shape(obj['p38porte'+side+panel],lambda f:True,[(0,range(-2650,-1900,45))],fairing)


def build(obj,Part):
    wells(obj)
    for leg in LEGS:
        key='p38axe'+leg.key
        nose=leg.key=='A'
        direction=1 if leg.key!='D' else -1
        pivot=V(leg.pivot)
        hub=V(leg.axle)
        upper,lower=Part(),Part()
        post=V((hub.x,pivot.y,hub.z))
        # The sliding piston is concentric with its fixed sleeve. Both the
        # wheel and moving fork use the same uncompressed axle position.
        top=post+Z*(760 if nose else 795)
        start=post+Z*(650 if nose else 600)
        upper.rod(pivot-Y*65,pivot+Y*65,36,11,24)
        elbow=V((2410,0,-680)) if nose else top
        upper.rod(pivot,elbow,41,2,24,44)
        if nose:
            upper.rod(elbow,top,44,2,24)
            upper.rod(elbow-Y*47,elbow+Y*47,43,11,24)
            upper.rod(top-Y*46,top+Y*46,43,11,24)
        upper.rod(start,top,44,2,32)
        for c in (start+Z*8,top-Z*22):
            upper.rod(c-Z*8,c+Z*8,48,11,24)
        upper.rod(start-Z*5,start+Z*2,40,3,24)
        upper.rod(pivot+V((25,0,0)),elbow-Z*86,13,11,16)
        if nose:
            # Single-sided fork wraps around the port tire shoulder.
            elbow=hub+Y*153
            lower.rod(elbow,elbow+Z*347,21,2,22,24)
            lower.rod(elbow+Z*347,hub+Z*426,24,2,22,30)
            lower.rod(hub+Z*411,start+Z*13,28,2,28)
            lower.rod(hub+Z*408,hub+Z*437,34,11,24)
            lower.rod(hub-Y*55,elbow+Y*25,29,2,28)
            lower.rod(elbow+Y*25,elbow+Y*30,20,11,18)
            lower.bolt(elbow+Y*30,Y,11,2)
        else:
            lower.rod(post,post+Z*438,38,2,24)
            lower.rod(post+Z*435,start+Z*12,29,2,28)
            lower.rod(post+Z*419,post+Z*440,43,11,24)
            lower.rod(post-Y*direction*40,hub+Y*direction*70,38,2,32)
            lower.rod(post-Y*direction*43,post-Y*direction*38,27,11,24)
            lower.bolt(post-Y*direction*43,-Y*direction,14,2)
            # Inboard brake drum, cooling ribs and fasteners.
            n=-Y*direction
            lower.rod(hub+n*87,hub+n*158,154,11,40,143)
            lower.ring(hub,n,[(155,144),(161,142),(161,128),(158,125)],2)
            for j in range(12):
                a=j*pi/6
                lower.bolt(hub+n*158+(X*cos(a)+Z*sin(a))*110,n,6,2)
        for suffix,part,center in [('H',upper,pivot),('B',lower,hub)]:
            o=obj[key+suffix]
            mat=o.matrix_world.copy()
            mat.translation=center/(1000*SCALE)
            o.matrix_world=mat
            bpy.context.view_layer.update()
            part.v=[V(v)/SCALE for v in part.v]
            part.make(o.name,near=False)


def preview(scene,obj,home):
    """Key poses after FBX export so the sim gets one instance per tire."""
    from math import radians
    import xml.etree.ElementTree as ET
    source=ET.parse(home/'source/P-38.xml')
    scene.frame_start=1
    scene.frame_end=201
    scene.render.fps=25
    scene.render.fps_base=1
    for label,frame in [('Gear down',1),('Swing',33),('Legs up',166),('Doors shut',201)]:
        scene.timeline_markers.new(label,frame=frame)
    wheels=bpy.data.collections.new('P38 • Gear preview only')
    scene.collection.children.link(wheels)
    obj['P38Wheel'].hide_render=True
    def keys(o,axis,degrees,interval,closing=False):
        base=o.matrix_basis.to_quaternion()
        o.rotation_mode='QUATERNION'
        first,last=[round(t*100)+1 for t in interval]
        for frame in range(first,last+1):
            f=(frame-first)/(last-first)
            a=radians(degrees)*(1-f if closing else f)
            o.rotation_quaternion=base@Quaternion(axis,a)
            o.keyframe_insert(data_path='rotation_quaternion',frame=frame)
        o.rotation_quaternion=base
    for leg in LEGS:
        parent=obj['p38axe'+leg.key+'H']
        tire=bpy.data.objects.new('P38.Tire.'+leg.key,obj['P38Wheel'].data)
        wheels.objects.link(tire)
        tire.parent=parent
        tire.matrix_parent_inverse=parent.matrix_world.inverted()
        tire.location=V(leg.axle)/(1000*SCALE)
        tire.scale=V((leg.diameter*.5,leg.width,leg.diameter*.5))*(.0254/SCALE)
        keys(parent,X,leg.angle,LEG_TIMES)
    for link in source.findall(".//XMLAxisGroup[@Name='GearDoors']/Sections/*"):
        section=source.find(".//XMLAxisSection[@Name='%s']"%link.get('SectionName'))
        door=obj[section.find('NodeNames/*').get('Name')]
        keys(door,Z,-float(section.findtext('Gain')),DOOR_TIMES,True)
    scene.frame_set(201)
    for leg in LEGS:
        hub=obj['P38.Tire.'+leg.key].matrix_world.translation*1000*SCALE
        assert abs(hub.z-leg.stowed_z)<.2,(leg.key,hub)
    scene.frame_set(1)
    for leg in LEGS:
        hub=obj['P38.Tire.'+leg.key].matrix_world.translation*1000*SCALE
        assert (hub-V(leg.axle)).length<.2,(leg.key,hub)
