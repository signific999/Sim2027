"""Bake near-field occlusion into an extra FBX UV channel for the close tier."""
def bake_contact(names,radius):
    objects=[O[name] for name in names]
    pts=[];faces=[]
    for o in objects:
        start=len(pts)
        pts.extend(o.matrix_world@v.co*K for v in o.data.vertices)
        faces.extend(tuple(start+i for i in f.vertices) for f in o.data.polygons)
    tree=BVHTree.FromPolygons(pts,faces)
    dirs=[]
    for i in range(12):
        t=(i+.5)/12
        dirs.append(V((math.sqrt(t)*cos(i*2.4),math.sqrt(t)*sin(i*2.4),math.sqrt(1-t))))
    for o in objects:
        mesh=o.data
        first=mesh.uv_layers.active.name
        layer=mesh.uv_layers.new(name='ShipAO',do_init=False)
        points=[o.matrix_world@v.co*K for v in mesh.vertices]
        normal_matrix=o.matrix_world.to_3x3().inverted().transposed()
        for f in mesh.polygons:
            normal=(normal_matrix@f.normal).normalized()
            if normal.length<.5:continue
            frame=normal.to_track_quat('Z','Y')
            rays=[frame@d for d in dirs]
            center=o.matrix_world@f.center*K
            for k in f.loop_indices:
                p=points[mesh.loops[k].vertex_index]
                originRay=p+normal*.003+(center-p).normalized()*min(.009,(center-p).length*.22)
                shade=0
                for d in rays:
                    dist=tree.ray_cast(originRay,d,radius)[3]
                    if dist!=None:shade+=(1-dist/radius)**2
                layer.data[k].uv=(max(.38,1-.78*shade/len(rays)),0)
        mesh.uv_layers.active=mesh.uv_layers[first]
        mesh.uv_layers[first].active_render=True
    print('AO',len(pts),len(faces))
bake_contact(['BridgeStructure','BridgeFloor','HelmPedestal','TrafficConsole','NavigationConsole','BridgeFittings','BridgeRepeaters','WatchStation','Companionway','StairLandings','SignalAccess','LowerCompanion','HangarPassage','HangarTrim','LookoutFit']+[prefix+str(i) for prefix in ('IslandRoom','ConsoleTrim') for i in (2,3,4,5,6,8)]+[prefix+str(i) for prefix in ('AftPass','AftRoom','AftTrim') for i in range(2,9)],.38)
bake_contact(['HangarShops','HangarOutfit','OverheadServices','Hangar-Walls','Hangar-Deckhead','Hangar-Deck-Floor'],.93)
bake_contact(['WireFittings','CatTracks'],.15)

