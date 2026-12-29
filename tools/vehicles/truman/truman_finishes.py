"""Close-range bridge finishes, run by truman_variant.py. Units for decal crops are pixels."""
def finishes():
    rng=np.random.default_rng(751)
    s=1024
    y,x=np.mgrid[:s,:s]
    def noise(n):
        a=rng.standard_normal((n,n)).astype('f')
        return np.asarray(Image.fromarray(a).resize((s,s),Image.Resampling.BICUBIC))
    fine=noise(s)
    pore=noise(512)
    cloud=noise(16)
    broad=noise(6)
    def surface(name,base,shade,relief,rough,metal,ao=250):
        save(name,[shade+c for c in bytes.fromhex(base)])
        dx=(np.roll(relief,1,1)-np.roll(relief,-1,1))*.5
        dy=(np.roll(relief,-1,0)-np.roll(relief,1,0))*.5
        inv=127/np.sqrt(1+dx*dx+dy*dy)
        save(name+'_normal',[128+dx*inv,128+dy*inv,128+inv])
        save(name+'_orm',[ao+0*x,rough+0*x,metal+0*x])
    seam=np.minimum(abs((x+128)%256-128),abs((y+128)%256-128))
    pit=np.exp(-.6*seam**2)
    fleck=5*fine+5*pore+10*(pore>1.4)-8*(pore<-1.3)
    tileTone=rng.uniform(-3,3,(4,4))[y//256,x//256]
    surface('deckmat','566871',tileTone+fleck+1.7*cloud-25*pit,.09*fine+.08*pore-.56*pit,157+6*pore+8*broad+55*pit,0,248-65*pit)
    leather=np.abs(noise(91)+.26*noise(256))
    surface('leather','344854',3*cloud+6*leather+3*fine,.14*leather+.066*pore+.05*fine,129+17*leather+4*broad,0)
    hair=rng.normal(size=(s,1))
    for name,base,rough,metal in [('steel','a1b2b9',82,191),('brass','c8a35a',94,171)]:
        surface(name,base,5*hair+2*cloud+2*fine,.06*hair+.025*fine,rough+8*hair+6*broad,metal)
    for name,base,r in [('trim','374e57',101),('frame','75888e',113),('teal','305455',109),('rubber','222c30',181)]:
        surface(name,base,1.4*cloud+2.6*fine+1.7*pore,(.09 if name=='rubber' else .045)*(pore+fine),r+6*cloud+5*pore,0)
finishes()

def artwork():
    im=Image.new('RGB',(2048,2048),'#17292d')
    g=ImageDraw.Draw(im)
    white='#eef1df'; blue='#193a4a'; amber='#ffbc52'; grey='#42616d'
    def txt(x,y,v,sz,col=white,anchor='mm'):
        g.text((x,y),v,font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',sz),fill=col,anchor=anchor)
    def path(p,c=grey,w=2):
        g.line(p,fill=c,width=w,joint='curve')
    # Two secured plotting sheets, with different grids and instruments.
    g.rectangle((0,0,1023,639),'#dae6dc')
    coast=[(0,145),(55,140),(195,48),(298,67),(395,112),(439,192),(553,247),(685,241),(748,300),(914,316),(1023,406)]
    for i in (3,2,1):
        path([(x,y+55*i+int(12*math.sin(x))) for x,y in coast],'#80a6ad',2)
    g.polygon([(0,0)]+coast+[(1023,0)],'#ddd2ab',blue)
    for i in range(20):
        path([(i*56,0),(i*56,640)],'#92a9aa',1)
        path([(0,i*56),(1023,i*56)],'#92a9aa',1)
    for x,y in [(110,368),(779,135)]:
        for r in (52,72):g.ellipse((x-r,y-r,x+r,y+r),outline=grey,width=2)
        for a in range(0,360,10):
            path([(x+math.sin(math.radians(a))*r,y+math.cos(math.radians(a))*r) for r in (45 if a%30==0 else 60,79)],blue)
    for i in range(52):
        x=(117*i)%900+50;y=250+97*i%310
        if y>x*.36+139:txt(x,y,str(30+i*7),12,grey)
    txt(219,107,'O A H U',24,blue)
    route=[(110,540),(332,407),(598,442),(859,558)]
    path(route,'#a54434',4)
    for i,(x,y) in enumerate(route):
        g.ellipse((x-8,y-8,x+8,y+8),outline='#a54434',width=3)
        txt(x+15,y-18,'WP 0'+str(i+1),15,blue)
    txt(44,600,'APPROACH STUDY     /     TRAINING ONLY',17,blue,'lm')
    g.rectangle((1024,0,2047,639),'#e6e1cf')
    txt(1070,58,'CVN 75    /    SPOTTING PLAN     •     RECOVERY',28,blue,'lm')
    outline=[(1090,219),(1310,219),(1470,130),(1590,130),(1650,209),(1930,226),(1985,269),(1985,381),(1830,410),(1210,410),(1090,367),(1090,219)]
    g.polygon(outline,'#b0c3bf',blue,width=4)
    for off in (-36,0,36):path([(1090,298+off),(1685,196+off)],white,4)
    for j in range(9):
        x=1240+j*75
        path([(x,315),(x,386),(x,350),(x-24,371),(x,338),(x+24,371)],blue,5)
        txt(x,301,str(201+j),14,blue)
    for i,t in enumerate(['TIME      SIDE      STATUS','1410       201       READY','1420       204       HOLD','1430       207       READY']):
        txt(1080,466+i*36,t,21,blue,'lm')
        path([(1070,487+i*36),(2000,487+i*36)])
    g.ellipse((1431,289,1496,389),outline='#b22c28',width=5)
    path([(1496,385),(1590,509),(1712,509)],'#b22c28',4)
    txt(1700,490,'CHECK',22,'#b22c28')
    # 4:1 nameplates, one shared sampler.
    names=['NAV LIGHTS','PANEL','WIPERS','HORN','DIMMER','ACK','STEERING','THROTTLE',
           'BRIDGE  01','BRIDGE  02','UHF   01','VHF   16','GUARD','CHARTS','LOG  07','NOTICES',
           'AIR OPS','DECK','RECOVERY','DANGER','24 V DC','SERVICE','CVN    75','WATCH',
           'CIRCUIT   A','CIRCUIT   B','VENT  03','EMERGENCY','OPEN','LOCK','SHIPS LOG','ON STATION']
    for j,t in enumerate(names):
        x=512*(j%4);y=640+128*(j//4)
        g.rounded_rectangle((x+8,y+8,x+503,y+119),15,fill='#883621' if j in (19,27) else '#1b313b',outline='#bbccbe',width=4)
        txt(x+256,y+64,t,min(75,740//len(t)),amber if j in (3,5,20) else white)
    for j in range(3):
        x=j*512
        g.rectangle((x,1664,x+511,1819),'#09191d')
        txt(x+22,1701,['AUX    1','BRIDGE','GUARD'][j],30,'#9dc4ba','lm')
        txt(x+490,1748,['01','16','03'][j],100,'#84e4b4','rm')
        for i in range(13):g.rectangle((x+24+i*21,1752,x+40+i*21,1789),'#7ad4b2' if i<=8-j*2 else '#37494a')
    g.rectangle((1536,1664,2047,1819),blue)
    for i,t in enumerate(['0','2','4','6','8','10']):
        txt(1570+86*i,1772,t,38)
        path([(1570+86*i,1668),(1570+86*i,1735)],amber,6)
    g.rectangle((0,1820,1023,2047),'#ebdfba')
    txt(512,1857,'WATCH LOG     /     BRIDGE',37,blue)
    for i in range(5):
        path([(36,1882+i*34),(990,1882+i*34)])
        if i<4:txt(70,1900+i*34,['1400       WATCH RELIEVED','1405       COURSE   090','1410       WIND CHECK','1415       DECK CLEAR'][i],22,blue,'lm')
    g.rectangle((1024,1820,2047,2047),'#222c31')
    for i in range(0,1024,96):path([(1024+i,2047),(1100+i,1820)],amber,42)
    im.save(out/'bridgePrint.png')
artwork()
