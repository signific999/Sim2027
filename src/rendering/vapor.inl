#include "vapor_sources.inl"

// One shared ENU history per emitting outlet, independent of camera and eye.
// The last point tracks the aircraft between fixed-time samples.
struct VaporPoint {
    V p;
    double age,life,width,alpha,phase;
};
struct VaporTrack {
    size_t unit;
    VaporSource::Kind kind;
    int id;
    V drift;
    vector<VaporPoint> points;
    bool live=false,seen=false;
};
struct VaporSheet { V p,axis; double radius,alpha,phase; };
vector<VaporTrack> trails;
vector<VaporSheet> sheets;
SkyWeather moisture;
double vaporBase=0,vaporTop=0,vaporCover=0;
void vaporWeather(const SkyWeather &weather,double base,double top,double cover){
    moisture=weather;
    vaporBase=base;vaporTop=top;vaporCover=cover;
}
void advanceVapor(V shift,double dt){
    sheets.clear();
    if(!detail||anchor.planet!=Body::Earth){
        trails.clear();return;
    }
    if(!moisture.condensation)
        erase_if(trails,[](auto &t){return t.kind!=VaporSource::StoreSmoke;});
    for(auto &t:trails){
        t.live=t.seen;
        t.seen=false;
        for(auto &n:t.points){
            n.p=n.p+shift+t.drift*dt;
            n.age+=dt;
        }
        erase_if(t.points,[](const auto &n){return n.age>=n.life;});
    }
    erase_if(trails,[](const auto &t){return t.points.empty();});
}
void sampleTrail(size_t unit,const VaporSource &a,V p,V drift,double life,double alpha,double maxGap){
    double interval=life/(detail==1?20.:detail==2?40.:64.);
    VaporTrack *track=nullptr;
    for(auto &t:trails)if(t.live&&t.unit==unit&&t.kind==a.kind&&t.id==a.id){
        if((t.points.back().p-p).length()<maxGap)track=&t;
        break;
    }
    if(!track){
        if(trails.size()>=32)return;
        trails.push_back({unit,a.kind,a.id});
        track=&trails.back();
        track->points.reserve(68);
    }
    track->seen=track->live=true;
    track->drift=drift;
    auto &pts=track->points;
    VaporPoint n{p,0,life,a.width,alpha,clock*6+a.id*2.7};
    if(pts.size()>1 && pts[pts.size()-2].age-pts.back().age<interval)pts.back()=n;
    else {
        if(pts.size()>=68)pts.erase(pts.begin());
        pts.push_back(n);
    }
}
// Visual approximation. Moist air lowers the loading needed for pressure
// condensation. Jet formation requires cold air, with humidity extending life.
static double vaporVisibility(bool jet,double temperature,double rh,double load){
    if(jet)return clamp((230.+11*rh-temperature)/6.,0.,1.)*clamp((rh-.12)*4,0.,1.);
    return clamp((rh+.29*load-.80)/.16,0.,1.);
}
void emitVapor(size_t unit,Session &s,V base,double dt){
    if(!moisture.condensation||s.origin.planet!=Body::Earth||base.length()>30000)return;
    auto env=s.environment();
    auto air=env.atmosphere();
    auto &b=s.vehicle.body;
    double speed=(b.velocity-env.wind).length();
    if(air.density<.03||speed<12)return;
    bool force=moisture.condensation==2;
    double rh=moisture.relativeHumidity(s.origin.alt,vaporBase,vaporTop,vaporCover,s.origin.alt-s.windSurface);
    if(!force && rh<.51 && !vaporVisibility(true,air.temperature,rh,1))return;
    auto flow=sources[unit].flow.atHeight(max(0.,s.origin.alt-s.windSurface));
    vaporSources(s,force,[&](const VaporSource &a){
        bool jet=a.kind==VaporSource::JetTrail;
        if(!jet && base.length()>3500)return;
        double visibility=force?1:vaporVisibility(jet,air.temperature,rh,a.strength);
        double alpha=visibility*a.strength;
        if(alpha<.015)return;
        V p=base+b.attitude.rotate(a.p);
        if(a.kind==VaporSource::Wing){
            V axis=b.attitude.rotate(a.end-a.p)*.5;
            double phase=.21+.17*(a.id%3);
            if(sheets.size()<32)sheets.push_back({p+axis,axis,a.width*.52,alpha*.76,phase});
            // High loading builds a thicker, shorter plume above the root.
            if(alpha>.55 && detail>1 && sheets.size()<32)
                sheets.push_back({p+axis*.63+b.attitude.rotate(Z-X)*(.14*a.width),axis*.63,
                                  a.width*.69,(alpha-.55)*1.2,phase+.13});
            return;
        }
        double life=jet?5+18*rh:1.1+2.2*rh;
        V drift{flow.east,flow.north,flow.up-(jet?.45:1.25)*a.strength};
        sampleTrail(unit,a,p,drift,life,alpha,8+speed*dt*2);
    });
}
template<class Submit> void drawVapor(Submit submit)const{
    for(auto &v:sheets)submit(Sheet,v.p,v.axis,v.radius,V{1,1,1},v.alpha,v.phase);
    for(auto &t:trails){
        bool jet=t.kind==VaporSource::JetTrail;
        auto position=[&](const VaporPoint &n){
            double u=n.age/n.life;
            return n.p+V{sin(n.phase),cos(n.phase),sin(n.phase*.71)}*(u*u*n.width*(jet?.8:2.));
        };
        auto &pts=t.points;
        if(pts.size()<2)continue;
        V p=position(pts.back());
        for(size_t i=pts.size()-1;i>0;--i){
            auto &n=pts[i-1];
            V q=position(n);
            // Clip at the exhaust mixing time. Fading a whole long segment
            // here would pulse the trail as each sample leaves the nozzle.
            if(jet && pts[i].age<.12){
                if(n.age<=.12){p=q;continue;}
                p=q+(p-q)*((n.age-.12)/(n.age-pts[i].age));
            }
            V axis=(p-q)*.5;
            double age=(n.age+pts[i].age)*.5,u=age/n.life;
            double r=n.width*(.5+u*(jet?3.:1.2));
            double opacity=n.alpha*(1-u)*(jet?.77:.66);
            if(axis.length()>.005)submit(Trail,q+axis,axis,r,V{1,1,1},opacity,0.);
            p=q;
        }
    }
}
