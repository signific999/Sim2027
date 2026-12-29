"""Island fit-out in helm coordinates. Called before emitting the bridge mesh."""
def refit_wings():
    up=V((0,0,1))
    frames='IslandFrames'
    # The three texture strips have two, two and three rectangular lights.
    for a,b,count in [((10.927,-2.353),(10.927,-5.783),2),
                      ((8.87,-2.353),(10.927,-2.353),2),
                      ((10.927,-5.783),(6.37,-5.783),3)]:
        a,b=V((*a,0)),V((*b,0))
        tangent=(b-a).normalized()
        outward=up.cross(tangent)
        for j in range(count):
            left=a.lerp(b,j/count)+tangent*.083
            right=a.lerp(b,(j+1)/count)-tangent*.083
            lo=left+up*1.53
            hi=right+up*2.11
            cut(O['bridge'],[min(x,y)-abs(d)*.024 for x,y,d in zip(lo,hi,outward)],
                            [max(x,y)+abs(d)*.024 for x,y,d in zip(lo,hi,outward)])
            corners=[lo,left+up*2.11,hi,right+up*1.53]
            face('IslandWindows','glass',corners)
            for k,v in enumerate(corners):
                w=corners[k-1]
                rod(frames,'IslandShell',v,w,.043,8)
                face(frames,'frame',[v,w,w-outward*.08,v-outward*.08])
                rod(frames,'rubber',v-outward*.08,w-outward*.08,.025,6)
            pivot=(left+right)*.5+up*2.128+outward*.06
            rod(frames,'steel',pivot-tangent*.103,pivot+tangent*.103,.052,8)
            arm=pivot+tangent*.21-up*.41
            rod(frames,'trim',pivot,arm,.011,6)
            rod(frames,'rubber',arm-up*.104,arm+up*.206,.014,6)
        for z,h in [(.765,1.53),(2.25,.28)]:
            mid=(a+b)*.5-outward*.055+up*z
            box('BridgeStructure','enamel',mid,tuple(abs(d)*(b-a).length+abs(r)*.047+abs(v)*h for d,r,v in zip(tangent,outward,up)))
        for k in range(count+1):
            mid=a.lerp(b,k/count)-outward*.055+up*1.82
            box('BridgeStructure','frame',mid,tuple(abs(d)*.16+abs(r)*.047+abs(v)*.58 for d,r,v in zip(tangent,outward,up)))
    box('BridgeStructure','linen',(8.63,-5.51,2.386),(4.56,.56,.04))
    box('BridgeStructure','enamel',(6.37,-5.51,1.18),(.06,.54,2.36))
    # Reverse-facing interior skin around the flag bridge. Preserve the
    # outdoor atlas, including both ends of the gallery doorway.
    edge=[(-1.93,-2.12),(-3.136,-2.12),(-4.771,-.486),(-4.771,.10),None,
          (-4.771,1.2),(-4.771,1.923),(-4.076,2.692),(8.235,2.692),
          (8.934,1.921),(8.934,-5.37),(6.68,-5.37)]
    for a,b in zip(edge,edge[1:]):
        if not a or not b:continue
        def inner(pt):
            x,y=pt
            return V((2+(x-2)*.988,y*.978,-2.72))
        p,q=inner(a),inner(b)
        h=up*1.332
        face('IslandRoom6','enamel',[p,q,q+h,p+h])
        face('IslandRoom6','trim',[p+h,q+h,V((*b,-1.388)),V((*a,-1.388))])
        rod('IslandRoom6','frame',p+h,q+h,.036,8)
        rod('IslandRoom6','trim',p+up*.064,q+up*.064,.036,8)
    # The old alpha rails use a dedicated strip on the details atlas.
    # Follow actual horizontal card edges, preserving intentional gaps.
    o=O['island_details_2']
    bm=bmesh.new();bm.from_mesh(o.data)
    uv=bm.loops.layers.uv.active
    cards=[];posts=set();runs=set()
    def key(p):return tuple(round(t,3) for t in p)
    for f in bm.faces:
        pts=[local(o.matrix_world@v.co) for v in f.verts]
        lo=min(p.z for p in pts);hi=max(p.z for p in pts)
        if not 1.24<hi-lo<1.32 or not all(.68<loop[uv].uv.y<.73 for loop in f.loops):continue
        cards.append(f)
        ends=[p for p in pts if p.z<lo+.05]
        if len(ends)!=2:continue
        a,b=ends
        run=tuple(sorted((key(a),key(b))))
        if run in runs or (b-a).length<.025:continue
        runs.add(run)
        steps=math.ceil((b-a).length/1.32)
        for j in range(steps+1):
            p=a.lerp(b,j/steps)
            if key(p) in posts:continue
            posts.add(key(p))
            rod(frames,'IslandShell',p,p+up*1.27,.027,6)
            rod(frames,'frame',p,p+up*.09,.05,6)
        for z in (.11,.47,.86,1.268):
            rod(frames,'IslandShell',a+up*z,b+up*z,.024 if z>1 else .016,6)
    assert len(runs)>50,len(runs)
    bmesh.ops.delete(bm,geom=cards,context='FACES')
    bm.to_mesh(o.data);bm.free()
refit_wings()
