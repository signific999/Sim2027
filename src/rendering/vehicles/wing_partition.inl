// Geometry cook only. Clip opaque, unanimated skin in aircraft coordinates.
// Preserve interpolants and the original face material on both sides.
void splitSkin(vector<Vertex> &skin,vector<Vertex> &outer,float plane,vector<pair<Vertex,Vertex>> *edges){
    vector<Vertex> kept;
    kept.reserve(skin.size());

    auto outside=[&](Vertex a){return plane>0?a.y>plane:a.y<plane;};
    for(size_t i=0;i<skin.size();i+=3){
        Vertex in[4],out[4],ends[2];
        int ni=0,no=0,ne=0;
        for(int j=0;j<3;j++){
            auto a=skin[i+j],b=skin[i+(j+1)%3];
            if(outside(a))out[no++]=a;else in[ni++]=a;
            if(outside(a)==outside(b))continue;
            float t=(plane-a.y)/(b.y-a.y);
            Vertex v{lerp(a.x,b.x,t),plane,lerp(a.z,b.z,t),
                     lerp(a.nx,b.nx,t),lerp(a.ny,b.ny,t),lerp(a.nz,b.nz,t),
                     lerp(a.u,b.u,t),lerp(a.v,b.v,t),a.color};
            ends[ne++]=v;in[ni++]=v;out[no++]=v;
        }
        if(ne==2&&edges)edges->emplace_back(ends[0],ends[1]);
        for(int j=2;j<ni;j++)kept.insert(kept.end(),{in[0],in[j-1],in[j]});
        for(int j=2;j<no;j++)outer.insert(outer.end(),{out[0],out[j-1],out[j]});
    }
    skin.swap(kept);
}

void splitFolds(const Assets::Cut &cut){
    int wing=assets.ids.at(Binding{cut.mesh,"@wing."+cut.id});
    auto &outer=batches[{false,cut.mesh,wing,false}];
    for(int i=0;i<Rig::foldCount;i++){
        string key="@fold."+cut.id+"."+to_string(i);
        int id=int(r.nodes.size());
        if(!assets.ids.emplace(Binding{cut.mesh,key},id).second)throw runtime_error("Duplicate wing fold");
        auto n=r.nodes[wing];n.name=key;r.nodes.push_back(n);
        auto &strip=batches[{false,cut.mesh,id,false}];
        strip.swap(outer);
        float plane=float(cut.y+copysign((i+1)*Rig::foldWidth,cut.y));
        splitSkin(strip,outer,plane,nullptr);
        if(strip.empty()||outer.empty())throw runtime_error("Wing too short for folds "+cut.id);
    }
}

void partitionWing(const Assets::Cut &cut){
    auto resolve=[&](const string &key){
        if(key.empty())return -1;
        auto i=assets.ids.find({cut.mesh,key});
        if(i==assets.ids.end())throw runtime_error("Unknown wing animation "+key);
        return i->second;
    };
    int parent=resolve(cut.sweep),slat=resolve(cut.slat);
    auto makeNode=[&](string key){
        int id=int(r.nodes.size());
        if(!assets.ids.emplace(Binding{cut.mesh,key},id).second)throw runtime_error("Duplicate wing node");
        auto &n=r.nodes.emplace_back();
        n.parent=parent;n.mesh=cut.mesh;n.name=key;n.pivot={0,cut.y,0};
        n.axis[0]=X;n.axis[1]=Y;n.axis[2]=Z;
        return id;
    };
    int wing=makeNode("@wing."+cut.id),rib=makeNode("@rib."+cut.id);
    auto &skin=batches[{false,cut.mesh,parent,false}];
    auto &outer=batches[{false,cut.mesh,wing,false}];
    auto &cap=batches[{false,cut.mesh,rib,false}];
    vector<pair<Vertex,Vertex>> edges;
    float plane=float(cut.y);
    splitSkin(skin,outer,plane,&edges);
    // Preserve child animations on both sides of the cut. Split only
    // immediate controls of the selected pivot or the explicit slat.
    for(int i=0;i<wing;i++){
        auto &source=r.nodes[i];
        if(i!=slat&&(parent<0||source.parent!=parent||source.mesh!=cut.mesh))continue;
        auto it=batches.find({false,cut.mesh,i,false});
        if(it==batches.end())continue;
        vector<Vertex> part;
        splitSkin(it->second,part,plane,nullptr);
        if(part.empty())continue;
        if(it->second.empty())batches.erase(it);
        V pivot=source.pivot;
        int member=makeNode("@member."+cut.id+"."+to_string(i));
        r.nodes[member].pivot=pivot;
        batches[{false,cut.mesh,member,false}]=move(part);
    }
    if(cut.detail>=0){
        auto &detail=batches[{false,cut.detail,-1,false}];
        auto &accessories=batches[{false,cut.detail,wing,false}];
        splitSkin(detail,accessories,plane,nullptr);
        if(accessories.empty())throw runtime_error("Missing outboard wing detail "+cut.id);
    }
    if(edges.size()<3||outer.empty()||skin.empty())throw runtime_error("Wing partition misses skin "+cut.id);

    float lo=1e6f,hi=-1e6f;
    for(auto &[a,b]:edges){lo=min({lo,a.x,b.x});hi=max({hi,a.x,b.x});}
    // Both mating faces share the cap. Keep a continuous, dark collision
    // backing at the cut and build relief on each side of it. The D3D mesh
    // pass draws both sides, so avoid coincident reverse-winding copies.
    constexpr int steps=64;
    struct Sample {
        double x=0,low=1e6,high=-1e6;
        double depth()const{return high-low;}
        V at(double y,double level)const{return {x,y,low+level*depth()};}
    };
    array<Sample,steps+1> section;
    double thick=0;
    for(int i=0;i<=steps;i++){
        auto &s=section[i];
        s.x=lerp(double(lo),double(hi),double(i)/steps);
        for(auto &[a,b]:edges)if(a.x!=b.x&&s.x>=min(a.x,b.x)&&s.x<=max(a.x,b.x)){
            double z=lerp(double(a.z),double(b.z),(s.x-a.x)/(b.x-a.x));
            s.low=min(s.low,z);s.high=max(s.high,z);
        }
        thick=max(thick,s.depth());
    }
    auto triangle=[&](V a,V b,V c,V rgb,bool bare){
        V n=(b-a).cross(c-a);
        if(n.length()<1e-10)return;
        n=n.unit();
        for(auto v:{a,b,c})cap.push_back({float(v.x),float(v.y),float(v.z),float(n.x),float(n.y),float(n.z),
            0,0,{float(rgb.x),float(rgb.y),float(rgb.z),bare?-2.f:-1.f}});
    };
    auto sheet=[&](V a,V b,V c,V d,V rgb,bool bare=false){
        triangle(a,b,c,rgb,bare);
        triangle(a,c,d,rgb,bare);
    };
    const V alloy{.62,.59,.52},primer{.24,.235,.15},dark{.05,.047,.042};
    for(int i=1;i<=steps;i++){
        auto &a=section[i-1],&b=section[i];
        if(a.depth()<0||b.depth()<0)continue;
        sheet(a.at(plane,0),a.at(plane,1),b.at(plane,1),b.at(plane,0),dark*.64);
    }

    // Shape varies with the authored cut. No simulation RNG or per-frame work.
    unsigned seed=unsigned(abs(cut.y)*10000)+(plane<0?1387u:3127u);
    auto noise=[&](){
        seed=1664525u*seed+1013904223u;
        return double(seed>>8)/16777216.;
    };
    double scale=clamp(thick,.075,.32);
    for(double dir:{-1.,1.}){
        // Break the sheet in groups. Adjacent sections of a tear share a
        // crease and curl. At each split the next tongue bends independently.
        for(double face:{-1.,1.}){
            for(int start=0;start<steps;){
                int end=min(steps,start+2+int(8*noise()));
                double reach=scale*(.08+.61*noise());
                double curl=scale*(.38*noise()-.12);
                double slant=noise()-.5;
                V tint=alloy*(.42+.36*noise());
                V lastBase,lastKnee,lastLip,lastEdge;
                for(int i=start;i<=end;i++){
                    auto &s=section[i];
                    if(s.depth()<0)continue;
                    double t=double(i-start)/(end-start);
                    double length=reach*(.45+1.6*t*(1-t)+slant*(2*t-1)+.19*noise());
                    double bend=curl*(.24+2.4*t*(1-t)+.27*noise());
                    V base=s.at(plane,face>0?1.:0.);
                    V knee=base+V{0,dir*.43*length,face*(bend*.16+.006*slant)};
                    V lip=base+V{slant*length*.22,dir*length,face*bend};
                    V edge=lip+V{0,dir*.002,-face*.004};
                    if(i>start&&section[i-1].depth()>=0){
                        sheet(lastBase,base,knee,lastKnee,tint*.7);
                        sheet(lastKnee,knee,lip,lastLip,tint,true);
                        sheet(lastLip,lip,edge,lastEdge,alloy*1.22,true);
                    }
                    lastBase=base;lastKnee=knee;lastLip=lip;lastEdge=edge;
                }
                start=end;
            }
        }

        // Stamped rib bays. Each octagonal opening has an inset return
        // and an unobstructed view to the dark backing behind the rib.
        constexpr int stations[]={5,16,28,37,47,58};
        for(int i=1;i<int(size(stations));i++){
            int l=stations[i-1],h=stations[i],m=(l+h)/2;
            auto &a=section[l],&b=section[h],&mid=section[m];
            double height=min({a.depth(),b.depth(),mid.depth()});
            if(height<.025)continue;
            double y=plane+dir*height*(.12+.13*noise());
            V center=mid.at(y,.50);
            double radius=height*(.19+.094*noise());
            double wide=min(radius*1.36,(b.x-a.x)*.32);
            V border[]={b.at(y,.5),b.at(y,.85),mid.at(y,.85),a.at(y,.85),
                        a.at(y,.5),a.at(y,.15),mid.at(y,.15),b.at(y,.15)};
            auto hole=[&](int k){
                double angle=k*pi*.25;
                return center+V{wide*cos(angle),0,radius*sin(angle)};
            };
            for(int k=0;k<8;k++){
                int next=(k+1)%8;
                V u=hole(k),v=hole(next),inset=Y*((plane-y)*.94);
                sheet(border[k],border[next],v,u,primer*.77);
                sheet(u,v,v+inset,u+inset,k<4?dark:alloy*.45);
            }
        }

        // Two sheared I sections. Tear each web through a broken line,
        // fold the flange ends and expose a narrow bright thickness.
        for(int j:{16,47}){
            auto &s=section[j];
            if(s.depth()<.025)continue;
            double length=scale*(.56+.74*noise());
            double width=min(.05,.24*s.depth());
            double twist=width*(noise()-.5);
            auto root=[&](int k){return s.at(plane,.09+.82*k/6.);};
            auto tip=[&](int k){
                double t=k/6.;
                return root(k)+V{twist*(2*t-1),dir*length*(.73+.22*t+.31*noise()),0};
            };
            V prev=tip(0),foot=prev;
            for(int k=1;k<=6;k++){
                V cur=tip(k),lip=X*.006;
                sheet(root(k-1),root(k),cur,prev,primer);
                sheet(prev,cur,cur+lip,prev+lip,alloy,true);
                prev=cur;
            }
            for(int k:{0,6}){
                V a=root(k),b=k?prev:foot;
                V flange=X*width;
                V folded=flange+V{0,dir*length*(noise()-.5)*.44,twist*.6};
                V rim=Z*(k?-.007:.007);
                sheet(a-flange,a+flange,b+folded,b-folded,alloy*.68,true);
                sheet(b-folded,b+folded,b+folded+rim,b-folded+rim,alloy,true);
            }
        }
    }
    if(cap.empty())throw runtime_error("Unresolved wing cross section");
}
