// Built once per uploaded mesh. Keep the hub triangles in the opaque pass
// even when a single FBX node owns the entire rotating assembly.
struct SpinLayout
{
    struct Disc
    {
        int motor, shaft, frame;
        V center, axis, radial;
        double radius=0, chord=0;
        int blades=0;
        bool volume=false;
        array<double,37> bounds{};
        V paint{}, tip{};
        int samples=0, tips=0;
    };
    struct Slice { int disc=-1; UINT hub=0; };
    struct Sample { int disc, image; float u,v; bool tip; };
    vector<Disc> discs;
    vector<Slice> slices;
    vector<Sample> samples;

    static constexpr int stations=64, pitches=37;
    vector<XMFLOAT4> profiles;

    // Fold each triangle into its blade's radial frame, then cut its edges
    // at fixed span stations. This also works for long, sparsely tessellated blades.
    void buildVolume(Disc &disc,const vector<V> &points,double basePitch)
    {
        array<vector<V>,stations> cuts;
        V across=disc.axis.cross(disc.radial);
        for(size_t k=0;k+2<points.size();k+=3){
            V mid=(points[k]+points[k+1]+points[k+2])*(1./3)-disc.center;
            double spacing=2*pi/disc.blades;
            double a=round(atan2(mid.dot(across),mid.dot(disc.radial))/spacing)*spacing;
            V along=disc.radial*cos(a)+across*sin(a), tangent=disc.axis.cross(along);
            V tri[3];
            for(int j=0;j<3;++j){
                V p=(points[k+j]-disc.center)*(1/disc.radius);
                tri[j]={p.dot(along),p.dot(tangent),p.dot(disc.axis)};
            }
            for(int j=0;j<3;++j){
                V p=tri[j],q=tri[(j+1)%3];
                if(p.x>q.x)swap(p,q);
                if(q.x-p.x<1e-8)continue;
                for(int s=max(8,int(ceil(p.x*stations-.5)));s<stations;++s){
                    double r=(s+.5)/stations;
                    if(r>q.x)break;
                    cuts[s].push_back(p+(q-p)*((r-p.x)/(q.x-p.x)));
                }
            }
        }
        size_t start=profiles.size();
        profiles.resize(start+stations*pitches);
        int valid=0;
        for(int s=8;s<stations;++s){
            auto &cut=cuts[s];
            if(cut.size()<2)continue;
            ++valid;
            // Principal chord orientation, retaining the mesh's local twist.
            V mean{};
            for(auto p:cut)mean=mean+p;
            mean=mean*(1./cut.size());
            double yy=0,zz=0,yz=0;
            for(auto p:cut){
                V v=p-mean;
                yy+=v.y*v.y;zz+=v.z*v.z;yz+=v.y*v.z;
            }
            double twist=.5*atan2(2*yz,yy-zz);
            for(int row=0;row<pitches;++row){
                double a=(row*5-90-basePitch)*rad;
                double c=cos(a),sn=sin(a);
                double lo=1,hi=-1,left=1,right=-1;
                for(auto p:cut){
                    double z=c*p.z+sn*p.y, t=c*p.y-sn*p.z;
                    lo=min(lo,z);hi=max(hi,z);left=min(left,t);right=max(right,t);
                }
                double depth=max(.0015,(hi-lo)*.5);
                profiles[start+row*stations+s]={float((lo+hi)*.5),float(depth),
                    float(clamp(right-left,.001,.5)),float(twist+a)};
                disc.bounds[row]=max(disc.bounds[row],abs((lo+hi)*.5)+depth);
            }
        }
        disc.volume=valid>=stations*3/4;
    }

    void tint(int image,int width,int height,const vector<char> &bytes)
    {
        for (auto &s:samples) if (s.image==image)
        {
            auto &d=discs[s.disc];
            int x=clamp(int((s.u-floor(s.u))*width),0,width-1);
            int y=clamp(int((s.v-floor(s.v))*height),0,height-1);
            auto p=reinterpret_cast<const unsigned char*>(bytes.data())+4*(size_t(y)*width+x);
            V c={pow(p[0]/255.,2.2),pow(p[1]/255.,2.2),pow(p[2]/255.,2.2)};
            if (s.tip) { d.tip=d.tip+c; ++d.tips; }
            else { d.paint=d.paint+c; ++d.samples; }
        }
    }

    SpinLayout(const Rig &r,vector<char> &data)
    {
        using Vertex=legacy::Vertex;
        struct Triangle { Vertex v[3]; };
        auto add=[&](int motor,int shaft,vector<int> roots,int frame,V center,V axis)
        {
            if (roots.empty() || axis.length()<.9) return;
            axis=axis.unit();
            vector<size_t> batches;
            vector<V> points;
            for (size_t i=0;i<r.batches.size();++i)
            {
                auto &b=r.batches[i];
                if (b.glass || slices[i].disc>=0) continue;
                int id=b.node;
                while (id>=0 && find(roots.begin(),roots.end(),id)==roots.end()) id=r.nodes.at(id).parent;
                if (id<0) continue;
                if ((size_t(b.first)+b.count)*sizeof(Vertex)>data.size() || b.count%3)
                    throw runtime_error("Invalid spinning mesh range");
                batches.push_back(i);
                for (UINT j=0;j<b.count;j++)
                {
                    Vertex v;
                    memcpy(&v,data.data()+(b.first+j)*sizeof(Vertex),sizeof v);
                    points.push_back({v.x,v.y,v.z});
                }
            }
            if (points.empty()) return;
            auto planar=[&](V p){ V a=p-center; return a-axis*a.dot(axis); };
            double radius=0;
            V radial;
            for(auto p:points)
            {
                V v=planar(p);
                if(v.length()>radius) {radius=v.length();radial=v.unit();}
            }
            if(radius<.05) return;
            V across=axis.cross(radial);
            // Infer visual blade count from separated tips. A physical hub
            // can specify an equivalent blade count different from its mesh.
            vector<double> angles;
            double plane=0;
            for (auto p:points) if (planar(p).length()>.88*radius)
            {
                V a=p-center;
                angles.push_back(atan2(a.dot(across),a.dot(radial)));
                plane+=a.dot(axis);
            }
            sort(angles.begin(),angles.end());
            int count=0;
            for (size_t i=0;i<angles.size();++i)
                if ((i+1<angles.size()?angles[i+1]:angles[0]+2*pi)-angles[i]>.24) ++count;
            if (!count || count>16) return;
            center=center+axis*(plane/angles.size());
            double x=0,y=0;
            for (double a:angles) {x+=cos(count*a);y+=sin(count*a);}
            radial=Q::rotation(axis*(atan2(y,x)/count)).rotate(radial);
            across=axis.cross(radial);
            double width=0;
            for(auto p:points)
            {
                V a=planar(p);
                if (a.length()<radius*.4) continue;
                double angle=remainder(atan2(a.dot(across),a.dot(radial)),2*pi/count);
                width=max(width,abs(a.length()*sin(angle)));
            }
            int idx=int(discs.size());
            auto &disc=discs.emplace_back();
            disc.motor=motor;disc.shaft=shaft;disc.frame=frame;
            disc.center=center;disc.axis=axis;disc.radial=radial;disc.radius=radius;disc.blades=count;
            disc.chord=clamp(2*width/radius,.025,.42);
            buildVolume(disc,points,motor<0?0:r.engines.at(motor).prop.disks.at(shaft).low);
            for (auto i:batches)
            {
                auto &b=r.batches[i];
                vector<Triangle> tris(b.count/3);
                char *start=data.data()+b.first*sizeof(Vertex);
                memcpy(tris.data(),start,b.count*sizeof(Vertex));
                auto outer=stable_partition(tris.begin(),tris.end(),[&](const Triangle &t){
                    for (auto &v:t.v)
                        if (planar({v.x,v.y,v.z}).length()>.14*radius) return false;
                    return true;
                });
                slices[i]={idx,UINT((outer-tris.begin())*3)};
                memcpy(start,tris.data(),b.count*sizeof(Vertex));
                for (auto it=outer;it!=tris.end();++it)
                {
                    auto &v=it->v[0];
                    double f=planar({v.x,v.y,v.z}).length()/radius;
                    if (f<.42) continue;
                    int code=int(v.color[3]);
                    if (code>=0 && !(code&8192))
                        samples.push_back({idx,(code&31)+((code>>15)<<5),v.u,v.v,f>.94});
                    else
                    {
                        V c{v.color[0],v.color[1],v.color[2]};
                        if(f>.94) {disc.tip=disc.tip+c; ++disc.tips;}
                        else {disc.paint=disc.paint+c; ++disc.samples;}
                    }
                }
            }
        };
        if (!r.hasProps && r.heli.hubs.empty()) return;
        slices.resize(r.batches.size());
        for (int i=0;i<int(r.engines.size());++i)
        {
            auto &disks=r.engines[i].prop.disks;
            for (int j=0;j<int(disks.size());++j)
            {
                auto &d=disks[j];
                if (d.blades.empty()) continue;
                int frame=r.nodes.at(d.blades.front()).parent;
                // The aerodynamic thrust line can differ from the mesh shaft.
                // Build the swept plane around the same pivot and local axis
                // used by applySection so neither precesses with spinner phase.
                V center=d.hub, axis=d.axis;
                if(frame>=0) for(auto &group:r.groups)
                {
                    auto binding=r.propGroups.find(group.name);
                    if(binding==r.propGroups.end() || binding->second.first!=size_t(i) ||
                       binding->second.second!=size_t(j)) continue;
                    for(auto &link:group.links)
                    {
                        auto &section=r.sections.at(link.section);
                        if(section.behavior!="Rotate" ||
                           find(section.nodes.begin(),section.nodes.end(),frame)==section.nodes.end()) continue;
                        auto &spinner=r.nodes.at(frame);
                        center=spinner.pivot;
                        axis=spinner.axis[section.axis];
                    }
                }
                add(i,j,d.blades,frame,center,axis);
            }
        }
        for (auto &g:r.groups) if(g.source=="RotorTurn")
            for (auto &link:g.links)
            {
                auto &s=r.sections.at(link.section);
                if (s.behavior!="Rotate") continue;
                for(int id:s.nodes)
                {
                    auto &n=r.nodes.at(id);
                    add(-1,g.index,{id},id,n.pivot,n.axis[s.axis]);
                }
            }
    }
};
    GPU::MeshResources &Rig::upload(GPU &gpu){
        auto key=folder.string();
        if(auto it=gpu.meshCache.find(key);it!=gpu.meshCache.end()){
            it->second.last=gpu.generation;
            return it->second;
        }
        bool used[GPU::maxModels]{};
        for(auto &[_,res]:gpu.meshCache)used[res.base/GPU::modelStride]=true;
        UINT slot=0;while(slot<GPU::maxModels&&used[slot])++slot;
        if(slot==GPU::maxModels)throw runtime_error("Vehicle texture descriptor budget exhausted");
        auto data=readFile((folder / "geometry.bin").string());
        auto spin=make_shared<SpinLayout>(*this,data);
        if(!spin->profiles.empty()){
            auto &lut=spin->profiles;
            gpu.texture(GPU::paints+slot*GPU::modelStride+128,SpinLayout::stations,
                        int(lut.size()/SpinLayout::stations),lut.data(),lut.size()*sizeof(XMFLOAT4),
                        false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
            vector<XMFLOAT4>().swap(lut);
        }
        gpu.uploadMesh(data);
        int idx = 0;
        for (auto &i : images)
        {
            auto pixels = readFile((folder / ("paint" + to_string(idx) + ".rgba")).string());
            spin->tint(idx,i.width,i.height,pixels);
            gpu.texture(GPU::paints+slot*GPU::modelStride + idx, i.width, i.height, pixels.data(), pixels.size(), true, i.levels);
            idx++;
        }
        // Studio can toggle the maps without reloading a cached mesh.
        if (gpu.studio || gpu.normalStrength > 0)
            for (size_t j = 0; j < normalImages.size(); ++j)
            {
                const auto &i = normalImages[j];
                auto pixels = readFile((folder / ("normal" + to_string(j) + ".rg")).string());
                gpu.texture(GPU::paints + slot * GPU::modelStride + 96 + int(j), i.width, i.height,
                            pixels.data(), pixels.size(), false, i.levels, false, true);
            }
        vector<SpinLayout::Sample>().swap(spin->samples);
        return gpu.meshCache[key]={move(gpu.geometry),slot*GPU::modelStride,gpu.generation,move(spin)};
    }
