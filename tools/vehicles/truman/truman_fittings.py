"""Arm's-length fittings. Called from tools/vehicles/truman/truman_bridge.py before the contact bake."""
F='BridgeFittings'
def soft(n,m,c,d,r,turn=False,steps=2):
    # Chamfered metalwork or stitched padded shell, with rounded plan corners.
    w,h,t=(d[0],d[2],d[1]) if turn else d
    r=min(r,w*.48,h*.48)
    bevel=min(t*.29,r*.64)
    rings=[]
    for z,b in [(-t/2,bevel),(-t/2+bevel,0),(t/2-bevel,0),(t/2,bevel)]:
        pts=[]
        for j,(sx,sy) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)]):
            for i in range(steps+1):
                a=pi/2*(j+i/steps)
                x=sx*(w/2-r)+(r-b)*cos(a)
                y=sy*(h/2-r)+(r-b)*sin(a)
                pts.append(V(c)+V((x,-z,y) if turn else (x,y,z)))
        rings.append(pts)
    face(n,m,rings[0][::-1])
    face(n,m,rings[-1])
    for a,b in zip(rings,rings[1:]):
        for i in range(len(a)):face(n,m,[a[i-1],a[i],b[i],b[i-1]])
def print_at(n,c,w,h,crop,side=1):
    # Side +1 faces aft bulkhead observer, -1 faces helm, 0 faces ceiling.
    x,y,z=c
    a,b,u,v=crop
    uv=[(i/2048,1-j/2048) for i,j in [(a,v),(u,v),(u,b),(a,b)]]
    face(n,'bridgePrint',[(x+(i if not side else -i*side),y if side else y+j,z+j if side else z)
         for i,j in [(-w/2,-h/2),(w/2,-h/2),(w/2,h/2),(-w/2,h/2)]],uv)
def badge(n,j,c,w,side=1):
    x,y=512*(j%4),640+128*(j//4)
    print_at(n,c,w,w/4,(x+2,y+2,x+510,y+126),side)
def screw(n,x,y,z,r=.004,side=-1):
    rod(n,'steel',(x,y,z),(x,y+side*r*.52,z),r,8)
    box(n,'black',(x,y+side*r*.55,z),(r*1.46,.00045,r*.27))
def fixture(x,y):
    box(F,'trim',(x,y,2.318),(1.34,.265,.07))
    box(F,'linen',(x,y,2.285),(1.27,.228,.034))
    for a in (-1,1):
        box(F,'worklight',(x,y+a*.049,2.263),(1.18,.081,.019))
        box(F,'steel',(x+a*.62,y,2.272),(.054,.245,.045))
        for b in (-1,1):
            box(F,'frame',(x+a*.446,y+b*.115,2.277),(.034,.025,.049))
def chair(x):
    n='WatchStation'
    def post(m,z,t,r):
        rod(n,m,(x,.36,z),(x,.36,t),r,24)
    post('trim',0,.041,.313)
    post('steel',.041,.058,.286)
    post('frame',.058,.136,.167)
    post('steel',.136,.595,.081)
    for z in [.17,.267,.51,.55]:post('rubber',z,z+.028,.097)
    for i in range(8):
        a=i*pi/4
        p=V((x+.241*cos(a),.36+.241*sin(a),.058))
        rod(n,'trim',p,p+V((0,0,.016)),.017,6)
    soft(n,'trim',(x,.554,.25),(.51,.39,.045),.055)
    for j in range(8):box(n,'steel',(x,.46+j*.036,.275),(.43,.009,.009))
    soft(n,'frame',(x,.37,.626),(.57,.52,.106),.074)
    soft(n,'leather',(x,.375,.731),(.57,.519,.135),.067,False,4)
    soft(n,'trim',(x,.112,1.132),(.557,.109,.77),.086,True,4)
    soft(n,'frame',(x,.052,1.16),(.482,.042,.555),.07,True,4)
    soft(n,'trim',(x,.026,1.16),(.422,.017,.494),.054,True)
    for j in range(5):
        box(n,'frame',(x,.013,1.013+.032*j),(.263,.013,.012))
    badge(n,8 if x<5 else 9,(x,.016,1.29),.202,-1)
    for j in range(4):
        z=.868+.161*j
        soft(n,'leather',(x,.213,z),(.43,.128,.159),.04,True,3)
    for s in (-1,1):
        xx=x+.248*s
        soft(n,'leather',(xx,.23,1.135),(.105,.19,.692),.049,True,3)
        rod(n,'frame',(xx,.32,.61),(xx+.064*s,.25,.969),.022)
        soft(n,'trim',(x+.308*s,.38,.955),(.079,.46,.057),.029)
        soft(n,'leather',(x+.308*s,.38,1.006),(.092,.49,.079),.034)
        rod(n,'steel',(x+.135*s,.128,1.44),(x+.135*s,.128,1.594),.016)
        for h in (.943,1.374):screw(n,x+.181*s,.017,h,.009)
        rod(n,'trim',(xx,.326,.866),(xx,.326,1.405),.004,6)
        for j in range(19):
            z=.87+j*.028
            face(n,'linen',[(xx-.0016,.3302,z),(xx-.0016,.3302,z+.014),(xx+.0016,.3302,z+.014),(xx+.0016,.3302,z)])
        rod(n,'frame',(x+s*.079,.624,.273),(x+s*.079,.44,.22),.018)
    soft(n,'leather',(x,.153,1.613),(.427,.187,.196),.075,True,4)
    soft(n,'frame',(x,.057,1.613),(.343,.013,.091),.032,True)
    rod(n,'steel',(x,.35,.59),(x+.29,.57,.566),.009)
    rod(n,'rubber',(x+.29,.57,.566),(x+.319,.638,.556),.02)


def desk_details(x):
    nav=x>0
    n='WatchStation'
    # Desk edge, chart stops and clamped gooseneck.
    box(n,'steel',(x,-4.296,.953),(2.3,.014,.014))
    for i in range(3):
        j=i if nav else 2-i
        z=1.08+i*.158
        print_at(n,(x+.065,-4.773,z),.297,.091,(j*512+1,1665,j*512+511,1818))
        badge(n,10+j,(x-.129,-4.798,z),.079)
        for a in (-.382,.38):screw(n,x+a,-4.799,z,.005,1)
        for a in (-.32,-.22,.306):
            rod(n,'steel',(x+a,-4.792,z),(x+a,-4.779,z),.045,16)
    for a in [.96,1.42]:
        rod(n,'trim',(x+.75,-4.981,a),(x+.75,-4.932,a),.034)
    for j in range(3 if nav else 5):
        xx=x+.49+j*.075
        box(n,['teal','frame','brass','blue','frame'][(j+(1 if nav else 3))%5],(xx,-5.03,1.143),(.071,.22,.33))
        box(n,'linen',(xx,-4.915,1.174),(.056,.012,.138))
        badge(n,(13 if nav else 16)+j%3,(xx,-4.908,1.192),.055)
        rod(n,'black',(xx,-4.921,1.041),(xx,-4.91,1.041),.012,8)
    soft(n,'frame',(x-.52,-4.884,1.269),(.17,.084,.419),.03,True)
    def cord(j):
        return (x-.52+.119*j/64+.013*sin(j*pi/2),-4.801+.013*cos(j*pi/2),1.095-.097*sin(j*pi/64))
    for j in range(64):rod(n,'rubber',cord(j),cord(j+1),.003,5)
    # Keep the chart entirely in front of the rack.
    xx=x+(.009 if nav else -.057)
    box(n,'linen',(xx,-4.554,.969),(.734,.434,.007))
    u=0 if nav else 1024
    print_at(n,(xx,-4.554,.9735),.727,.427,(u+1022,638,u+2,2),0)
    for a in (-.34,.34):box(n,'steel',(xx+a,-4.748,.978),(.022,.047,.009))
    if nav:
        for j in (-1,1):
            rod(n,'brass',(xx+.227,-4.624,.984),(xx+.222+.05*j,-4.446,.984),.005,8)
            box(n,'frame',(x-.53,-4.551+j*.044,.983),(.25,.032,.009))
        for a in [-.61,-.46]:rod(n,'brass',(x+a,-4.59,.986),(x+a+.038,-4.51,.986),.004,8)
    else:
        box(n,'brass',(x-.648,-4.5,.979),(.318,.032,.011))
        for i in range(3):
            rod(n,['red','blue','edge'][i],(x-.58,-4.55-i*.042,.98),(x-.75,-4.58-i*.042,.98),.007)
    box(n,'leather',(x+.71,-4.56,.981),(.481,.26,.024))
    print_at(n,(x+.71,-4.56,.994),.44,.155,(1021,2046,2,1822),0)
    box(n,'steel',(x+.71,-4.673,.997),(.113,.038,.014))
    for a in [-.8,.8]:
        for j in range(4):badge(n,(13 if nav else 16)+j%3,(x+a,-4.324,.146+j*.21),.115)
def outfit():
    helm_finish()
    infrastructure()
def helm_finish():
    n='HelmPedestal'
    for x in (-.30,.72):
        for z in (.218,.864):screw(n,x,.032,z,.009)
    for j,x in enumerate([-.061,.48]):
        soft(n,'trim',(x,.677,.548),(.499,.024,.706),.024,True)
        soft(n,'frame',(x,.693,.548),(.477,.023,.684),.018,True)
        for i in range(7):box(n,'rubber',(x,.706,.33+i*.026),(.31,.008,.011))
        for i in (-1,1):
            for k in (-1,1):screw(n,x+i*.21,.706,.55+k*.31,.009,1)
        badge(n,24+j,(x,.706,.724),.202)
    for a in [-.328,.742]:
        box(n,'steel',(a,.024,.544),(.016,.023,.705))
    box(n,'steel',(.21,-.017,1.022),(1.113,.009,.012))
    box(n,'steel',(.21,.397,1.298),(1.135,.012,.009))
    for j in range(5):
        x=-.262+.051*j
        badge(n,j,(x,.176,1.0565),.049,0)
        box(n,'rubber',(x,.219,1.079),(.023,.003,.001))
    badge(n,5,(.28,.059,1.056),.063,0)
    print_at(n,(.546,.192,1.056),.291,.065,(1539,1666,2045,1817),0)
    # Align the printed order scale with the direction of lever travel.
    for pt in sets[n][-1][1]:
        a,b=pt.x-.546,pt.y-.192
        pt.x,pt.y=.551-b,.192+a
    for x in (.389,.481):
        box(n,'steel',(x,.185,1.075),(.007,.315,.01))
        for y in (.041,.331):rod(n,'trim',(x,y,1.079),(x,y,1.082),.005,6)
    soft(n,'black',(.435,.185,1.074),(.048,.242,.009),.016)
    for j in (-1,1):
        rod('OrderLever','steel',(.435+.044*j,.185,1.174),(.435+.05*j,.185,1.174),.027,20)
    for x in [-.246,.321]:
        for j in range(4):
            a=(j+.5)*pi/2
            screw(n,x+.045*cos(a),.377,1.177+.045*sin(a),.0037)
    for x in [-.123,.584,0,.151,.454]:
        w=.054 if x!=.454 else .048
        box(n,'steel',(x,.363,1.213),(w*2,.012,.003))
        box(n,'steel',(x,.363,1.142),(w*2,.012,.003))
    for m,y,end,r in [('trim',.04,-.03,.084),('steel',-.03,-.051,.071),('rubber',-.051,-.074,.061)]:
        rod(n,m,(0,y,1.09),(0,end,1.09),r,32)
    w='HelmWheel'
    rod(w,'steel',(0,-.145,1.09),(0,-.157,1.09),.052,32)
    rod(w,'trim',(0,-.157,1.09),(0,-.161,1.09),.044,32)
    rod(w,'brass',(0,-.161,1.09),(0,-.165,1.09),.023,24)
    rod(w,'frame',(0,-.165,1.09),(0,-.168,1.09),.015,6)
    for i in range(6):screw(w,.034*cos(i*pi/3),-.161,1.09+.034*sin(i*pi/3),.0039)
    for j in [3,29,48]:
        hub=V(pivots[w])
        v=rim(j)-hub
        for i in [.28,.83]:rod(w,'frame',hub+v*i,hub+v*(i+.115),.018,12)
    for x in [-.593,1.155]:
        y=.551 if x<0 else .267
        path=[(x,y,1.272),(x,y+.062,1.186),(x,y+.052,1.106),(.21+.452*(1 if x>0 else -1),.55,1.011)]
        for a,b in zip(path,path[1:]):rod(n,'rubber',a,b,.013,8)
        rod(n,'trim',path[0],V(path[0])+V((0,.033,-.04)),.024)
    for z in [1.236,1.418]:
        box(n,'rubber',(-.593,.55,z),(.26,.015,.011))
    badge(n,20,(-.593,.551,1.334),.151)


def infrastructure():
    for x,y in [(-3.55,-.72),(.23,-2.61),(4.32,1.96),(7.95,-2.62)]:
        soft(F,'frame',(x,y,2.34),(.73,.454,.053),.042)
        box(F,'rubber',(x,y,2.31),(.64,.37,.014))
        for j in range(11):box(F,'steel',(x,y-.155+j*.031,2.3),(.619,.013,.019))
    for x in [-1.1,4.91]:
        for j in [0,1]:
            rod(F,'steel',(x+.054*j,-4.81,2.31),(x+.054*j,2.51,2.31),.016,8)
        for y in [-4.15,-2.6,-1.07,.46,2.01]:
            box(F,'frame',(x+.027,y,2.319),(.144,.043,.082))
    for x in [-.45,.45]:
        rod(F,'trim',(x,1.388,2.16),(x,1.388,2.361),.037)
    rod(F,'rubber',(-1.095,1.393,2.311),(0,1.393,2.311),.021)
    rod(F,'rubber',(0,1.393,2.311),(0,1.393,2.186),.021)
    for x in [-2,3.7,7.6]:
        rod(F,'frame',(x,-1.22,2.312),(x,-1.22,2.365),.109,20)
        rod(F,'linen',(x,-1.22,2.29),(x,-1.22,2.312),.082,20)
        rod(F,'red',(x+.061,-1.22,2.281),(x+.061,-1.22,2.29),.007,8)
        for j in range(5):box(F,'rubber',(x-.025+j*.012,-1.22,2.287),(.006,.09,.008))
    for x in [.78,5.58]:
        soft(F,'trim',(x,-5.139,1.806),(.216,.118,.357),.017,True)
        badge(F,27,(x,-5.077,1.894),.193)
        for i in (-1,1):
            rod(F,'frame',(x+i*.049,-5.074,1.792),(x+i*.049,-5.012,1.792),.046)
            rod(F,'worklight',(x+i*.049,-5.012,1.792),(x+i*.049,-5.004,1.792),.033)
        rod(F,'steel',(x,-5.145,1.94),(x,-5.145,2.257),.014,8)
    for i in (-1,1):
        x=1.76+i*.754
        box(F,'trim',(x,-5.116,1.072),(.11,.051,2.144))
        box(F,'steel',(x,-5.082,1.072),(.053,.029,2.144))
        for j in range(8):screw(F,x,-5.065,.16+j*.25,.009,1)
        for j in range(6):
            a=j*pi/12;b=(j+1)*pi/12
            def point(t):return (1.76+i*(.527+.176*cos(t)),-5.087,1.954+.176*sin(t))
            rod(F,'steel',point(a),point(b),.028,8)
        box(F,'rubber',(x,-5.06,.73),(.062,.034,.58))
        for h in (.47,.99):rod(F,'steel',(x,-5.071,h),(x,-5.041,h),.041)
        rod(F,'brass',(x,-5.026,.475),(x,-5.026,.993),.017)
    box(F,'steel',(1.76,-5.087,2.127),(1.08,.046,.046))
    box(F,'frame',(1.76,-5.317,-.008),(1.394,.311,.027))
    box(F,'rubber',(1.76,-5.317,.006),(1.356,.25,.004))
    for j in range(2):
        for i in range(5):
            print_at(F,(1.76+(i-2)*.267,-5.424+j*.214,.009),.267,.034,(1026,1823,2045,2045),0)
    for j in range(6):box(F,'trim',(1.76,-5.393+j*.03,.009),(1.323,.009,.002))
    for x in [-.246,.321]:
        face(F,'Glass_Gauge_Helm',[(x+.035*cos(i*pi/16),.345,1.177+.035*sin(i*pi/16)) for i in range(32)])
