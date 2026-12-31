"""GRU-7A visual model in the Tomcat source frame. Dimensions below in mm."""
import bpy
from math import sin, cos, pi, tau
from mathutils import Vector as V

X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
PAINT,EDGE,GUN,STEEL,OLIVE,BIND,HIDE,RUBBER,WEB,GRAY,RED,STRIPE,WARN,ID,PACK,DARK=range(16)


def old_seats(objects):
    # Resolve exact source parts, including the separate oxygen hardware and pulls.
    names=set()
    for base,count in [('disk',6),('CPT-Seat',8),('handle',2),('object',8),
                       ('L-bottom-eject-handle',2),('box',2),('cylinder',2)]:
        names.update('Parent'+base+(('.%03d'%i) if i else '') for i in range(count))
    removed=[o for o in objects if o.name.split('_')[0] in names]
    assert len(removed)==30 and not any(o.children for o in removed)
    return removed


def create(scene,out):
    mat=bpy.data.materials.new('Tomcat GRU7A')
    mat.use_nodes=True
    tree=mat.node_tree
    bsdf=next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    bsdf.inputs['Roughness'].default_value=.68
    for name in ('GRU7A','GRU7A_normal'):
        tex=tree.nodes.new('ShaderNodeTexImage')
        tex.image=bpy.data.images.load(str(out/(name+'.png')),check_existing=True)
        if name.endswith('_normal'):
            tex.image.colorspace_settings.name='Non-Color'
            node=tree.nodes.new('ShaderNodeNormalMap')
            tree.links.new(tex.outputs[0],node.inputs['Color'])
            tree.links.new(node.outputs[0],bsdf.inputs['Normal'])
        else:
            tree.links.new(tex.outputs[0],bsdf.inputs['Base Color'])
    objects=[]
    verts,faces,uvs,shading=[],[],[],[]
    def flush(label):
        geo=bpy.data.meshes.new('GRU7A '+label)
        geo.from_pydata([p*.001 for p in verts],[],faces)
        assert not geo.validate(),label
        geo.materials.append(mat)
        layer=geo.uv_layers.new()
        for poly,smooth in zip(geo.polygons,shading,strict=True):
            poly.use_smooth=smooth
        assert len(layer.data)==len(uvs)
        for loop,coord in zip(layer.data,uvs):
            loop.uv=coord
        obj=bpy.data.objects.new(geo.name,geo)
        scene.collection.objects.link(obj)
        objects.append(obj)
        verts.clear()
        faces.clear()
        uvs.clear()
        shading.clear()

    def polygon(indices,tile,coords,smooth=False):
        faces.append(indices)
        shading.append(smooth)
        for u,v in coords:
            uvs.append(((tile%4+(16+480*u)/512)/4,1-(tile//4+(16+480*(1-v))/512)/4))

    def skin(rows,tile,closed=True,caps=True,smooth=False,uv=None):
        n=len(rows[0])
        base=len(verts)
        for row in rows:
            verts.extend(row)
        for j in range(len(rows)-1):
            for i in range(n-int(not closed)):
                a=base+j*n+i
                b=base+j*n+(i+1)%n
                points=[(i,j),(i+1,j),(i+1,j+1),(i,j+1)]
                coords=[uv(k,t) if uv else (k/(n-int(not closed)),t/(len(rows)-1)) for k,t in points]
                polygon((a,b,b+n,a+n),tile[j] if isinstance(tile,list) else tile,coords,smooth)
        if caps:
            for j in (0,len(rows)-1):
                order=list(range(n)) if j else list(reversed(range(n)))
                polygon(tuple(base+j*n+i for i in order),tile[-1 if j else 0] if isinstance(tile,list) else tile,
                        [(.5+.48*cos(i*tau/n),.5+.48*sin(i*tau/n)) for i in order])

    def pipe(points,r,tile,n=8,soft=True):
        points=list(map(V,points))
        rows=[]
        for i,p in enumerate(points):
            t=(points[min(i+1,len(points)-1)]-points[max(0,i-1)]).normalized()
            u=t.orthogonal().normalized() if not i else (u-t*t.dot(u)).normalized()
            v=t.cross(u)
            rows.append([p+r*(u*cos(a*tau/n)+v*sin(a*tau/n)) for a in range(n)])
        skin(rows,tile,smooth=soft)

    def rect(w,h,r,n=2):
        r=min(w*.47,h*.47,r)
        return [((w*.5-r)*sx+r*cos((i+k/n)*pi/2),(h*.5-r)*sy+r*sin((i+k/n)*pi/2))
                for i,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))) for k in range(n+1)]

    def case(c,d,w,h,tile,r=3,lean=0,bevel=1.2):
        # X depth, Y width, Z height. Profile tapers around the front face.
        c=V(c)
        b=min(bevel,d*.23,w*.16,h*.16)
        rows=[[c+V((x+lean*z,y,z)) for y,z in rect(w-2*e,h-2*e,max(.5,r-e))]
              for x,e in [(-d/2,0),(d/2-b,0),(d/2,b)]]
        skin(rows,tile)

    def plate(c,w,h,tile):
        i=len(verts)
        verts.extend([V(c)+Y*y*w/2+Z*z*h/2 for y,z in ((1,-1),(1,1),(-1,1),(-1,-1))])
        polygon((i,i+1,i+2,i+3),tile,[(1,0),(1,1),(0,1),(0,0)])

    def bolt(c,r=4):
        p=V(c)
        pipe([p-X*2,p+X],r*1.36,GUN,10)
        pipe([p+X,p+X*3],r,STEEL,6,False)
        pipe([p+X*3.1-Y*r*.68,p+X*3.1+Y*r*.68],r*.13,DARK,4)

    def cushion(c,w,h,thick,corner,tile,pan=False,lean=-.21):
        # A rolled perimeter and a gently uneven, convex upholstered face.
        def locate(y,z,x):
            return V(c)+(V((z,-y,x+lean*z)) if pan else V((x+lean*z,y,z)))
        rows=[]
        for scale,depth in [(1,0),(1,.48),(.983,.73),(.94,.88),(.89,.94),(.67,.98),(.33,1),(.08,1.01)]:
            row=[]
            for y,z in rect(w*scale,h*scale,corner*scale,5):
                d=depth*thick+depth*(.9*sin(y*.067+z*.02)+.58*sin(z*.12))
                row.append(locate(y,z,d))
            rows.append(row)
        def projection(i,j):
            p=rows[j][i%len(rows[j])]-V(c)
            return (.5+(-p.y if pan else p.y)/w,.5+(p.x if pan else p.z)/h)
        skin(rows,tile,smooth=True,uv=projection)
        pipe(rows[2]+[rows[2][0]],1.85,BIND if tile!=HIDE else RUBBER,6)

    def web(path,width,tile,axis):
        # The rolled selvedges and stitched face follow a curved centreline.
        rows=[]
        for p in path:
            rows.append([V(p)+axis*u*width for u in (-.5,-.45,.45,.5)])
        skin(rows,tile,closed=False,caps=False,uv=lambda i,j:([0,.05,.95,1][i],j/(len(rows)-1)))
        for k in [0,-1]:
            pipe([row[k] for row in rows],1.15,BIND,5)


    # Pilot datum. The rear station shares the bucket, on higher mounts.
    def back(z):
        return 7370-.222*(z-400)
    case((7625,0,258),552,482,162,PAINT,22,0,5)
    case((7610,0,350),544,491,48,PACK,14)
    case((7584,0,381),438,456,26,BIND,10)
    case((back(726)-92,0,726),146,444,699,PAINT,42,-.222,7)
    case((back(778)-21,0,778),66,442,548,PACK,45,-.222,9)
    case((back(774)+12,0,774),19,404,503,BIND,29,-.222)
    for s in (-1,1):
        # Lower slide block and jack attach the back beam to the original floor datum.
        case((7302,s*196,169),76,61,255,PAINT,9,-.285)
        pipe([(7334,s*196,65),(7325,s*196,120),(7282,s*196,274)],14,GUN,10)
        case((7329,s*196,65),96,70,39,EDGE,7)
        # Formed pan cheek with rolled lip, diagonal gusset and lightening bosses.
        outline=[(7260,144),(7780,170),(7918,221),(7918,390),(7862,418),
                 (7703,410),(7520,431),(7440,511),(7290,664),(7180,645)]
        # An XZ polygon in this order faces -Y.
        skin([[V((x,y,z)) for x,z in outline] for y in (s*252+12,s*252-12)],PAINT)
        pipe([(x,s*252,z) for x,z in outline[3:]],6,EDGE)
        pipe([(7340,s*263,201),(7460,s*263,351),(7770,s*263,361)],6,EDGE)
        case((7866,s*210,335),79,65,144,EDGE,8)
        case((7907,s*210,334),8,48,106,PAINT,6)
        for z in (300,365):
            bolt((7912,s*210,z),5)
        case((back(746)-60,s*230,746),92,39,725,EDGE,7,-.222)
        pipe([(back(z)-13,s*229,z) for z in (426,1090)],9,GUN)
        for z in (499,682,856,1003):
            case((back(z)-4,s*230,z),29,43,52,PAINT,5,-.222)
            bolt((back(z)+11,s*230,z),5)
        pipe([(back(z)-154,s*143,z) for z in (180,1140)],22,RUBBER,12)
        pipe([(back(z)-156,s*143,z) for z in (1140,1280)],13,STEEL,10)
        for z in (624,991,1121):
            pipe([(back(t)-154,s*143,t) for t in (z-8,z+8)],25,GUN,10)
        # Harness exit roller box with a wide slot.
        case((back(1003)+27,s*112,1003),40,93,70,PAINT,11,-.222)
        case((back(1003)+49,s*112,1003),8,68,28,RUBBER,10)
        pipe([(back(1003)+55,s*112+y,997) for y in (-34,34)],6,GUN,10)
    flush('Bucket and guide rails')

    # Headbox with a separate recovery pack, narrow neck saddle and face-curtain loops.
    case((7021,0,1274),195,290,397,PAINT,39,-.17,7)
    case((7017,0,1399),218,327,124,EDGE,24,-.09,7)
    case((7023,0,1458),236,339,31,PAINT,13,-.08,4)
    case((7102,0,1294),106,300,334,EDGE,32,.025,7)
    case((7155,0,1300),18,276,301,RUBBER,30,.025)
    case((7124,0,1112),144,368,91,PAINT,25)
    cushion((7153,0,1304),260,278,43,39,HIDE,lean=.025)
    cushion((7186,0,1110),338,87,49,33,HIDE,lean=-.13)
    for side in (-1,1):
        case((7097,side*162,1302),90,29,282,PAINT,9,-.04)
        case((7156,side*156,1181),42,43,87,GUN,8)
        pipe([(7006,side*178,z) for z in (1158,1365)],22,PACK,12)
        for z in (1195,1337):
            pipe([(7006,side*178,t) for t in (z-7,z+7)],24,EDGE,10)
        for z in (1160,1204):
            bolt((7178,side*156,z))
        case((7176,side*88,1464),65,151,29,PAINT,8)
        # Two cords arcing forward from the headbox, with rubber sockets.
        for y in (22,149):
            pipe([(7185,side*y,1467),(7222,side*y,1472)],12,RUBBER)
            pipe([(7203,side*y,1469),(7212,side*y,1471)],13,STEEL)
        loop=[(7216+111*sin(t),side*(85.5+63.5*cos(t)),1471+13*sin(t)+5*sin(3*t))
              for t in (pi*j/36 for j in range(37))]
        pipe(loop,9.5,STRIPE,12)
        case((7114,side*171,1380),77,42,31,RED,5)
        bolt((7154,side*171,1380))
    flush('Headbox and face curtain')

    # Sculpted olive survival pack with a split lumbar roll and four transverse pads.
    for j,(z,h,w) in enumerate(((597,112,370),(708,106,376),(817,104,374),(919,92,348))):
        cushion((back(z)+19,0,z),w,h,38 if j<3 else 32,26,OLIVE,lean=-.222)
    for side in (-1,1):
        cushion((back(746)+16,side*202,746),45,423,51,21,PACK,lean=-.222)
        cushion((back(468)+20,side*88,468),173,115,64,30,OLIVE,lean=-.222)
        cushion((7561,side*116,384),217,351,57,42,OLIVE,True,.065)
        cushion((7553,side*222,382),36,369,68,14,PACK,True,.065)
        cushion((7812,side*143,391),147,151,54,26,HIDE,True,.025)
    case((7785,0,356),92,145,71,PAINT,9)
    for side in (-1,1):
        pipe([(7787,side*56,359),(7787,side*56,398)],13,RUBBER)
    pipe([(7787,56,395),(7787,56,415),(7787,46,437),(7787,30,446),
          (7787,0,449),(7787,-30,446),(7787,-46,437),(7787,-56,415),(7787,-56,395)],9,STRIPE,12)
    flush('Survival kit and upholstery')


    for side in (-1,1):
        # Loose harness, narrowing toward the shoulder guides. Curves differ by station side.
        def strap(z):
            t=(z-470)/530
            return V((back(z)+74+17*sin(pi*t)-15*t**9+24*(1-t)**9,
                      side*(176-64*t+12*sin(t*tau))+5*sin(t*pi),z))
        web([strap(470+530*j/32) for j in range(33)],54,WEB,Y)
        z=757+side*24
        for level in (-26,0,26):
            p=strap(z+level)+X*5
            pipe([p-Y*34,p+Y*34],4.1,STEEL,8)
        for sign in (-1,1):
            pipe([strap(z+j)+X*5+Y*sign*33 for j in (-26,26)],4.6,GUN,8)
        web([strap(z+dz)+X*(13+5*sin(pi*(dz+118)/118)) for dz in (-118,-91,-48,-26,0)],44,GRAY,Y)
        p=strap(z-118)+X*13
        pipe([p-Y*22,p+Y*22],2,EDGE)
        # Lap webbing falls over the seat pan from the outer hardpoint.
        path=[V((x,side*y,h)) for x,y,h in
              ((7408,179,481),(7423,177,470),(7454,163,459),(7500,151,452),
               (7548,125,450),(7590,106,451),(7638,92,456),(7683,78,456))]
        web(path,57,GRAY,V((-.42,-side*.91,0))*side)
        # Join the lap and shoulder webs through the same metal link.
        p=strap(470)
        for y in (-30,30):
            pipe([p+V((x,y,z)) for x,z in ((-43,10),(-9,-7),(6,-3),(7,13))],3.7,GUN)
        for x,z in ((-43,10),(6,9)):
            pipe([p+V((x,y,z)) for y in (-30,30)],4.2,STEEL)
        case(p+V((8,0,10)),12,39,21,GUN,4)
        case(p+V((15,0,10)),4,29,13,RED,3)
        # End fitting and release tongue.
        p=path[-1]
        for s in (-1,1):
            pipe([p+V((x,s*32,3)) for x in (-22,14)],4,GUN)
        for x in (-22,9):
            pipe([p+V((x,y,4)) for y in (-32,32)],4,STEEL)
        case(p+V((29,0,4)),37,42,6,STEEL,2)
        case(p+V((36,0,7)),13,21,2,RUBBER,1)
        # Upright restraint lugs, service stencil and red locking tabs on either side.
        case((back(993)+3,side*194,993),49,72,88,EDGE,7)
        plate((back(993)+28,side*194,993),58,58,WARN if side==1 else ID)
        case((back(1045)+6,side*194,1045),55,51,16,RED,4)
        pipe([(back(1045)+25,side*194+y,1048) for y in (-25,25)],5,RED)
        case((7621,side*244,418),92,19,26,GUN,4)
        pipe([(7586,side*244,429),(7644,side*244,429)],6,RED)
    flush('Harness and release fittings')

    def hose(t):
        return V((back(500+495*t)+20+61*sin(pi*t),240+15*sin(pi*t),500+495*t))
    pipe([hose(j/42) for j in range(43)],12,RUBBER,10)
    for i in range(53):
        t=(i+1)/54
        pipe([hose(t-.004),hose(t+.004)],13.8,EDGE,8)
    for t in (0,1):
        pipe([hose(t-.029),hose(t+.029)],16,GUN,10)
        pipe([hose(t-.01),hose(t+.01)],17,STEEL,10)
        case(hose(t)-X*19,33,32,46,EDGE,5)
    for offset in (0,9):
        pipe([(back(z)+21+offset,-237-5*sin(z*.021),z) for z in range(465,998,18)],4,RUBBER)
    for z in range(480,980,100):
        case((back(z)+23,-234,z),23,21,10,GUN,3)
        bolt((back(z)+35,-234,z),3)
    flush('Services')

    # Object transforms encode the two mounting datums. Separate data blocks for deterministic FBX material indices.
    for obj in list(objects):
        obj.location.y=.010
        rear=obj.copy()
        rear.data=obj.data.copy()
        rear.location+=V((-1.572,0,.0536))
        rear.name=obj.name+' RIO'
        obj.name+=' Pilot'
        scene.collection.objects.link(rear)
        objects.append(rear)
    bpy.context.view_layer.update()
    return objects


def replace(scene,out):
    """Convert an original or already upgraded editable scene, keeping only a far proxy."""
    proxy=scene.objects.get('GRU7A far proxy')
    previous=[o for o in scene.objects if o.name.startswith('GRU7A ') and o!=proxy]
    if not proxy:
        previous=old_seats(scene.objects)
        vertices=[]
        faces=[]
        for obj in previous:
            if max(obj.dimensions)<.365 and not obj.name.startswith(('ParentCPT-Seat','Parentobject.00')):
                continue
            first=len(vertices)
            vertices.extend(obj.matrix_world@v.co for v in obj.data.vertices)
            faces.extend(tuple(first+i for i in tri.vertices) for tri in obj.data.loop_triangles)
        mesh=bpy.data.meshes.new('GRU7A far proxy')
        mesh.from_pydata(vertices,[],faces)
        proxy=bpy.data.objects.new(mesh.name,mesh)
        scene.collection.objects.link(proxy)
    else:
        assert len(previous)==10
    proxy.hide_set(True)
    proxy.hide_render=True
    seats=create(scene,out)
    for obj in previous:
        mesh=obj.data
        bpy.data.objects.remove(obj,do_unlink=True)
        if not mesh.users:
            bpy.data.meshes.remove(mesh)
    return seats,proxy
