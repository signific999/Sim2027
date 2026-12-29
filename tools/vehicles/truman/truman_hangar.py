"""Blender construction functions. Loaded by tools/vehicles/truman/truman_bridge.py with its mesh builders."""
def bay(x,y,z):
    return V((x,y,z))-origin*K

def side_label(n,key,x,y,z,w,h,side):
    # Faces toward the hangar's centre line on either side of the ship.
    face(n,key,[bay(x,y+side*t,z+v) for t,v in
                [(w/2,-h/2),(-w/2,-h/2),(-w/2,h/2),(w/2,h/2)]])

def repair_winding(name):
    mesh=O[name].data
    bm=bmesh.new()
    bm.from_mesh(mesh)
    # Only reverse loops. Never weld across a sliding seam or renumber support faces.
    old=[frozenset(p.vertices) for p in mesh.polygons]
    if any(e.is_manifold and not e.is_contiguous for e in bm.edges):
        bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
        bm.to_mesh(mesh)
        assert old==[frozenset(p.vertices) for p in mesh.polygons],name
    bm.free()

for part in ('doorframe_4','Hangar-Walls','island_details.001'):
    repair_winding(part)

floorMesh=O['Hangar-Deck-Floor']
floorMesh.data.materials[0]=mat('HangarNonSkid')
for loop in floorMesh.data.loops:
    pos=(floorMesh.matrix_world@floorMesh.data.vertices[loop.vertex_index].co)*K
    floorMesh.data.uv_layers.active.data[loop.index].uv=(pos.x/8,pos.y/8)

# Flight-deck coordinates in metres, X starboard, Y forward, Z up.
# Measured jamb centres, wall plane, inboard face of the sliding rail.
portals=[(55.06,18.08,16.55),(-6.55,18.23,16.70),
         (-108.70,17.78,16.25),(-116.95,-21.37,19.78)]
for number,(mid,x,rail) in enumerate(portals,1):
    n='Bay0'+str(number)
    s=1 if x>0 else -1
    for end in [-1,1]:
        y=mid+end*13.99
        box(n,'frame',bay(x,y,15.22),(.35,.44,10.85))
        for j in range(21):
            box(n,'edge' if j%2 else 'rubber',bay(x-s*.21,y,10.08+j*.5),(.12,.465,.495))
        for z in [11,14,17,19]:
            box(n,'rubber',bay(x-s*.36,y,z),(.25,.53,.55))
            box(n,'galvanized',bay(x-s*.5,y,z),(.045,.42,.09))
        box(n,'firepaint',bay(x-s*.3,y,20.36),(.16,.44,.25))
        # Recessed control cabinet, conduit and guarded indicator.
        panelY=y+end*.94
        box(n,'trim',bay(x-s*.26,panelY,11.31),(.46,.71,1.02))
        box(n,'service',bay(x-s*.51,panelY,11.31),(.06,.65,.96))
        for i,key in enumerate(('green','edge','red')):
            z=11.06+i*.22
            rod(n,key,bay(x-s*.54,panelY,z),bay(x-s*.62,panelY,z),.064,12)
        rod(n,'steel',bay(x-s*.36,panelY,11.81),bay(x-s*.36,panelY,20.5),.045,8)
        for z in [12.2,15,18,20]:
            box(n,'trim',bay(x-s*.35,panelY,z),(.16,.25,.09))
    box(n,'frame',bay(x-s*.16,mid,20.97),(.27,28.6,.63))
    for dy in [-10,-5,0,5,10]:
        y=mid+dy
        box(n,'trim',bay(s*(rail-.21),y,20.54),(.62,2.6,.27))
        box(n,'worklight',bay(s*(rail-.21),y,20.385),(.51,2.42,.058))
        for shift in [-1,1]:
            rod(n,'steel',bay(s*(rail-.14),y+shift,20.68),bay(s*(rail-.14),y+shift,21.39),.036,8)
    for dy,key in [(-7,'warn'),(0,'bay'+str(number)),(7,'warn')]:
        side_label(n,key,s*(rail-.045),mid+dy,20.97,3.65,.62,s)
    # Recessed sill paint beside the traversable lane.
    for side in [-1,1]:
        for step in range(8):
            box(n,'edge',bay(x-s*(.52+step*.76),mid+side*10.3,9.817),(.51,.13,.009))

n='OverheadServices'
for y in range(-140,106,10):
    box(n,'frame',bay(0,y,21.04),(32,.23,.62))
    box(n,'galvanized',bay(0,y,20.72),(32,.49,.08))
    for x in [-11,-4,4,11]:
        box(n,'trim',bay(x,y,20.6),(2.72,.58,.21))
        box(n,'worklight',bay(x,y,20.476),(2.52,.43,.046))
        for d in [-.85,0,.85]:
            box(n,'steel',bay(x+d,y,20.44),(.038,.51,.037))
    for x in (-14.65,14.65):
        box(n,'steel',bay(x,y,19.8),(1.83,.12,.13))
        for k in [-.71,.71]:
            rod(n,'galvanized',bay(x+k,y,19.8),bay(x+k,y,21.36),.037,8)
for x in [-14.65,14.65]:
    for k,key,r in [(-.48,'firepaint',.155),(0,'steel',.128),(.45,'service',.18)]:
        # Pass outboard of the hangar companionway and return to the rack.
        path=[(-141,0),(-51,0),(-49.8,1.37),(-42.9,1.37),(-41.6,0),(102,0)] if x>0 else [(-141,0),(102,0)]
        for (a,u),(b,v) in zip(path,path[1:]):
            rod(n,key,bay(x+k+u,a,20.05),bay(x+k+v,b,20.05),r,12)
        for y in range(-139,102,20):
            rod(n,'trim',bay(x+k,y,20.05),bay(x+k,y+.14,20.05),r+.045,10)
for x in [-6.7,6.7]:
    box(n,'galvanized',bay(x,-20,20.13),(1.35,238,.74))
    for y in range(-139,100,5):
        box(n,'frame',bay(x,y,20.13),(1.42,.075,.82))
for j,y in enumerate([78,19,-42,-83,-140]):
    # Clear-span overhead section dividers. Leave both lift approaches unobstructed.
    box(n,'service',bay(0,y,19.48),(27,.34,1.11))
    for side in [-1,1]:
        panel(n,'zone'+str(1 if j<2 else 2 if j==2 else 3),*bay(0,y+side*.19,19.48),4.6,.93,side)
        for x in [-11.4,-8.6,8.6,11.4]:
            box(n,'edge',bay(x,y+side*.191,19.46),(1.8,.04,.16))
    for x in [-12.8,12.8]:
        box(n,'firepaint',bay(x,y,18.82),(.27,.38,.24))

# Service points against blank bulkheads. Keep their footprints out of the traffic lanes.
n='HangarOutfit'
for signX,wallX,ys in [(1,17.65,[-137,-80,-52,-30,18,29,83]),(-1,-20.68,[-90,-60,-28,0,32,57,86])]:
    for j,y in enumerate(ys):
        s=signX;x=wallX
        box(n,'frame',bay(x,y,11.4),(.68,4.18,3.18))
        box(n,'service',bay(x-s*.37,y,11.4),(.15,4,3))
        if j%2==0:
            box(n,'firepaint',bay(x-s*.55,y,11.35),(.29,2.84,2.22))
            side_label(n,'firemain',x-s*.72,y,12.12,2.49,.45,s)
            for off in [-.7,.7]:
                rod(n,'rubber',bay(x-s*.69,y+off,11.13),bay(x-s*.8,y+off,11.13),.55,16)
                rod(n,'brass',bay(x-s*.81,y+off,11.13),bay(x-s*.86,y+off,11.13),.39,16)
                rod(n,'firepaint',bay(x-s*.86,y+off,11.13),bay(x-s*.9,y+off,11.13),.29,16)
            rod(n,'firepaint',bay(x,y,12.92),bay(x,y,19.98),.1,8)
            rod(n,'firepaint',bay(x,y,19.98),bay(s*14.2,y,19.98),.1,8)
        else:
            for k in [-1.28,0,1.28]:
                box(n,'enamel',bay(x-s*.52,y+k,11.4),(.14,1.235,2.87))
                box(n,'trim',bay(x-s*.61,y+k+.37,11.26),(.09,.05,.42))
                for step in range(5):
                    box(n,'trim',bay(x-s*.6,y+k,10.24+.087*step),(.028,.78,.048))
            side_label(n,'danger',x-s*.61,y,12,1.12,.29,s)
        for k in [-1.69,1.69]:
            rod(n,'edge',bay(x-s*1.34,y+k,9.81),bay(x-s*1.34,y+k,10.64),.112,10)
            rod(n,'rubber',bay(x-s*1.34,y+k,10.32),bay(x-s*1.34,y+k,10.48),.115,10)
for x in [-7.95,7.95]:
    for y in range(-138,102,6):
        box(n,'edge',bay(x,y,9.815),(.113,4.75,.006))
        box(n,'linen',bay(x+(1 if x>0 else -1)*.28,y,9.815),(.07,4.75,.006))

# Replace the old solid-colored lens polygons. The visible signal is evaluated
# per camera by the simulator, with these physical apertures as its origin.
for child in list(O['FLOLS'].children_recursive):
    if child.type=='MESH' and child.name.startswith(('Reflect-','Source-','Cut-','Wave-Off-','Fixed-Datum','Cond-Datum')):
        bpy.data.objects.remove(child,do_unlink=True)
n='LensHousing'
def lens(x,z,y=-4.64):return bay(-53.45-x,y,26.58+z)
box(n,'baffle',lens(0,0,-4.48),(.62,.39,2.17))
def aperture(x,z,r):
    rod(n,'frame',lens(x,z,-4.66),lens(x,z,-4.74),r,16)
    rod(n,'black',lens(x,z,-4.74),lens(x,z,-4.755),r*.8,16)
    box(n,'baffle',lens(x,z+r,-4.73),(r*2,.19,.023))
for k in range(-2,3):aperture(0,k*.42,.198)
for side in [-1,1]:
    box(n,'baffle',lens(side*2.755,0,-4.55),(2.62,.21,.48))
    box(n,'baffle',lens(side*.92,0,-4.55),(.41,.22,2.09))
    box(n,'baffle',lens(side*.58,.88,-4.55),(.45,.22,.42))
    for k in range(6):aperture(side*(1.68+.43*k),0,.172)
    for k in range(-2,3):aperture(side*.92,k*.41,.168)
    aperture(side*.58,.88,.152)
