"""Phase 11. All locations are in metres relative to the helm floor."""
# Centres of the original textured coamings and the new outboard access hatches.
aft_entries={
    2:[(-1.91,-11.15),(-1.89,-16.80),(-1.46,-20.36),(6.37,-8.47),(6.37,-22.45)],
    6:[(-1.91,-8.26),(-1.89,-17.10),(6.37,-16.45)],
    7:[(-1.91,-8.26),(-1.89,-17.10),(6.37,-16.45)],
    8:[(-1.84,-17.10),(6.47,-16.45)]}
def fit_aft(levels,select,seat,station,stool,table,solid,wall,lum,nodes,barriers):
    def label(x,y,h,m,w=1.07,sign=-1):
        # Alongside a longitudinal passage. Readable from the aisle.
        a=w*.5*sign
        face(n,m,[(x,y-a,h-w*.156),(x,y+a,h-w*.156),(x,y+a,h+w*.156),(x,y-a,h+w*.156)])
    def span(x,a,b):
        if b-a>.01:wall((x,(a+b)*.5,z+1.15),(.085,b-a,2.30))
    def bulkhead(x,a,b,openings):
        for y in sorted(openings):
            span(x,a,y-.575)
            wall((x,y,z+2.22),(.085,1.15,.16),'frame')
            for s in [-1,1]:
                box(n,'frame',(x,y+s*.573,z+1.07),(.13,.055,2.14))
            box(n,'edge',(x,y,z+.004),(.115,1.12,.008))
            a=y+.575
        span(x,a,b)
    def cross(y,a,b):
        wall(((a+b)*.5,y,z+1.15),(b-a,.09,2.3))
    def slab(l,r,a,b):
        floor('StairLandings',l,r,a,b,z)
        # The foot of the foremast dips 11 mm into the nominal overhead on 08.
        box(n,'linen',((l+r)/2,(a+b)/2,z+2.318),(r-l,b-a,.105 if i==8 else .055))
        box(n,'frame',((l+r)/2,(a+b)/2,z-.068),(r-l,b-a,.11))
    def guard(a,b,gate=False):
        x,y=a;u,v=b
        solid(((x+u)/2,(y+v)/2,z+1),(.055,math.hypot(u-x,v-y),2))
        barriers[-1].set('Yaw',str(math.degrees(math.atan2(x-u,v-y))))
        if gate:
            for p,q in (a,b):
                rod('IslandFrames','IslandShell',(p,q,z),(p,q,z+1.25),.03,8)
            for h in [.16,.56,.89,1.24]:
                rod('IslandFrames','IslandShell',(x,y,z+h),(u,v,z+h),.021,8)
            rod('IslandFrames','frame',(x,y,z+.18),(u,v,z+1.21),.019,6)
    def bulwark(a,b,flip=False):
        guard(a,b)
        # Keep the outer face and silhouette. Line the old low-resolution
        # inner face and run a continuous grab rail along the walking side.
        if flip:a,b=b,a
        p,q=V((*a,z)),V((*b,z))
        up=V((0,0,1))
        normal=(q-p).cross(up).normalized()
        face('AftRails','frame',[p,q,q+up*1.40,p+up*1.40])
        top=p+up*1.399;end=q+up*1.399
        face('AftRails','frame',[top,end,end-normal*.124,top-normal*.124])
        rod('AftRails','trim',p+up*.097,q+up*.097,.032,6)
        rod('AftRails','steel',p+up*1.40,q+up*1.40,.023,6)
        offset=up*1.04+normal*.068
        rod('AftRails','steel',p+offset,q+offset,.024,8)
        count=math.ceil((p-q).length/1.52)
        for t in range(count):
            c=p.lerp(q,(t+.5)/count)
            rod('AftRails','steel',c+up*.98,c+offset,.016,6)
            rod('AftRails','frame',c,c+up*1.40,.022,5)
    def gallery(path):
        # Stations are (fore/aft, left, right). The original shell stays underneath.
        for (y,l,r),(b,ll,rr) in zip(path,path[1:]):
            face('StairLandings','deckmat',[(l,y,z),(ll,b,z),(rr,b,z),(r,y,z)])
            if l<0:
                bulwark((l,y),(ll,b),True)
                if y<=-18.8:guard((r,y),(rr,b))
            else:
                bulwark((r,y),(rr,b))
                if y<=-27:guard((l,y),(ll,b))
        for y,l,r in ([path[0],path[-1]] if i==6 else [path[0]]):
            guard((l,y),(r,y),True)
    def balconies():
        if i==6:
            gallery([(-6.58,-3.58,-1.94),(-18.8,-3.58,-1.94),(-19.48,-2.74,-1.74),(-24.8,-1.04,-.22)])
            gallery([(-6.64,6.53,8.22),(-27.84,6.53,8.22)])
            return
        # 07 and 08 have an uninterrupted deck around the after face.
        turn=-29.06
        end=.07 if i==8 else .92
        gallery([(-6.58,-2.795,-1.94),(-18.9,-2.795,-1.94),
                 (-27.5,-1.30,-.32 if i==8 else .54),(turn,-1.02,end)])
        gallery([(-14.12 if i==8 else -6.64,6.53,8.22),(-27.5,6.53,8.22),(turn,6.53,8.22)])
        guard((end,turn),(6.53,turn))
        edge=[(-1.02,turn),(-.51,-31.76),(8.22 if i==8 else 6.68,-31.76)]
        if i==7:edge.append((8.22,-30.15))
        edge.append((8.22,turn))
        face('StairLandings','deckmat',[(x,y,z) for x,y in edge])
        for a,b in zip(edge,edge[1:]):bulwark(a,b,True)
    def access(x,y,j):
        side=1 if x>0 else -1
        liner=6.02 if x>0 else (-.94 if y<-19 else -1.59)
        # The last port opening is in the sloping aft wall. Fit a deeper
        # rectangular reveal inside the original panel there.
        skew=x<0 and y<-19
        for obj in ('island_details','island_details.001','island_details_2'):
            cut(O[obj],(x-.48,y-.68,z-.09),(x+.48,y+.68,z+2.49))
        if skew:
            # The painted open leaf on the angled wall extends farther
            # outboard and forward than the flat coaming on this deck.
            cut(O['island_details'],(-2.20,-19.94,z+.05),(-1.70,-18.98,z+2.36))
        if (side<0 and (i==8 or i==6 and y>-10 or i==2 and y>-12)) or (side>0 and i==2 and y>-12):
            off=1 if side<0 else -1
            cut(O['island_details'],(x-.51,y+off-.52,z-.035),(x+.51,y+off+.52,z+2.25))
        cut(O['island'],(x-.26,y-.545,z-.012),(x+.26,y+.545,z+2.14))
        far=x+side*(.215 if skew else .042)
        mid=(far+liner)*.5
        depth=abs(far-liner)
        for d in [-1,1]:
            box('AftFrames','IslandShell',(mid,y+d*.55,z+1.08),(depth,.077,2.16))
        box('AftFrames','IslandShell',(mid,y,z+2.14),(depth,1.18,.096))
        box('AftFrames','edge',(mid,y,z+.009),(depth,1.12,.018))
        # Rounded steel brow, recessed sliding leaf and dogging wheel.
        name='AftHatch'+str(i)+'_'+str(j)
        ET.SubElement(nodes,'Node',Name=name,Mask='3',IslandFit='1')
        pivot=x-side*(.214 if skew else .135)
        pivots[name]=(pivot,y,z)
        def ring(px,w,h,r):
            return [V((px,y+sy*(w-r)+r*cos(a),z+1.07+sz*(h-r)+r*sin(a)))
                    for k,(sy,sz) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)])
                    for a in [(k+t/4)*pi/2 for t in range(5)]]
        rim=ring(far,.515,1.055,.18)
        band('AftFrames','frame',rim,ring(far,.63,1.097,.02))
        band('AftFrames','steel',rim,ring(liner,.515,1.055,.18))
        band('AftFrames','frame',ring(liner,.515,1.055,.18),ring(liner,.60,1.085,.018))
        box(name,'frame',(pivot,y,z+1.07),(.046,1.125,2.14))
        for s in [-1,1]:
            px=pivot+s*.026
            face(name,'enamel',ring(px,.526,1.044,.195)[::s])
            for h in [.4,1.70]:
                box(name,'steel',(px+s*.012,y,z+h),(.024,.93,.041))
            hub=V((px+s*.065,y,z+1.04))
            rod(name,'brass',(px,y,z+1.04),hub,.034,8)
            for k in range(12):
                def point(t):return hub+V((0,.145*cos(t*pi/6),.145*sin(t*pi/6)))
                rod(name,'trim',point(k),point(k+1),.012,5)
                if k%3==0:rod(name,'steel',hub,point(k),.01,5)
        # The directory is printed on the door so it travels with the leaf.
        for s in [-1,1]:
            px=pivot+s*.029
            face(name,'level11' if i==2 else 'level19',[(px,y+s*t,z+h) for t,h in [(-.36,1.30),(.36,1.30),(.36,1.525),(-.36,1.525)]])
        floor('StairLandings',min(liner,x+side*.025),max(liner,x+side*.025),y-.54,y+.54,z)
    for i,base in enumerate(levels[1:],2):
        z=base+.042
        n='AftPass'+str(i);select(n)
        entries=aft_entries.get(i,[])
        port=[y for x,y in entries if x<0]
        star=[y for x,y in entries if x>0]
        # The path around the shaft connects to its forward landings.
        slab(3.21,6.02,-11.55,-5.39)
        cross(-5.44,3.24,6.02)
        slab(-1.59,6.02,-18.56,-11.55)
        slab(-.94,6.02,-21.65,-18.56)
        slab(1.12,6.02,-26.25,-21.65)
        bulkhead(6.02,-26.25,-5.39,star)
        cross(-26.2,1.12,6.02)
        span(1.12,-26.25,-21.65)
        cross(-21.65,-.94,1.12)
        bulkhead(-.94,-21.65,-18.56,[y for y in port if y<-19])
        cross(-18.56,-1.59,-.94)
        if i in (2,6,7):
            stop=-7.12 if i==2 else -5.43
            slab(-1.59,.31,-11.55,stop)
            cross(stop,-1.59,.31)
        else:
            stop=-11.55
            cross(stop,-1.59,.31)
        bulkhead(-1.59,-18.56,stop,[y for y in port if y>-19])
        # A second door on the opposite side creates a loop around the room.
        for x in (.085,3.355):
            bulkhead(x,-19.27,-13.44,[-14.68])
            label(x+(.075 if x>2 else -.075),-16.11,z+1.57,'level'+str(i+10),1.42,1 if x>2 else -1)
        cross(-13.44,.085,3.355);cross(-19.27,.085,3.355)
        panel(n,'level'+str(i+10),1.72,-13.384,z+1.58,1.79,.56,1)
        panel(n,'level10',4.48,-5.492,z+1.62,1.19,.37)
        panel(n,'level'+str(i),1.74,-11.56,z+1.62,1.39,.43)
        for x,y in [(4.55,-6.55),(4.55,-9.4),(4.55,-12.52),(4.55,-15.73),(4.55,-18.91),
                    (1.72,-12.5),(-.75,-12.5),(-.75,-15.91),(1.63,-20.35),(4.55,-21.4),
                    (4.55,-24.58),(2.22,-24.58)]:
            lum(x,y,z+2.245)
        if i in (2,6,7):lum(-.72,-8.73,z+2.245)
        for x in [3.57,3.69,3.81]:
            rod(n,'steel',(x,-26.1,z+2.13),(x,-5.55,z+2.13),.037,8)
        for y in [-7.55,-10.5,-13.38,-16.86,-19.86,-23.67]:
            box(n,'frame',(4.7,y,z+2.24),(2.52,.055,.084))
        for j,(x,y) in enumerate(entries):access(x,y,j)
        if i>=6:balconies()

        # A common damage-control station and switchboard in the after recess.
        for x in [1.68,2.56,3.44,4.32,5.20]:
            wall((x,-25.86,z+1),(.86,.55,2),'frame')
            box(n,'steel',(x,-25.57,z+1),(.80,.038,1.88))
            box(n,'trim',(x,-25.54,z+1.46),(.61,.04,.28))
            for k in range(5):
                box(n,'black',(x,-25.539,z+.27+.05*k),(.52,.016,.021))
                box(n,'green' if k==0 else 'rubber',(x+.22-k*.11,-25.51,z+1.47),(.067,.03,.085))
            rod(n,'trim',(x-.29,-25.5,z+.79),(x-.29,-25.5,z+1.09),.02,6)
        wall((2.27,-21.9,z+1), (2.02,.45,2),'teal')
        panel(n,'diagram',2.27,-21.664,z+1.49,1.83,.63,1)
        for x in (1.68,2.27,2.86):
            rod(n,'red',(x,-22.31,z+.19),(x,-22.31,z+.85),.127)
            rod(n,'brass',(x,-22.31,z+.85),(x,-22.31,z+.97),.045,8)
            box(n,'black',(x,-22.31,z+.98),(.21,.05,.036))
            box(n,'linen',(x,-22.44,z+.54),(.145,.01,.23))
            rod(n,'rubber',(x+.12,-22.37,z+.9),(x+.18,-22.37,z+.33),.02,6)
        solid((2.27,-22.29,z+.5),(1.86,.35,1))
        panel(n,'level21',3.44,-25.536,z+.958,.66,.206,1)
        for j in range(5):
            x=1.68+.88*j
            box(n,'edge',(x,-25.534,z+1.77),(.22,.01,.052))
        for y in (-7.39,-10.76,-13.36,-18.18,-20.85,-24.75):
            box(n,'steel',(5.95,y,z+1.11),(.074,.064,2.22))
        label(5.958,-10.03,z+1.59,'level29',1.16)
        label(5.958,-19.65,z+1.59,'level29',1.16)
        label(3.285,-8.44,z+1.58,'level'+str(i+10),1.32,1)
        for y in (-7.59,-10.48):
            rod(n,'steel',(3.41,y,z+.77),(3.41,y,z+1.21),.02,8)
            for h in (.77,1.21):rod(n,'frame',(3.26,y,z+h),(3.41,y,z+h),.025,8)
        panel(n,'level20',2.27,-22.135,z+1.56,1.52,.475)
        # Match the forward console kit, with a clear cross aisle at both doors.
        trim='AftTrim'+str(i)
        n='AftRoom'+str(i);select(n)
        for name in [n,'AftPass'+str(i)]:
            ET.SubElement(nodes,'Node',Name=name,Mask='1',IslandFit='1')
        title,graphic,board,accent={
            2:('Deck Services','IslandOps','diagram','edge'),
            3:('Radio Central','ShipTrafficPlot','IslandOps','green'),
            4:('Air Wing Planning','ShipNavDisplay','ShipTrafficPlot','blue'),
            5:('Weather Analysis','ShipNavDisplay','IslandOps','teal'),
            6:('Flag Conference','FlagPlot','ShipNavDisplay','brass'),
            7:("Captain's Ready Room",'ShipNavDisplay','diagram','brass'),
            8:('Signal Office','ShipTrafficPlot','ShipNavDisplay','edge')}[i]
        for y in (-14.58,-17.66):lum(1.72,y,z+2.245)
        h=.78 if board=='diagram' else 1.37
        box(n,'trim',(1.72,-13.546,z+1.29),(2.36,.112,h+.14))
        panel(n,board,1.72,-13.61,z+1.29,2.22,h)
        box(trim,accent,(1.72,-13.61,z+1.26-h*.5),(2.25,.032,.03))
        panel(n,'level'+str(i+10),1.72,-19.21,z+1.76,1.8,.563,1)
        # Reference binders, retained by a raised lip in heavy seas.
        if i in (2,3,5,7,8):
            for h in (.84,1.2):
                box(n,'frame',(1.73,-19.09,z+h),(2.73,.25,.039))
            for j in range(10 if i==7 else 6):
                x=1.65+j*.115
                box(trim,('blue','teal','leather','red')[j//3],(x,-19.074,z+1.014),(.109,.212,.303))
                box(trim,'linen',(x,-18.963,z+1.084),(.076,.008,.096))
            rod(trim,accent,(.38,-18.941,z+.93),(3.08,-18.941,z+.93),.014,6)
        for y in (-15.51,-18.9):
            box(n,'steel',(3.27,y,z+1.13),(.078,.064,2.26))
        # Briefing rail with a printed header, plot cards and magnetic markers.
        if i in (4,5,6):
            box(n,'trim',(.162,-17.34,z+1.43),(.066,2.08,1.19))
            label(.20,-17.34,z+1.76,'level'+str(i+20),1.54,1)
            for k in range(5):
                y=-18.08+k*.37
                box(trim,'linen',(.202,y,z+1.18),(.012,.29,.47))
                box(trim,('red','blue','teal','brass','blue')[k],(.213,y,z+1.36),(.012,.23,.033))
                for j in range(4):box(trim,'steel',(.213,y,z+1.28-j*.06),(.012,.185,.012))
        if i==7:
            label(3.301,-16.58,z+1.62,'level27',1.52)
            # The captain's secondary plot is set into the port bulkhead.
            box(n,'trim',(.165,-16.64,z+1.43),(.074,1.44,.95))
            face(n,'ShipTrafficPlot',[(.208,-16.64+y,z+1.43+h) for y,h in [(-.664,-.415),(.664,-.415),(.664,.415),(-.664,.415)]])
            for h in (.95,1.91):rod(trim,'brass',(.21,-17.36,z+h),(.21,-15.92,z+h),.012,6)
        elif i in (3,8):
            label(3.301,-16.58,z+1.62,'level'+str(i+20),1.48)
        if i in (4,5,6):
            label(3.301,-17.21,z+1.61,'diagram',2.25)
        if i in (4,6):
            table(1.72,-16.55,z,graphic)
            for x in [1.13,2.31]:stool(x,-17.86,z)
            seat(title,1.13,-17.86,z)
            for x in (1.12,2.32):
                box(n,'frame',(x,-19.145,z+.55),(1.16,.14,1.08))
                for j in range(3):box(trim,'steel',(x,-19.06,z+.21+j*.33),(1.09,.04,.28))
        else:
            desk=1.59 if i in (3,8) else 1.31
            station(desk,-16.96,z,graphic,accent)
            stool(desk,-18.08,z);seat(title,desk,-18.08,z)
            if i in (3,8):
                for j in range(3 if i==3 else 2):
                    y=-16.1-j*.77
                    wall((.39,y,z+1),(.51,.75,1.98),'trim')
                    for k in range(7):
                        h=z+.25+.24*k
                        box(n,'steel',(.66,y,h),(.05,.68,.211))
                        box(trim,'black',(.695,y,h),(.027,.42,.125))
                        for dy in [-.26,.26]:
                            rod(trim,'rubber',(.68,y+dy,h),(.74,y+dy,h),.054,8)
                        box(trim,'green' if k%3 else 'edge',(.712,y+.105,h),(.012,.145,.044))
            elif i==7:
                wall((1.31,-16.55,z+.39),(1.5,.18,.78),'leather')
                for h in (.09,.73):box(trim,'brass',(1.31,-16.45,z+h),(1.48,.024,.021))
                for j in range(3):
                    y=-15.94-j*.59
                    solid((2.975,y,z+.39),(.59,.59,.78))
                    soft(n,'leather',(2.975,y,z+.38),(.59,.58,.27),.055)
                    soft(n,'leather',(3.19,y,z+.72),(.19,.58,.61),.05)
            else:
                wall((.46,-15.91,z+.48),(.63,1.08,.96),'steel')
                for j in range(4):
                    box(trim,'trim',(.79,-15.91,z+.17+j*.218),(.043,.82,.039))
                if i==2:label(.156,-15.99,z+1.59,'level22',1.26,1)
