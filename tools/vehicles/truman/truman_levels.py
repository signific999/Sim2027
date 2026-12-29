"""Interior fit-out, measured from the navigation bridge. Executed before FBX export."""
def island_levels():
    from copy import deepcopy
    root=config.getroot()
    barriers=root.find('SurfaceHandler/WalkBarriers')
    seats=root.find('Interior/OperatorPositions')
    # The legacy Tower eye is inside the new curved wing. Replace that
    # viewpoint rather than retaining two overlapping operator positions.
    tower=seats.find("*[@Name='Tower']")
    if tower is not None:seats.remove(tower)
    nodes=root.find('ShipDetail/Nodes')
    for parent in (barriers,seats,nodes):
        for item in list(parent):
            if item.get('IslandFit')=='1':parent.remove(item)
    def solid(c,d):
        x,y,z=c;w,l,h=d
        ET.SubElement(barriers,'Box',IslandFit='1',Forward=str(y-9*K),Port=str(-x-9.14*K),Up=str(z+10.4604*K),Width=str(w),Length=str(l),Height=str(h))
    def seat(title,x,y,z):
        s=deepcopy(seats[0]);s.set('Name',title);s.set('IslandFit','1')
        for loc in ['Location','VRLocation']:
            for axis,t in zip('XYZ',(9.14*K+x,10.4604*K+z+1.59,y-9*K)):
                s.find(loc+'/'+axis).text=str(t/.3048)
        seats.insert(1+sum(i.get('IslandFit')=='1' for i in seats),s)
    def wall(c,d,key='enamel'):
        solid(c,d);box(n,key,c,d)
    def plate(x1,x2,y1,y2,z):
        # The flight deck remains continuous under the interior nonskid.
        floor('StairLandings',x1,x2,y1,y2,z+(.014 if z==deck else .032 if z==-2.72 else 0))
        box(n,'frame',((x1+x2)/2,(y1+y2)/2,z-.071),(x2-x1,y2-y1,.132))
    def door(x,y,z,i):
        for side in [-1,1]:
            wall((x+side*1.065,y,z+1.09),(.77,.112,2.18))
            box(n,'steel',(x+side*.687,y,z+1.06),(.073,.19,2.12))
            rod(n,'brass',(x+side*.685,y-.12,z+.62),(x+side*.685,y-.12,z+1.32),.018,8)
        box(n,'frame',(x,y,z+2.245),(2.91,.13,.25))
        panel(n,'level'+str(i),x,y-.072,z+2.245,.86,.233)
        panel(n,'level'+str(i),x,y+.072,z+2.245,.86,.233,1)
    def lum(x,y,z):
        box(n,'trim',(x,y,z),(.99,.21,.064))
        box(n,'worklight',(x,y,z-.04),(.91,.15,.022))
    # Penetrations stay within the island and inside the hangar.
    cut(O['Flightdeck'],(.32,-11.47,deck-.34),(3.20,-6.936,deck+.07))
    # Clip only within the thickness of the passage liner and stair enclosure.
    cut(O['hull_2'],(-20.55,-6.84,-18.24),(.31,-5.46,-15.85))
    cut(O['Hangar-Walls'],(-23.45,-14.40,-30.68),(-20.55,-8.32,-15.79))
    for obj in ['deck_c','Hangar-Deckhead']:
        cut(O[obj],(-23.46,-14.42,-19.5),(-20.54,-8.32,-18.31))
    cut(O['bridge'],(.31,-11.48,2.39),(3.21,-6.93,2.71))
    levels=[-18.18,deck,-12.15,-9.13,-6.08,-2.72,0,2.66]
    def shaft(x,y,floors,lower=False):
        nonlocal n
        n='LowerCompanion' if lower else 'Companionway'
        lo,hi=floors[0],floors[-1]+2.39
        wall((x,y-5.38,(lo+hi)/2),(3.04,.13,hi-lo))
        wall((x,y-2.39,(lo+hi)/2),(.06,3.12,hi-lo),'frame')
        for s in [-1,1]:
            xx=x+s*1.45
            wall((xx,y-3.11,(lo+hi)/2),(.12,4.54,hi-lo))
            for i,z in enumerate(floors):
                top=floors[i+1] if i+1<len(floors) else hi
                opened=(lower and (s<0 and not i or s>0 and i==len(floors)-1)) or (not lower and ((s>0 and i>0) or (s<0 and (i<2 or i>=5))))
                h=top-z-(2.17 if opened else 0)
                # Recess the wall cap under the next landing, including open thresholds.
                wall((xx,y-.065,top-h/2-.012),(.12,1.53,h-.024))
        box(n,'linen',(x,y-2.34,hi),(3,6.1,.10))
        for i,z in enumerate(floors):
            plate(x-1.45,x+1.45,y-.83,y+.72,z)
            top=floors[i+1] if i+1<len(floors) else hi
            if lower or i==0:
                wall((x,y+.7,(top+z)/2),(2.9,.11,top-z))
                panel(n,'level'+str(1 if i else 0),x,y+.63,z+1.52,1.19,.37)
            else:
                door(x,y+.7,z,i+1)
                if top-z>2.37:box(n,'enamel',(x,y+.7,(top+z+2.37)/2),(2.9,.11,top-z-2.37))
            lum(x,y,z+2.29)
            if lower and i==len(floors)-2:
                for dx in (-.36,.36):
                    rod(n,'steel',(x+dx,y,z+2.32),(x+dx,y,top-.13),.018,8)
            if i==0 or i==len(floors)-1:
                xx=x+(.69 if i==0 else -.69)
                wall((xx,y-.84,z+.54),(1.34,.06,1.08),'frame')
                rod(n,'brass',(xx-.67,y-.84,z+1.1),(xx+.67,y-.84,z+1.1),.024,8)
            if i==len(floors)-1:break
            rise=(top-z)/2
            plate(x-1.45,x+1.45,y-5.38,y-3.95,z+rise)
            panel(n,'level'+str(1 if lower else i+2),x+.69,y-5.31,z+rise+1.52,1.22,.38,1)
            lum(x,y-4.67,z+rise+2.26)
            for k in range(2):
                xx=x+(.69 if k else -.69)
                a,b=(y-3.95,y-.83) if k else (y-.83,y-3.95)
                h=z+k*rise
                floor('StairRamps',xx-.65,xx+.65,a,b,h,h+rise)
                for j in range(10):
                    yy=a+(b-a)*(j+.5)/10
                    zz=h+rise*(j+1)/10
                    box(n,'frame',(xx,yy,zz-.09),(1.302,.312,.18))
                    box(n,'edge',(xx,yy-(b-a)*.043,zz+.003),(1.30,.036,.006))
                for s in [-.61,.61]:
                    for t in [0,.5,1]:
                        p=V((xx+s,a+t*(b-a),h+t*rise))
                        rod(n,'steel',p,p+V((0,0,1.04)),.021,6)
                    for dz in [.54,1.04]:rod(n,'brass' if dz>1 else 'steel',(xx+s,a,h+dz),(xx+s,b,h+rise+dz),.024,8)
    n='Companionway'
    shaft(1.76,-6.1,levels)
    shaft(-22,-9.02,[-30.675,-27.55,-24.43,-21.31,-18.18],True)
    # Enclosed dogleg underneath the flight deck.
    n='HangarPassage'
    z=-18.18
    plate(-20.55,.31,-6.84,-5.46,z)
    plate(-20.55,-19.15,-9.77,-6.84,z)
    for x,y,w,d in [(-10.12,-5.46,20.86,.08),(-9.42,-6.84,19.46,.08),(-20.55,-6.87,.08,2.82),(-19.15,-8.30,.08,2.92),(-19.85,-9.77,1.4,.08)]:
        wall((x,y,z+1.16),(w,d,2.32))
    box(n,'linen',(-10.12,-6.15,z+2.33),(20.86,1.45,.09))
    box(n,'linen',(-19.85,-8.31,z+2.33),(1.46,2.95,.09))
    for x in range(-19,1,3):
        lum(x,-6.13,z+2.24)
        if x in (-16,-10,-4):
            box(n,'frame',(x+1.5,-5.518,z+1.51),(1.21,.036,.41))
            panel(n,'level1',x+1.5,-5.54,z+1.51,1.16,.36)
        for yy in [-6.78,-5.52]:
            box(n,'frame',(x,yy,z+1.12),(.057,.05,2.24))
    for j in range(3):
        rod(n,'steel',(-20.48,-5.65-.1*j,z+2.17),(.23,-5.65-.1*j,z+2.17),.037,8)
    # Enclosed access to the existing fenced signal platform. Only the
    # stair opening interrupts the roof. A sliding steel lid closes at rest.
    n='SignalAccess'
    cut(O['island'],(-1.38,-11.15,5.09),(-.04,-6.89,5.32))
    cut(O['bridge'],(-1.38,-11.15,5.09),(-.04,-6.89,5.32))
    plate(-1.4,.31,-6.94,-5.39,2.66)
    floor('StairRamps',-1.36,-.06,-6.93,-11.13,2.66,5.245)
    for j in range(15):
        zz=2.66+2.585*(j+1)/15
        box(n,'frame',(-.71,-7.07-.28*j,zz-.09),(1.3,.28,.18))
        box(n,'edge',(-.71,-6.948-.28*j,zz+.003),(1.3,.035,.006))
    for x in [-1.4,-.02]:
        wall((x,-9.03,3.90),(.08,4.26,2.48))
        rod(n,'brass',(x,-6.93,3.63),(x,-11.13,6.215),.027,8)
        for j in range(5):
            v=V((x,-6.93-1.05*j,2.66+.64625*j))
            rod(n,'frame',v,v+V((0,0,.97)),.021,8)
    wall((-1.4,-6.14,3.84),(.08,1.55,2.36))
    wall((-.56,-5.38,3.84),(1.76,.08,2.36))
    wall((-.71,-11.18,3.88),(1.45,.07,2.44))
    panel(n,'level9',-.68,-5.432,4.16,1.13,.35)
    lum(-.67,-6.12,4.91)
    plate(-1.62,.06,-13.65,-11.13,5.245)
    for x in [-1.62,.06]:solid((x,-12.38,6.24),(.08,2.54,2))
    solid((-.78,-13.65,6.24),(1.7,.1,2))
    for x in [-1.4,-.02]:solid((x,-9.03,5.86),(.065,4.19,1.45))
    seat('Signal Watch',-.73,-12.65,5.245)
    pivots['SignalLid']=(-.71,-9.03,5.215)
    box('SignalLid','IslandShell',pivots['SignalLid'],(1.4,4.29,.055))
    for name in ['SignalLid','HangarHatch','FlagHatch','FlightHatch']:
        ET.SubElement(nodes,'Node',Name=name,Mask='3',IslandFit='1')
    def hatch(name,x,y,z):
        pivots[name]=(x,y,z)
        for offset in [-.565,.565]:
            box('IslandFrames' if z> -10 else n,'steel',(x,y+offset,z+1.045),(.126,.072,2.09))
        box(name,'IslandShell',(x,y,z+.54),(.067,1.10,1.08))
        box(name,'IslandShell',(x,y,z+2.0),(.067,1.10,.22))
        for offset in [-.492,.492]:
            box(name,'frame',(x,y+offset,z+1.48),(.07,.117,.82))
        face(name,'glass',[(x,y+t,z+h) for t,h in [(.44,1.07),(-.44,1.07),(-.44,1.9),(.44,1.9)]])
        for side in (-1,1):
            box(name,'edge',(x+.035*side,y,z+.13),(.005,1.06,.039))
            rod(name,'brass',(x+.056*side,y+.38,z+.7),(x+.056*side,y+.38,z+1.03),.019,8)
    n='LowerCompanion'
    hatch('HangarHatch',-23.46,-9.02,-30.675)
    for t in [-.66,.66]:wall((-23.45,-9.02+t,-29.62),(.13,.19,2.11))
    box(n,'frame',(-23.46,-9.02,-28.49),(.23,1.52,.19))
    seat('Hangar Control',-24.5,-9.05,-30.675)
    # Reuse the original raked upper and lower glazing boundaries.
    o=O['bridge'];bm=bmesh.new();bm.from_mesh(o.data);remove=[]
    banks=[]
    curved=0
    window_edges=set()
    for f in bm.faces:
        pts=[local(o.matrix_world@v.co) for v in f.verts]
        a=min(v.z for v in pts);b=max(v.z for v in pts)
        # Nine raked panes of the rounded port lookout below Flag Bridge.
        if abs(a+4.805)<.01 and abs(b+3.468)<.01 and max(p.x for p in pts)<-3.34 and min(p.x for p in pts)<-4 and all(-2.72<p.y<2.2 for p in pts):
            curved+=1
            face('IslandWindows','glass',pts,[(.15,.15),(.85,.15),(.5,.85)])
            remove.append(f)
            for e in f.edges:
                v,w=[local(o.matrix_world@p.co) for p in e.verts]
                key=tuple(sorted(tuple(round(t,3) for t in p) for p in (v,w)))
                if key in window_edges:continue
                window_edges.add(key)
                if abs(v.z-w.z)<.01 or (v.xy-w.xy).length<.28:
                    rod('IslandFrames','IslandShell',v,w,.037,8)
            continue
        if not (abs(a+1.39)<.03 and abs(b+.34)<.03 or abs(a-3.61)<.03 and abs(b-5.01)<.03):continue
        if min(p.y for p in pts)<-5.5 or max(p.x for p in pts)>9.6:continue
        if max(v.x for v in pts)< -4.7 and min(v.y for v in pts)>-2.3 and max(v.y for v in pts)>1.5 and min(v.y for v in pts)<0:
            remove.append(f);continue
        face('IslandWindows','glass',pts,[(.15,.15),(.85,.15),(.5,.85)])
        banks.append(pts)
        remove.append(f)
        for e in f.edges:
            v,w=[local(o.matrix_world@v.co) for v in e.verts]
            if abs(v.z-w.z)<.01 or (v.xy-w.xy).length<.86:
                rod('IslandFrames','IslandShell',v,w,.041,8)
    assert curved==18, curved
    print('Converted glazing',len(remove))
    bmesh.ops.delete(bm,geom=remove,context='FACES');bm.to_mesh(o.data);bm.free()

    # Fit intermediate uprights to the unmodified source perimeter.
    for pts in banks:
        low=[p for p in pts if p.z<sum(v.z for v in pts)/3]
        if len(low)!=2:continue
        high=next(p for p in pts if p not in low)
        mate=next((ps for ps in banks if high in ps and ps is not pts and any(v in ps for v in low)),None)
        if not mate:continue
        ends=[v for v in mate if abs(v.z-high.z)<.01]
        if len(ends)!=2:continue
        if (low[0]-ends[0]).length>(low[0]-ends[1]).length:ends.reverse()
        count=round((low[0]-low[1]).length/1.12)
        for j in range(1,count):
            rod('IslandFrames','IslandShell',low[0].lerp(low[1],j/count),ends[0].lerp(ends[1],j/count),.044,8)
    # Gallery plate returns belong to the outer shell, not the lower stairs.
    n='IslandFrames'
    for high in [False,True]:
        a,b,c,d=((-5.245,-1.96,1.56,3.61) if high else (-4.771,-.486,1.923,-1.39))
        u,v,w,h=((-5.95,-2.22,1.92,5.01) if high else (-5.245,-.75,2.28,-.34))
        cy=-.66 if high else .65
        z=2.66 if high else -2.72
        cut(o,(a-.03,cy-.55,z-.002),(a+.03,cy+.55,d+.005))
        hatch('FlightHatch' if high else 'FlagHatch',a+.068,cy,z)
        for sign,lo,hi in [(-1,b,v),(1,c,w)]:
            y=cy+.55*sign
            face('IslandWindows','glass',[(a,lo,d),(a,y,d),(u,y,h),(u,hi,h)][::sign])
            rod('IslandFrames','frame',(a,y,d),(u,y,h),.042,8)
            face('IslandFrames','frame',[(a,y,d),(u,y,h),(a,y,h)])
        box('IslandFrames','IslandShell',(a,cy,(z+2.08+h)/2),(.08,1.13,h-z-2.08))
        edge=-6.43 if high else -5.35
        plate(edge,a+.12,cy-.94,cy+.94,z)
        for yy in [cy-.94,cy+.94]:solid(((edge+a)/2,yy,z+1),(.12+a-edge,.06,2))
        solid((edge,cy,z+1),(.045,1.89,2))
        # The continuous outer rail now follows the surveyed edge.
        for yy in (cy-.91,cy+.91):
            for dz in [.47,.86,1.268]:
                rod('IslandFrames','IslandShell',(edge,yy,z+dz),(a,yy,z+dz),.018,6)
    def station(x,y,z,screen,accent):
        nonlocal n
        wall((x,y,z+.42),(1.48,.63,.84),'frame')
        soft(n,'trim',(x,y,z+.861),(1.56,.72,.062),.026)
        scale=.68 if z==2.66 else 1.
        mid=z+(1.21 if scale<1 else 1.34)
        for dx in [-.62*scale,.62*scale]:
            rod(n,'steel',(x+dx,y+.17,z+.9),(x+dx,y+.17,mid+.2*scale),.026,8)
        soft(n,'trim',(x,y+.13,mid),(1.38*scale,.15,.87*scale),.038,True)
        panel(n,screen,x,y+.05,mid,1.27*scale,.794*scale)
        housing=n
        n='HangarTrim' if housing=='LowerCompanion' else ('AftTrim' if housing.startswith('Aft') else 'ConsoleTrim')+housing[-1]
        box(n,accent,(x,y-.34,z+.83),(1.45,.025,.045))
        for off in [-.34,.34]:
            box(n,'steel',(x+off,y-.341,z+.45),(.63,.047,.6))
            for j in range(5):box(n,'trim',(x+off,y-.37,z+.28+j*.034),(.44,.011,.015))
            rod(n,'trim',(x+off-.105,y-.388,z+.65),(x+off+.105,y-.388,z+.65),.015,6)
        rod(n,'trim',(x-.678,y-.12,z+1.12),(x-.678,y-.12,z+1.43),.029,8)
        for dz in [1.11,1.44]:rod(n,'black',(x-.678,y-.13,z+dz),(x-.678,y-.046,z+dz),.056,10)
        for j in range(8):
            xx=x-.59+j*.084
            box(n,'black',(xx,y-.15,z+.91),(.071,.094,.036))
            box(n,'green' if j==2 else 'steel',(xx,y-.14,z+.934),(.047,.058,.014))
        for j in range(3):
            xx=x+.27+j*.145
            rod(n,'rubber',(xx,y-.14,z+.89),(xx,y-.14,z+.96),.042,10)
            box(n,'linen',(xx,y-.12,z+.961),(.007,.031,.004))
        n=housing
    def stool(x,y,z):
        solid((x,y,z+.5),(.55,.52,1))
        rod(n,'frame',(x,y,z),(x,y,z+.06),.31,16)
        rod(n,'steel',(x,y,z),(x,y,z+.62),.076,12)
        soft(n,'leather',(x,y,z+.64),(.51,.49,.13),.05)
        soft(n,'leather',(x,y-.22,z+.98),(.51,.12,.65),.05,True)
        for s in [-1,1]:
            box(n,'frame',(x+s*.27,y,z+.78),(.043,.27,.23))
            box(n,'trim',(x+s*.27,y,z+.915),(.071,.39,.049))
    def table(x,y,z,key):
        wall((x,y,z+.4),(1.55,1.08,.8),'teal')
        soft(n,'trim',(x,y,z+.83),(2,1.31,.09),.042)
        floor(n,x-.94,x+.94,y-.587,y+.587,z+.879,m=key)
        for s in [-1,1]:rod(n,'brass',(x-.96,y+s*.62,z+.9),(x+.96,y+s*.62,z+.9),.018,8)
    for i,z in enumerate(levels[1:],2):
        if i==7:continue
        n='IslandRoom'+str(i)
        ET.SubElement(nodes,'Node',Name=n,Mask='1',IslandFit='1')
        accent=['teal','brass','blue'][i%3]
        l,r,t=(-1.55,6.08,1.54)
        if i==8:l,r,t=-5.17,3.25,1.51
        if i==6:l,r,t=-4.71,8.84,2.61
        if i in (6,8):
            # Walk on the original slabs with a thin nonskid liner.
            plate(-1.69,r,-5.32,t,z)
            plate(l,-1.69,-1.92,t,z)
            for x,y,w,d in [(l,.01,.06,3.9),(r,-1.3,.06,7.9),((l+r)/2,t,r-l,.06),((l-1.69)/2,-1.92,-1.69-l,.06),(-1.69,-3.63,.06,3.46)]:
                if x==l:
                    cy=-.66 if i==8 else .65
                    for lo,hi in [(-1.94,cy-.52),(cy+.52,1.96)]:
                        solid((x,(lo+hi)/2,z+1.1),(w,hi-lo,2.2))
                else:solid((x,y,z+1.1),(w,d,2.2))
            box(n,'enamel',(-1.64,-3.64,z+1.18),(.08,3.36,2.36))
        else:
            plate(l,r,-5.32,t,z)
            for x in ((r,) if i==5 else (l,r)):wall((x,-1.65 if i==2 and x==l else -1.89,z+1.22),(.09,6.4 if i==2 and x==l else 6.9,2.44))
            wall(((l+r)/2,t,z+1.22),(r-l,.11,2.44))
        if i==5:
            # The weather office opens into the original curved observation bay.
            cut(O['island'],(-2.04,-1.87,z-.01),(-1.69,-.54,z+2.16))
            for a,b in [(-5.34,-1.87),(-.54,1.56)]:
                wall((l,(a+b)/2,z+1.22),(.09,b-a,2.44))
            for y in (-1.87,-.54):
                box(n,'frame',(-1.75,y,z+1.08),(.51,.073,2.16))
                rod(n,'brass',(-1.46,y,z+.78),(-1.46,y,z+1.49),.019,8)
            box(n,'frame',(-1.75,-1.205,z+2.25),(.51,1.41,.2))
            box(n,'edge',(-1.74,-1.205,z+.047),(.05,1.26,.008))
            floor('StairLandings',-2.02,l,-1.87,-.54,z+.04)
            n='LookoutFit'
            ring=[(-1.99,-2.39),(-3.36,-2.39),(-4.12,-2.35),(-4.79,-1.96),(-5.29,-1.37),
                  (-5.55,-.64),(-5.55,.12),(-5.29,.85),(-4.79,1.44),(-4.12,1.83),(-3.36,1.9),(-1.99,1.9)]
            ring=[(-3.4+(x+3.4)*.976,-.26+(y+.26)*.976) if x< -2 else (x,y) for x,y in ring]
            for a,b in zip(ring,ring[1:]+ring[:1]):
                p,q=V((*a,z+.04)),V((*b,z+.04))
                face('StairLandings','deckmat',[q,p,(-3.4,-.26,z+.04)])
                face(n,'linen',[p+V((0,0,2.67)),q+V((0,0,2.67)),(-3.4,-.26,z+2.71)])
                if b==ring[0]:continue
                mid=(p+q)*.5
                solid(mid+V((0,0,1)),(.08,(p-q).length,2))
                barriers[-1].set('Yaw',str(math.degrees(math.atan2(p.x-q.x,q.y-p.y))))
                h=V((0,0,1.23))
                face(n,'enamel',[p,q,q+h,p+h])
                rod(n,'trim',p+h,q+h,.041,8)
                rod(n,'brass',p*.97+V((-.102,-.008,1.03+z*.03)),q*.97+V((-.102,-.008,1.03+z*.03)),.024,8)
            seat('Weather Lookout',-3.54,-.26,z+.04)
            for xx in [-3.2,-4.48]:lum(xx,-.26,z+2.65)
            wall((-2.46,.83,z+.46),(.88,1.35,.92),'frame')
            box(n,'trim',(-2.46,.83,z+.95),(1,1.46,.06))
            floor(n,-2.85,-2.07,.23,1.43,z+.986,m='ShipNavDisplay')
            rod(n,'steel',(-4.31,-.26,z+.04),(-4.31,-.26,z+1.19),.056,12)
            rod(n,'frame',(-4.31,-.26,z+1.19),(-4.31,-.26,z+1.26),.174,16)
            for y in (-.33,-.19):
                rod(n,'steel',(-4.59,y,z+1.38),(-4.51,y,z+1.38),.078,12)
                rod(n,'black',(-4.60,y,z+1.38),(-4.592,y,z+1.38),.065,12)
                rod(n,'trim',(-4.57,y,z+1.38),(-4.12,y,z+1.38),.063,12)
                rod(n,'rubber',(-4.17,y,z+1.38),(-4.08,y,z+1.38),.043,10)
            rod(n,'steel',(-4.31,-.26,z+1.25),(-4.31,-.26,z+1.38),.051,8)
            solid((-4.31,-.26,z+.68),(.47,.31,1.36))
            n='IslandRoom5'
        for x1,x2 in [(-1.59,.31),(3.21,r)]:
            if x2-x1>.1 and (i!=2 or x1>0):wall(((x1+x2)/2,-5.31,z+1.17),(x2-x1,.11,2.34))
        box(n,'linen',((r-1.57)/2,-1.89,z+2.395),(r+1.57,6.89,.058))
        for y in [-4.51,-2.66,-.82,.96]:
            box(n,'frame',((r-1.57)/2,y,z+2.323),(r+1.57,.052,.085))
            for x in ([-.72,2.48] if i==8 else [-.68,2.18,4.92]):lum(x,y,z+2.267)
        for x in [-1.33,-1.22,-1.11]:
            rod(n,'steel',(x,-5.17,z+2.24),(x,1.42,z+2.24),.033,8)
        panel(n,'level'+str(i),-.67,-4.81 if i==2 else -5.244,z+1.69,1.52,.474,1)
        for x in ([] if i==2 else [-1.12,-.55,.02]):
            wall((x,-4.99,z+.57),(.55,.47,1.14),'frame')
            box(n,'enamel',(x,-4.74,z+.57),(.51,.034,1.06))
            box(n,'trim',(x+.17,-4.705,z+.62),(.025,.036,.17))
            for j in range(3):box(n,'trim',(x,-4.72,z+.85+j*.043),(.31,.01,.014))
        if i==8:
            for x in (-3.45,-1.52):
                stool(x,-.73,z)
                station(x,.68,z,'IslandOps' if x< -2 else 'ShipTrafficPlot',accent)
            seat('Air Boss',-3.45,-.73,z);seat('Mini Boss',-1.52,-.73,z)
            station(1.62,.71,z,'ShipNavDisplay',accent)
            panel(n,'level9',2.69,-5.21,z+1.55,.83,.258,1)
        else:
            if i<6:
                for j in range(8):
                    box(n,'steel',(-1.44+1.05*j,1.47,z+1.16),(.026,.033,2.32))
                box(n,'frame',(2.28,1.43,z+.14),(7.49,.08,.24))
                for dz in [2.16,2.24]:
                    rod(n,'frame',(-1.39,1.34,z+dz),(5.95,1.34,z+dz),.031,8)
                for j in range(5):box(n,accent,(5.991,-4.52+j*1.25,z+1.08),(.094,1.2,.12))
                rod(n,'red',(5.78,-1.35,z+.27),(5.78,-1.35,z+.91),.112,14)
                rod(n,'black',(5.78,-1.35,z+.91),(5.78,-1.35,z+1.04),.052,8)
                rod(n,'linen',(5.78,-1.35,z+.59),(5.78,-1.35,z+.72),.115,14)
            if i in (2,4,5):
                x=3.32 if i==4 else 2.14
                width=3.59 if i==4 else 2.48
                box(n,'frame',(x,1.37,z+1.17),(width+.12,.13,1.52))
                panel(n,{2:'DeckBoard',4:'ShipNavDisplay',5:'IslandOps'}[i],x,1.292,z+1.17,width,1.39)
                box(n,accent,(x,1.257,z+.41),(width+.12,.164,.066))
            if i==4:
                for xx in (2.96,3.86,4.76):stool(xx,-.75,z)
            if i==6:
                table(2.36,-.1,z,'FlagPlot')
                stool(2.33,-1.14,z)
            if i==3:
                for xx in [3.82,4.52,5.22]:
                    wall((xx,1.01,z+1.03),(.69,.75,2.06),'frame')
                    for k in range(6):
                        h=z+.23+k*.302
                        box(n,'trim',(xx,.62,h),(.63,.055,.26))
                        panel(n,'order',xx,.588,h+.04,.32,.082)
                        for j in range(4):box(n,'green' if j!=1 else 'edge',(xx-.17+j*.105,.584,h-.061),(.041,.018,.031))
            stations=[(-.28,'FlagPlot' if i==6 else 'IslandOps')]
            if i!=4:stations.append((2.15 if i==3 else 4.72,'ShipNavDisplay' if i==5 else 'ShipTrafficPlot'))
            for x,key in stations:
                station(x,.81,z,key,accent)
                stool(x,-.27,z)
            seat({2:'Flight Deck Control',3:'Communications',4:'Air Operations',5:'Aviation Weather',6:'Flag Bridge'}[i],-.28,-.27,z)
            if i==3:
                for x in [3.87,4.57,5.27]:
                    wall((x,-4.81,z+1.01),(.65,.68,2.02),'trim')
                    for j in range(8):
                        box(n,'steel',(x,-4.45,z+.19+.224*j),(.61,.042,.20))
                        box(n,'black',(x,-4.42,z+.19+.224*j),(.38,.02,.135))
                        box(n,'green',(x+.25,-4.42,z+.19+.224*j),(.029,.02,.024))
            else:
                table(4.53,-2.94,z,{2:'DeckBoard',4:'diagram',5:'IslandOps',6:'ShipNavDisplay'}[i])
                if i==2:table(-.31,-2.94,z,'HangarBoard')
                if i==6:
                    stool(-3.42,-.53,z)
                    station(7.49,1.7,z,'ShipNavDisplay','brass')
            if i<6:
                panel(n,'level'+str(i),2.14,1.30,z+2.075,1.67,.29)
                panel(n,'diagram',4.55,-5.23,z+1.53,2.3,.78,1)
    # Small movable counters above the illuminated position marks.
    for j in range(8):
        token='DeckToken'+str(j)
        ET.SubElement(nodes,'Node',Name=token,Mask='1',IslandFit='1')
        x,y,h=4.53,-2.94,deck+.886
        pivots[token]=(x,y,h)
        box(token,'linen',(x,y,h),(.009,.059,.011))
        box(token,'linen',(x,y,h+.002),(.05,.012,.005))
        box(token,'brass',(x,y-.023,h+.006),(.023,.008,.006))
        box(token,'trim',(x,y+.013,h+.007),(.006,.012,.005))
    n='LowerCompanion'
    station(-24.55,-7.95,-30.675,'IslandOps','edge')
    panel(n,'level0',-24.55,-7.94,-28.71,1.38,.425)
    box(n,'frame',(-24.55,-7.91,-28.71),(1.43,.046,.46))
    lum(-24.55,-8.12,-28.38)
    def select(name):
        nonlocal n
        n=name
    fit_aft(levels,select,seat,station,stool,table,solid,wall,lum,nodes,barriers)
island_levels()
