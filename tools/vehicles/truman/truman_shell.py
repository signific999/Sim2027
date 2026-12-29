"""Refit the surveyed shell in place. Executed by truman_bridge.py."""
def refit():
    # Keep the deck edge, both horizontal slabs, brow, brackets and outer wing.
    # Retain the lower atlas panels except where the two doors pass through.
    o=O['bridge']
    bm=bmesh.new();bm.from_mesh(o.data)
    o.data.materials.append(shell)
    remove=[]
    for f in bm.faces:
        pts=[local(o.matrix_world@v.co) for v in f.verts]
        lo=min(v.z for v in pts);hi=max(v.z for v in pts)
        if abs(lo-1.343)<.001 and abs(hi-2.3982)<.001:
            remove.append(f)
        elif abs(lo)<.001 and abs(hi-1.343)<.001 and (all(abs(v.x+4.771)<.003 for v in pts) or all(abs(v.x-8.932)<.003 for v in pts)):
            remove.append(f)
        elif abs(lo)<.001 and abs(hi-1.343)<.001:
            f.material_index=len(o.data.materials)-1
    assert len(remove)==18,len(remove)
    bmesh.ops.delete(bm,geom=remove,context='FACES')
    # Transfer the actual top triangles to the walkable node after the well cut.
    tops=[]
    for f in bm.faces:
        pts=[local(o.matrix_world@v.co) for v in f.verts]
        if all(0<p.z<.002 for p in pts) and max(p.y for p in pts)>-6.55 and min(p.y for p in pts)>-12:
            if (pts[1]-pts[0]).cross(pts[2]-pts[0]).z>0:
                face('BridgeFloor','deckmat',pts)
                tops.append(f)
    print('Gallery deck faces',len(tops))
    bmesh.ops.delete(bm,geom=tops,context='FACES')
    bm.to_mesh(o.data);bm.free()
    # Only the inner divider behind the starboard station intersects the retrofit.
    cut(O['island'],(6.33,-5.3,-.003),(6.41,-1.8,2.402))
    # Move the cross-walkway antenna brackets below the edge of the deck.
    o=O['island_details.001']
    bm=bmesh.new();bm.from_mesh(o.data)
    braces=[]
    for f in bm.faces:
        pts=[local(o.matrix_world@v.co) for v in f.verts]
        lo=min(p.z for p in pts);hi=max(p.z for p in pts)
        if (.34<lo and hi<.61 or 1.20<lo and hi<1.35) and all(1.5<p.y<3.63 for p in pts):
            braces.append(f)
    bmesh.ops.delete(bm,geom=braces,context='FACES')
    bm.to_mesh(o.data);bm.free()
    for x,y,dx,dy in [(.51,3.55,0,1),(3.61,3.55,0,1),(-5.83,2.82,-.76,.65),(9.21,3.04,.76,.65)]:
        for side in (-.19,.19):
            p=V((x+dy*side,y-dx*side,-.156))
            rod(room,'IslandShell',p-V((dx,dy,0))*.73,p,.051,8)
            rod(room,'IslandShell',p,p+V((0,0,.536)),.043,8)
    # Replace flat alpha rail cards with solid rails along the same path.
    o=O['island_details_2']
    bm=bmesh.new();bm.from_mesh(o.data)
    cards=[]
    for f in bm.faces:
        pts=[local(o.matrix_world@v.co) for v in f.verts]
        if (abs(max(p.z for p in pts)-1.29)<.02 and abs(min(p.z for p in pts))<.01
            and min(p.y for p in pts)>-6.51 and max(p.y for p in pts)<3.56):
            cards.append(f)
    print('Rail cards',len(cards))
    bmesh.ops.delete(bm,geom=cards,context='FACES')
    bm.to_mesh(o.data);bm.free()
    up=V((0,0,1))
    for a,b in list(zip(rails,rails[1:]))+gates:
        a,b=V((*a,0)),V((*b,0))
        count=math.ceil((b-a).length/1.32)
        for j in range(count+1):
            base=a.lerp(b,j/count)
            rod(room,'IslandShell',base,base+up*1.27,.027,8)
            rod(room,'frame',base,base+up*.09,.05,8)
        for z in (.11,.47,.86,1.268):
            rod(room,'IslandShell',a+up*z,b+up*z,.024 if z>1 else .016,8)
        if count==1:
            rod(room,'frame',a+up*.13,b+up*1.24,.019,8)
    # Folded weather hood, compression seal and interior return. Use one
    # shared mitre at each turn so even a grazing view cannot see a seam.
    edges=[V((*p,0)) for p in head]
    normals=[up.cross(b-a).normalized() for a,b in zip(edges,edges[1:])]
    profile=[(.115,2.426),(.142,2.401),(.142,2.303),(.128,2.288),
             (.109,2.288),(.109,2.312),(-.027,2.308),(-.083,2.308),
             (-.087,2.298),(-.107,2.298),(-.112,2.312),(-.184,2.312),
             (-.184,2.426)]
    finish=['IslandShell','IslandShell','steel','trim','trim','IslandShell','IslandShell']+['rubber']*3+['frame','enamel','frame']
    previous=None
    for j,p in enumerate(edges):
        u=normals[max(0,j-1)]
        v=normals[min(j,len(normals)-1)]
        bisector=(u+v)/(1+u.dot(v))
        ring=[p+bisector*offset+up*z for offset,z in profile]
        if previous:
            for k,key in enumerate(finish):
                t=(k+1)%len(ring)
                face(room,key,[previous[k],ring[k],ring[t],previous[t]])
        if j==0 or j==len(edges)-1:
            face(room,'IslandShell',ring if j==0 else ring[::-1])
        previous=ring
    def casing(point,along):
        # Fixed outboard rain cover, removable faceplate and retaining bolts.
        # Build in the horizontal frame of the bank, independent of the glass rake.
        out=up.cross(along)
        base=V((point.x,point.y,2.353))
        def position(x,y,z):return base+along*x+out*y+up*z
        def plate(key,y,w,depth,h):
            corners=[position(x,y+d,z) for z in (-h,h) for d in (-depth,depth) for x in (-w,w)]
            for ids in [(0,2,3,1),(4,5,7,6),(0,1,5,4),(3,2,6,7),(2,0,4,6),(1,3,7,5)]:
                face(room,key,[corners[k] for k in ids])
        plate('IslandShell',.083,.159,.103,.092)
        plate('rubber',.19,.149,.006,.082)
        plate('steel',.201,.145,.007,.077)
        for x in (-.12,.12):
            for z in (-.053,.053):
                rod(F,'trim',position(x,.207,z),position(x,.218,z),.011,6)
    for i,count in enumerate([1,2,3,1,11,1,4]):
        a,b=[V((*v,1.343)) for v in sill[i:i+2]]
        c,d=[V((*v,2.3982)) for v in head[i:i+2]]
        inward=up.cross(a-b).normalized()
        def post(v,w):
            rod(room,'IslandShell',v,w,.046,8)
            rod(room,'trim',v+inward*.042,w+inward*.042,.022,8)
        def pane(v,w,r,s):
            face('BridgeGlass','glass',[w,v,r,s])
            post(v,r)
            along=(s-r).normalized()
            casing(r+along*.24 if i==4 else (r+s)*.5,along)
            rod(room,'frame',v,w,.043,8)
            rod(room,'rubber',v+inward*.042,w+inward*.042,.016,8)
        def liner(v,w):
            if i in doors:face(room,'IslandShell',[w-up*1.343,v-up*1.343,v,w])
            v=v+inward*.018;w=w+inward*.018
            face(room,'enamel',[v-up*1.343,w-up*1.343,w,v])
            for z,m,rad in [(.08,'frame',.041),(1.323,'trim',.048)]:
                p=inward*.018+up*(z-1.343)
                rod(room,m,v+p,w+p,rad,8)
        if i in doors:
            name,y=doors[i]
            sign=1 if b.y>a.y else -1
            def at(p,q,t):return p.lerp(q,(t-p.y)/(q.y-p.y))
            l,r=[at(a,b,y+sign*t) for t in (-.5,.5)]
            h,k=[at(c,d,y+sign*t) for t in (-.5,.5)]
            liner(a,l);liner(r,b)
            # Subdivide the broad starboard light opposite the command chair.
            if (h-c).length>1.65:
                mid=a.lerp(l,.5);top=c.lerp(h,.5)
                pane(a,mid,c,top);pane(mid,l,top,h)
            else:pane(a,l,c,h)
            post(l,h)
            pane(r,b,k,d)
            if i==6:post(b,d)
            # Vertical recessed opening and splayed cheeks meet the raked glass.
            for v,w in [(l,h),(r,k)]:
                face(room,'frame',[v,w,v+up*1.0552])
                post(v-up*1.343,v+up*1.0552)
                box(room,'rubber',(a.x+inward.x*.046,v.y,1.033),(.028,.056,2.066))
            face(room,'IslandShell',[r+up*.747,l+up*.747,l+up*1.0552,r+up*1.0552])
            box(room,'trim',(a.x,y,2.105),(.122,1.07,.09))
            x=a.x+inward.x*.087
            pivots[name]=(x,y,0)
            for z,height in [(.544,1.08),(1.997,.154)]:
                box(name,'IslandShell',(x,y,z),(.059,1.014,height))
            for offset in [-.467,.467]:
                box(name,'frame',(x,y+offset,1.502),(.064,.08,.846))
            for side in (-1,1):
                for z in (1.09,1.91):
                    rod(name,'trim',(x+side*.026,y-.431,z),(x+side*.026,y+.431,z),.018,8)
                for z in (.751,1.026):
                    rod(name,'steel',(x,y+.388,z),(x+side*.073,y+.388,z),.022,8)
                rod(name,'steel',(x+side*.073,y+.388,.75),(x+side*.073,y+.388,1.027),.019)
                box(name,'edge',(x+side*.031,y,.115),(.006,.975,.041))
            glass=[(x,y+sign*t,z) for t,z in [(.43,1.08),(-.43,1.08),(-.43,1.93),(.43,1.93)]]
            face(name,'glass',glass)
            continue
        liner(a,b)
        for j in range(count):
            v,w=[a.lerp(b,t/count) for t in (j,j+1)]
            r,s=[c.lerp(d,t/count) for t in (j,j+1)]
            pane(v,w,r,s)
            if i==4:
                blade='Wiper'+str(j)
                normal=V((0,.833,-.553))
                hub=r+V((.24,0,0))+normal*.067+V((0,-.07,-.105))
                pivots[blade]=hub
                # Fixed gearbox inside the glass. The spindle exits normal
                # to the pane and the moving arm stays outboard of the seal.
                x=hub.x
                soft(room,'frame',(x,3.193,2.273),(.278,.21,.135),.018,True,1)
                box(room,'trim',(x,3.084,2.267),(.238,.012,.10))
                box(room,'steel',(x,3.075,2.267),(.224,.009,.086))
                for offset in (-.093,.093):
                    rod(F,'trim',(x+offset,3.071,2.267),(x+offset,3.065,2.267),.008,6)
                rod(room,'rubber',hub-normal*.132,hub-normal*.034,.047,10)
                rod(room,'IslandShell',hub-normal*.035,hub+normal*.012,.039,10)
                rod(blade,'trim',hub+normal*.011,hub+normal*.023,.022,8)
                rod(blade,'steel',hub,hub+V((.084,-.452,-.68)),.012,8)
                joint=hub+V((.084,-.452,-.68))
                rod(blade,'steel',joint,joint-normal*.045,.017,8)
                rod(blade,'rubber',hub+V((.041,-.201,-.303))-normal*.044,
                    hub+V((.112,-.588,-.885))-normal*.044,.014,8)
        post(b,d)
    # Tailored lining inside the original deckhead and aft shell.
    path=[(*v,2.389) for v in head]+[(10.88,-2.34,2.389),(10.88,-5.27,2.389),(-1.74,-5.27,2.389)]
    from mathutils.geometry import tessellate_polygon
    for tri in tessellate_polygon([list(map(V,path))]):
        face(room,'linen',[path[j] for j in tri])
    for x1,x2 in [(-1.74,1.02),(2.5,10.9)]:
        box(room,'enamel',((x1+x2)/2,-5.27,1.2),(x2-x1,.12,2.4))
        box(room,'trim',((x1+x2)/2,-5.19,.08),(x2-x1,.05,.16))
    box(room,'enamel',(-1.74,-3.69,1.2),(.07,3.15,2.4))
    box(room,'enamel',(10.87,-3.81,1.2),(.07,2.94,2.4))
    box(room,'enamel',(9.9,-2.40,1.2),(2,.06,2.4))
    for x in [1.02,2.5]:box(room,'frame',(x,-5.27,1.1),(.1,.28,2.2))
    box(room,'frame',(1.76,-5.27,2.26),(1.58,.28,.28))
    panel(room,'stairs',1.76,-5.12,2.26,.72,.24,1)
    for x in [-1.66,.92,2.62,3.6,4.68,5.76,6.84,7.92,9,10.08]:
        box(room,'steel',(x,-5.193,1.16),(.025,.025,2.28))
    for y,xs in rows:
        l,r=(-1.69,10.81) if y<-2.4 else ((-4.18,9.31) if y<-1 or y>2.5 else (-5.12,9.31))
        box(room,'steel',((l+r)/2,y,2.352),(r-l,.05,.04))
        for x in xs:fixture(x,y)
    for x in [-1,2,5,8]:
        box(room,'enamel',(x,-1,2.34),(.04,8.3,.055))
    for y in [-4.96,-4.87,-4.78]:
        rod(room,'frame',(-1.69,y,2.23),(10.8,y,2.23),.033)
refit()
