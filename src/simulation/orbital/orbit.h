#pragma once
#include "src/world/roaming.h"
#include "src/rendering/d3d12/planet_surface.h"
#include "src/environment/venus.h"
// Shared by the inspection camera, vehicle scenes and world editor.
struct OrbitAtlas {
    struct Target {const char *name;float polar,air,gain;};
    static constexpr Target targets[]={
        {"Mercury",1,0,1},{"Venus",1,1,1},{"Jupiter",.935f,1,1},
        {"Io",1,0,1},{"Europa",1,0,1},{"Ganymede",1,0,2},{"Callisto",1,0,3},
        {"Saturn",.902f,1,1},{"Mimas",1,0,1},{"Enceladus",1,0,1},
        {"Tethys",1,0,1},{"Dione",1,0,1},{"Rhea",1,0,1},
        {"Titan",1,1,1},{"Uranus",.977f,1,1},{"Neptune",.983f,1,1}};
    int id=-1,resident=0;
    float longitude=0,latitude=0,distance=3,phase=.65f;
    bool next=false,prev=false;
    static void upload(GPU &g,string name,int slot){
        auto data=readFile("data/orbit/"+name+".orb");
        UINT h[3];
        if(data.size()<sizeof h)throw runtime_error("Missing orbit map "+name);
        memcpy(h,data.data(),sizeof h);
        if(!h[0]||!h[1]||h[0]>8192||h[1]>4096||!h[2]||h[2]>13)
            throw runtime_error("Invalid orbit map "+name);
        g.texture(slot,h[0],h[1],data.data()+sizeof h,data.size()-sizeof h,true,h[2]);
    }
    using V=dyn::V;
    static constexpr double radii[]={0,0,71492,1821.6,1560.8,2634.1,2410.3,60268,198.2,252.1,531.1,561.4,763.8,2574.73};
    static int family(int i){return i>=2&&i<=6?2:i>=7&&i<=13?7:0;}
    struct State { V p,v; };
    vector<State> tracks[6];
    bool estimated=false;
    double offsetDays=0;
    int from=-1;
    double elapsed=0,oldLon=0,oldLat=0,oldRange=0;
    static constexpr double duration=10;
    void loadTracks(){
        if(!tracks[0].empty())return;
        for(int i=0;i<6;i++){
            auto data=readFile("data/orbit/"+to_string(601+i)+".vec");
            static_assert(sizeof(State)==48);
            if(data.size()!=52585*sizeof(State))throw runtime_error("Invalid Saturn ephemeris");
            tracks[i].resize(52585);
            memcpy(tracks[i].data(),data.data(),data.size());
        }
    }
    // JPL Horizons SAT441L, Saturn-centric ICRF, km and km/s. TT approximates TDB.
    V saturn(int i,double tt,V pole){
        double hour=(tt-9131.5)*24;
        if(hour<0||hour>52584){
            estimated=true;
            const double period[]={.942422,1.370218,1.887802,2.736916,4.517503,15.94542};
            auto p=hour<0?tracks[i].front().p:tracks[i].back().p;
            double a=remainder((hour-clamp(hour,0.,52584.))/24,period[i])*360*rad/period[i];
            return p*cos(a)+pole.cross(p)*sin(a)+pole*(pole.dot(p)*(1-cos(a)));
        }
        // Four-node Hermite basis uses both position and velocity at each hour.
        int first=clamp(int(hour)-1,0,52581);
        double t=hour-first;
        V position{};
        for(int j=0;j<4;j++){
            double l=1,g=0;
            for(int k=0;k<4;k++)if(k!=j){
                l*=(t-k)/(j-k);
                g+=1./(j-k);
            }
            const auto &a=tracks[i][first+j];
            position=position+(a.p*(1-2*g*(t-j))+a.v*(3600*(t-j)))*(l*l);
        }
        return position;
    }
    double pan=0,oldPan=0;
    astro_utc_t utc{};
    string clockLabel() const {
        string label;
        if(id==1){
            constexpr const char* views[]={"Natural","Neutral","Radar","Elevation","Thermal","UV","Clear"};
            label=string("  |  ")+views[venusView]+"   I change view";
            if(!surface)return label;
        }
        if(!family(id)&&!((id==0||id==1)&&surface))return "";
        char text[80];
        sprintf_s(text,"  |  %04d-%02d-%02d %02d:%02d UTC%s",utc.year,utc.month,utc.day,utc.hour,utc.minute,
                  phase==0?"":"  light override");
        return label+text;
    }
    bool surface=false,seekDay=false;
    float east=0,north=0,heading=0,tilt=.13f,lift=0;
    vector<short> heights;
    unique_ptr<planet::MappedAsset> mappedHeight;
    const short* localField()const{
        return mappedHeight?reinterpret_cast<const short*>(mappedHeight->data()):
               heights.empty()?nullptr:heights.data();
    }
    bool infrared=false;
    int venusView=0;
    bool venusSurvey=false,mercurySurvey=false;
    planet::d3d12::RegionStream regionalStream;
    int site=0;
    enum Ride {Foot,Rotor,Wing,Probe} ride=Foot;
    float vx=0,vz=0,vy=0,speed=14,descent=0;
    int lastKey=0;
    void home(){
        east=heading=lift=vx=vz=vy=descent=0;
        north=site==2?-130.f:site==1?23.f:0;
        if(site==1)heading=1.02f;
        if(site==3||site==4){
            heading=float((site==3?195:240)*rad);
        }
        tilt=site==3?-.31f:site==4?-.21f:-.12f;ride=Foot;
        if(site>=5 && site<5+int(size(titanLookouts))){
            auto &view=titanLookouts[site-5];
            heading=float(view.heading*rad);
            tilt=float(view.pitch*rad);
        }
    }
    void mode(Ride r){
        ride=r;vx=vz=vy=0;speed=14;
        if(r==Wing)lift=max(55.f,lift);
        if(r==Probe){home();ride=Probe;descent=0;lift=400000;tilt=-.52f;}
    }
    string titanStatus()const{
        const char* zone=site==0?"Huygens":site==1?"Dunes":site==2?"Northern shore":site==3?"Vid Flumina":site==4?"Ligeia Mare":titanLookouts[site-5].label;
        const char* vehicle=ride==Probe?(descent<14?"Entry":descent<35?"Main chute":"Stabilizer chute"):
            ride==Rotor?"Rotor":ride==Wing?"Wing":"Walk";
        return string("  |  ")+zone+"  "+vehicle+"  "+to_string(int(lift))+" m   1-8 Sites  F Rotor  G Wing  P Descent  Home Walk";
    }
    void advanceTitan(float dt,float thrust,float side,float climb){
        if(ride==Probe){
            // Accelerated altitude profile, not telemetry or a flight integrator.
            descent=min(110.f,descent+dt);
            static constexpr float sec[]={0,8,14,35,65,88,103,110};
            static constexpr float alt[]={400000,240000,155000,110000,24000,2800,80,0};
            int j=0;while(j<6&&descent>sec[j+1])++j;
            float t=(descent-sec[j])/(sec[j+1]-sec[j]);
            lift=expf(logf(alt[j]+50)*(1-t)+logf(alt[j+1]+50)*t)-50;
            east=210*(1-descent/110);north=-.44f*east;
            if(descent>=110){ride=Foot;lift=0;tilt=-.1f;}
            return;
        }
        float floor=ground(east,north);
        if(ride==Foot){
            float x=east+dt*(thrust*sinf(heading)+side*cosf(heading));
            float z=north+dt*(thrust*cosf(heading)-side*sinf(heading));
            lift=clamp(lift+dt*(8+lift*.85f)*climb,0.f,float(bodyRadius(Body::Titan)*5));
            if(!titanBasin(x,z)||ground(x,z)>.05f){east=x;north=z;}
            return;
        }
        float y=floor+lift;
        if(ride==Rotor){
            // Velocity hold, with bounded thrust and Titan gravity.
            float ax=thrust*sinf(heading)+side*cosf(heading),az=thrust*cosf(heading)-side*sinf(heading);
            vx+=dt*clamp(12*ax-vx,-2.f,2.f);
            vz+=dt*clamp(12*az-vz,-2.f,2.f);
            vy+=dt*(clamp(1.352f+2*(5*climb-vy),0.f,4.5f)-1.352f);
        }else{
            speed=clamp(speed+dt*(3*thrust+.3f-.0016f*speed*speed),4.f,28.f);
            heading+=dt*side*.24f;
            vx=speed*sinf(heading);vz=speed*cosf(heading);
            // Assisted powered wing. Lift limited by dynamic pressure.
            float liftAccel=min(.5f*5.3f*speed*speed*.012f*1.25f,max(0.f,1.352f+climb*.9f-.38f*vy));
            vy+=dt*(liftAccel-1.352f);
        }
        east+=dt*vx;north+=dt*vz;
        lift=clamp(y+vy*dt-ground(east,north),0.f,500.f);
        if(lift==0||lift==500){
            vy=0;if(!lift&&ride==Wing)ride=Rotor;
        }
    }
    void selectTitanSite(GPU &g,int slot){
        site=slot;land(g);
        // Start above the bank so the waterway is visible. Home still
        // returns to walking on the same patch of dry ground.
        if(site==3||site==4){
            mode(Rotor);
            lift=site==3?170.f:95.f;
            heading=float((site==3?225:144)*rad);
            tilt=site==3?-.56f:-.32f;
        }else if(site>=5){
            mode(Rotor);
            lift=titanLookouts[site-5].hover;
        }
    }
    void titanInput(GPU &g,float dt){
        auto key=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        int button=0;
        for(int k:{49,50,51,52,53,54,55,56,70,71,80,36})if(key(k))button=k;
        if(button&&button!=lastKey){
            if(button>='1'&&button<='8')selectTitanSite(g,button-'1');
            if(button=='F'&&ride!=Probe)mode(Rotor);
            if(button=='G'&&ride!=Probe)mode(Wing);
            if(button=='P'){site=0;land(g);mode(Probe);}
            if(button==VK_HOME)land(g);
        }
        lastKey=button;
        float scale=ride==Foot?(key(VK_SHIFT)?8.f:1.4f):1.f;
        advanceTitan(dt,scale*(key('W')-key('S')),scale*(key('D')-key('A')),float(key('E')-key('Q')));
        if(key('R'))offsetDays=0;
        if(key('L'))seekDay=true;
        offsetDays+=dt*.25*(key(VK_OEM_PLUS)-key(VK_OEM_MINUS));
    }
    float datum=0;
    mutable shared_ptr<roaming::Source> survey;
    shared_ptr<roaming::Page> page;
    future<unique_ptr<roaming::Page>> pending;
    roaming::Chart homeChart()const{
        Body b=Body(id+3);
        return {siteLongitude(b,site),siteLatitude(b,site),bodyRadius(b)};
    }
    roaming::Chart chart()const{return page?page->chart:homeChart();}
    bool global()const{return surface;}
    bool descending=false,endHeld=false;
    float descentStart=0,descentTime=0,descentPitch=0;
    void beginLanding(GPU& g){
        if(!localWorld(Body(id+3))||from>=0)return;
        if(!surface){
            float altitude=float(max(.035,double(distance)-1)*bodyRadius(Body(id+3)));
            land(g);
            // A survey-backed globe can descend at the selected coordinate.
            // Rebase before computing clearance, even at a remote site.
            if((id==1 && venusSurvey)||(id==0 && mercurySurvey)){
                double lon=longitude/rad,lat=latitude/rad;
                stream(g,lon,lat);
                auto at=chart().xy(lon,lat);
                east=at.first;north=at.second;
                altitude-=ground(east,north)+1.7f;
            }
            lift=altitude;tilt=-1.54f;
        }
        if(id==13)ride=Foot;
        descending=lift>0;descentStart=lift;descentPitch=tilt;descentTime=0;
    }
    void approach(float dt){
        if(!descending)return;
        float u=landingProgress(descentTime+=dt,descentStart);
        lift=descentClearance(u,descentStart);
        tilt=landingAngle(u,descentPitch);
        if(u>=1){descending=false;lift=0;}
    }
    void stream(GPU& g,double lon,double lat,bool overview=false,bool prefetchOnly=false,double altitude=0){
        if(!global())return;
        // Keep the authored site resident during orbital observation. Explicit
        // prefetches still warm a named landing without blocking the camera.
        const bool titan=id==13;
        if(titan && page && altitude>=30000 && !overview && !prefetchOnly)return;
        const bool airborne=titan && page && altitude>=3000;
        if((id==1 && venusSurvey)||(id==0 && mercurySurvey))regionalStream.update(g,lon,lat);
        auto origin=homeChart();
        auto [x,z]=chart().xy(lon,lat);
        float distance=max(abs(x),abs(z));
        // Venus jets can travel hundreds of metres during a full chart
        // rebuild. Start ahead of the handoff, without moving contact early.
        planet::StreamPolicy policy{id==1||id==0||titan?320.f:490.f};
        if(page&&distance<policy.prefetch)return;
        if(!survey)survey=make_shared<roaming::Source>(Body(id+3));
        auto build=[&](){
            auto c=policy.next(origin,chart(),lon,lat);
            return [source=survey,c,base=datum,previous=page](){
                return make_unique<roaming::Page>(*source,c,base,previous.get());
            };
        };
        if(!pending.valid())pending=async(launch::async,build());
        if(prefetchOnly || (page&&distance<policy.commit))return;
        // Editors can keep rendering the 64 m grid while a fine page
        // catches up. Keep synchronous coverage for contact and teleports.
        if(page&&(airborne||distance<policy.limit(overview))&&pending.wait_for(chrono::seconds(0))!=future_status::ready)return;
        auto next=pending.get();
        auto [u,v]=next->chart.xy(lon,lat);
        // A fast descent can overrun a queued page. Never synchronously
        // generate a second page aloft. Keep improvements inside the wide
        // grid; otherwise request a fresh page at the current subpoint.
        float candidate=max(abs(u),abs(v));
        if(airborne && candidate>480 && (candidate>=distance || candidate>=policy.overviewLimit)){
            pending=async(launch::async,build());
            return;
        }
        auto decision=policy.assess(distance,candidate,overview||airborne);
        if(airborne && decision==planet::StreamPolicy::Decision::Rebuild)
            decision=planet::StreamPolicy::Decision::Publish;
        if(decision==planet::StreamPolicy::Decision::Discard)return;
        if(decision==planet::StreamPolicy::Decision::Rebuild)next=build()();
        auto [plon,plat]=next->chart.ll(0,0);
        auto [dx,dz]=origin.xy(plon,plat);
        // Preserve lattice phase beyond the authored field. Saturating a
        // coordinate made material grain and rocks move at every handoff.
        if(max(abs(dx),abs(dz))>65536){
            next->ox=98304.f+float(next->chart.shiftX);
            next->oz=98304.f+float(next->chart.shiftZ);
            if(id==1){
                // Give each remote Venus chart its own material and stone
                // pattern, preserving phase as the page slides in that chart.
                auto &c=next->chart;
                next->ox+=float(round(remainder(c.r*cos(c.lat*rad)*sin(c.lon*rad),49152.)));
                next->oz+=float(round(remainder(c.r*sin(c.lat*rad),49152.)));
            }
        }else{
            next->ox=roundf(dx);next->oz=roundf(dz);
        }
        auto upload=[&](int slot,const vector<float>& data){
            int size=slot==0?512:1024;
            g.texture(slot,size,size,data.data(),data.size()*sizeof(float),false,1,false,false,1,DXGI_FORMAT_R32_FLOAT);
        };
        if(id==1||id==0||titan)g.stageTerrain(next->nearGrid,next->farGrid,!page);
        else{upload(0,next->nearGrid);upload(1,next->farGrid);}
        g.ridgeValid=false;
        page=move(next);
    }
    bool titanBasin(float x,float z)const{
        if(id!=13)return false;
        if(page&&(page->hydroMask&(1u<<12)))return true; // contact is always in the central square
        return site==2 && localField() &&
            max(abs(x+(page?page->ox:0)),abs(z+(page?page->oz:0)))<1800;
    }
    bool titanPassable(double lon,double lat)const{
        auto [x,z]=chart().xy(lon,lat);
        if(page&&max(abs(x),abs(z))<=1250)return !titanBasin(x,z)||ground(x,z)>.05f;
        auto [s,t]=homeChart().xy(lon,lat);
        if(site==2&&localField()&&max(abs(s),abs(t))<1800)return terrainAt(lon,lat)>.05f;
        return !survey||survey->hydro.distance(lon,lat)>=roaming::TitanHydro::reach||terrainAt(lon,lat)>.05f;
    }
    // Wheels use the underlying signed bed through both authored and
    // streamed regions. Cameras and walking keep the liquid surface.
    float terrainAt(double lon,double lat,bool bed=false)const{
        auto [x,z]=chart().xy(lon,lat);
        if(global()&&max(abs(x),abs(z))>(page?1250:1100)){
            auto [sx,sz]=homeChart().xy(lon,lat);
            float range=survey&&survey->continuous?float(hypot(sx,sz)):float(max(abs(sx),abs(sz)));
            if(localField()&&range<1100)return nativeGround(sx,sz,bed);
            if(!survey)survey=make_shared<roaming::Source>(Body(id+3));
            float h=float(survey->height(lon,lat,true));
            if(!bed&&id==13&&survey->hydro.distance(lon,lat)<roaming::TitanHydro::reach)return max(0.f,h);
            float u=clamp((range-1100)/700,0.f,1.f);
            h=survey->regionalHeight(sx,sz,h);
            if(!localField()||u>=1)return h;
            float authored=nativeGround(sx,sz,true);
            float blended=authored+(h-authored)*u*u*(3-2*u);
            return !bed&&id==13&&site==2?max(0.f,blended):blended;
        }
        return ground(clamp(x,-2047.f,2046.f),clamp(z,-2047.f,2046.f),bed);
    }
    float ground(float x,float z,bool bed=false)const{
        if(!page)return nativeGround(clamp(x,-2047.f,2046.f),clamp(z,-2047.f,2046.f),bed);
        auto vertex=[&](float a,float b){
            float s=a+page->ox,t=b+page->oz;
            float w=clamp(((survey&&survey->continuous?hypotf(s,t):max(abs(s),abs(t)))-1100)/700,0.f,1.f);
            float globalHeight=datum+page->sample(a,b);
            if(w<1&&localField()){
                w=w*w*(3-2*w);
                globalHeight=nativeGround(s,t,true)*(1-w)+globalHeight*w;
            }
            return !bed&&titanBasin(a,b)?max(0.f,globalHeight):globalHeight;
        };
        return planet::triangle(x,z,vertex);
    }

    // The globe follows the observer, independent of the last resident DEM.
    roaming::Chart viewChart(const Frame& f)const{
        return f.backdropOnly?roaming::Chart{f.geo.x,f.geo.y,bodyRadius(Body(id+3))}:chart();
    }
    Frame innerSurface(Frame f,double hour,float t){
        auto body=id==1?BODY_VENUS:BODY_MERCURY;
        auto planet=Body(id+3);
        auto date=Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),hour/24+t/86400.+offsetDays);
        auto [lon,lat]=viewChart(f).ll(east,north);
        auto setup=[&](astro_time_t at){
            auto axis=Astronomy_RotationAxis(body,&at);
            if(axis.status!=ASTRO_SUCCESS)throw runtime_error("Inner planet axis unavailable");
            V pole{axis.north.x,axis.north.y,axis.north.z},node=dyn::Z.cross(pole).unit();
            double angle=remainder(axis.spin,360.)*rad;
            V prime=node*cos(angle)+pole.cross(node)*sin(angle);
            auto basis=solar::Basis{prime,pole.cross(prime),pole}.horizon(lon,lat);
            auto pack=[&](V v,double w=0){
                auto p=basis.local(v);
                return XMFLOAT4(float(p.x),float(p.y),float(p.z),float(w));
            };
            V center=solar::System::position(body,at);
            f.sun=pack(center.unit()*-1);
            f.solar[15]=pack(dyn::X,solar::au/center.length());
            f.solar[16]=pack(dyn::Y,at.tt/365.25);
            f.solar[17]=pack(dyn::Z,44);
            utc=Astronomy_UtcFromTime(at);
        };
        if(seekDay){
            double best=-10,advance=0;
            for(int day=0;day<176;day++){
                setup(Astronomy_AddDays(date,day));
                double score=-abs(f.sun.y-(site==1?.079f:.36f))+.06*f.sun.x;
                if(score>best){advance=day;best=score;}
            }
            offsetDays+=advance;seekDay=false;
            date=Astronomy_AddDays(date,advance);
        }
        setup(date);
        f.solar[13]={0,0,0,float(findSite(planet,site)->material)};
        f.solar[14]={east,ground(east,north)-datum+lift+1.7f,north,t};
        if(id==0 && mercurySurvey){
            f.solar[10].w=f.backdropOnly?-2.f:-1.f; // Mercury globe only / terrain mesh
            f.solar[11].z=datum;
        }
        if(id==1){
            double h=f.backdropOnly?double(f.geo.z):f.solar[14].y+datum;
            f.solar[11]={float(venusView),float(venus::column(h).density),datum,t};
            f.solar[10].w=venusSurvey?1.f:0.f;
        }
        return f;
    }
    void land(GPU &g){
        pending={};page.reset();survey.reset();mappedHeight.reset();
        auto spec=findSite(Body(id+3),site);
        if(!spec)throw runtime_error("No surface data for this site");
        if(id==13)upload(g,"TitanSurface",24);
        string path=string("data/orbit/")+spec->stem;
        bool continuous=false,surveyOnly=false;
        if(id==0 && mercurySurvey){
            char flag[2]{};
            surveyOnly=GetEnvironmentVariableA("SIM2027_MERCURY_SURVEY_ONLY",flag,2)==1 && flag[0]=='1';
            string cooked="data/orbit/MercurySurvey"+to_string(site);
            continuous=filesystem::exists(cooked+".far") && filesystem::exists(cooked+".height") &&
                       filesystem::exists(cooked+".ice") && filesystem::exists(cooked+".datum");
            if(continuous)path=cooked;
        }
        datum=0;
        if(spec->hasDatum&&!(ifstream(path+".datum")>>datum))throw runtime_error(path+" reference height missing");
        if(spec->regionalDEM){
            survey=make_shared<roaming::Source>(Body(id+3));
            survey->continuous=continuous;
            survey->surveyOnly=surveyOnly;
            survey->datum=datum;
            survey->origin=homeChart();
        }
        if(!surveyOnly&&spec->regionalDEM&&filesystem::exists(path+".far")){
            auto farData=readFile(path+".far");
            if(farData.size()!=2048*2048*2)throw runtime_error("Bad regional heights");
            survey->regional.resize(2048*2048);
            memcpy(survey->regional.data(),farData.data(),farData.size());
            g.texture(25,2048,2048,farData.data(),farData.size());
        }
        if(surveyOnly||spec->material==6||!filesystem::exists(path+".height")){
            // A single neutral texel keeps the descriptor valid. Contact and
            // rendering both sample the rolling grid, including at the entry.
            short zero=0;unsigned char mask=128;
            vector<short>().swap(heights);
            g.texture(26,1,1,&zero,2);
            g.texture(27,1,1,&mask,1,false,1,true);
        }else if(id==13){
            // The authored field stays mapped for CPU contact. The material
            // mask is needed only while uploading the immutable site texture.
            vector<short>().swap(heights);
            mappedHeight=make_unique<planet::MappedAsset>(path+".height");
            if(mappedHeight->size()!=4096*4096*2)throw runtime_error("Invalid Titan height field");
            g.texture(26,4096,4096,mappedHeight->data(),mappedHeight->size());
            if(filesystem::exists(path+".ice")){
                planet::MappedAsset mask(path+".ice");
                if(mask.size()!=4096*4096)throw runtime_error("Invalid Titan surface mask");
                g.texture(27,4096,4096,mask.data(),mask.size(),false,1,true);
            }else{
                unsigned char neutral=128;
                g.texture(27,1,1,&neutral,1,false,1,true);
            }
        }else{
        auto h=readFile(path+".height");
        auto m=filesystem::exists(path+".ice")?readFile(path+".ice"):decltype(h)(4096*4096, char(128));
        if(h.size()!=4096*4096*2||m.size()!=4096*4096)throw runtime_error("Invalid surface field");
        heights.resize(4096*4096);
        memcpy(heights.data(),h.data(),h.size());
        g.texture(26,4096,4096,h.data(),h.size());
        g.texture(27,4096,4096,m.data(),m.size(),false,1,true);
        }
        surface=seekDay=true;
        if(global())stream(g,homeChart().lon,homeChart().lat);
        east=id==9?-95.f:0.f;north=lift=heading=0;tilt=.13f;
        if(id==13)home();
        if(id==1){phase=0;tilt=-.12f;}
        if(id==0){phase=0;heading=float((site==1?176:site==2?284:15)*rad);tilt=-.07f;}
    }
    float nativeGround(float x,float z,bool bed=false) const {
        if(!localField())return 0;
        int i=int(floor(x)),j=int(floor(z));
        float u=x-i,v=z-j;
        auto p=localField()+(2048+j)*4096+2048+i;
        // Follow the two triangles in the terrain index buffer.
        float h=u+v<=1?p[0]*(1-u-v)+p[1]*u+p[4096]*v:
            p[4097]*(u+v-1)+p[1]*(1-v)+p[4096]*(1-u);
        auto spec=findSite(Body(id+3),site);
        return datum+(spec->material==3&&!bed?max(0.f,h):h)*(spec->heightScale/32767);
    }
    void walk(GPU &g,float dt,double mx,double my){
        auto key=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        heading+=float(mx)+dt*(key(VK_RIGHT)-key(VK_LEFT));
        tilt=clamp(tilt-float(my)+dt*(key(VK_UP)-key(VK_DOWN)),-1.54f,1.54f);
        if(id==0){
            int selected=key('1')?0:key('2')?1:key('3')?2:site;
            if(selected!=site){site=selected;land(g);}
        }
        if(id==13){
            titanInput(g,dt);
            if(ride!=Probe){
                auto [lon,lat]=chart().ll(east,north);
                stream(g,lon,lat);
                auto at=chart().xy(lon,lat);east=at.first;north=at.second;
            }
            return;
        }
        float step=dt*(key(VK_SHIFT)?12.f:1.45f);
        float f=step*(key('W')-key('S')),r=step*(key('D')-key('A'));
        east+=f*sinf(heading)+r*cosf(heading);
        north+=f*cosf(heading)-r*sinf(heading);
        if(max(abs(east),abs(north))>385||page){
            auto [lon,lat]=chart().ll(east,north);
            stream(g,lon,lat);
            auto pos=chart().xy(lon,lat);
            east=pos.first;north=pos.second;
        }
        float vertical=step*3+dt*lift*(key(VK_SHIFT)?1.35f:.38f);
        lift=clamp(lift+vertical*(key('E')-key('Q')),0.f,float(5*bodyRadius(Body(id+3))));
        offsetDays+=dt*.25*(key(VK_OEM_PLUS)-key(VK_OEM_MINUS));
        if(key('R'))offsetDays=0;
        if(key('L'))seekDay=true;
        if(key(VK_HOME)){pending={};page.reset();stream(g,homeChart().lon,homeChart().lat);east=id==9?-95.f:0.f;north=lift=0;heading=id==0?float((site==1?176:site==2?284:15)*rad):0;tilt=id==0?-.07f:.13f;}
    }
    void systemFrame(Frame &f,astro_time_t date){
        utc=Astronomy_UtcFromTime(date);
        int base=family(id),count=base==7?7:5;
        auto planet=base==7?BODY_SATURN:BODY_JUPITER;
        auto axis=Astronomy_RotationAxis(planet,&date);
        V pole{axis.north.x,axis.north.y,axis.north.z};
        V x=dyn::Z.cross(pole).unit(),y=pole.cross(x);
        auto angle=[&](V v){return atan2(y.dot(v),x.dot(v));};
        V centers[7]{};
        estimated=false;
        if(base==7){
            for(int j=1;j<count;j++)centers[j]=saturn(j-1,date.tt,pole);
        }else{
            auto m=Astronomy_JupiterMoons(date);
            int j=1;
            for(auto v:{m.io,m.europa,m.ganymede,m.callisto}){
                if(v.status!=ASTRO_SUCCESS)throw runtime_error("Jovian ephemeris unavailable");
                centers[j++]=V{v.x,v.y,v.z}*(solar::au/1000);
            }
        }
        V light=solar::System::position(planet,date).unit()*-1;
        auto az=[&](int target,double lon){
            return lon+(target==base?angle(light)+.55:angle(centers[target-base])+.56);
        };
        double a=az(id,longitude),b=latitude,range=distance*radii[id];
        V focus=centers[id-base];
        double look=pan;
        if(from>=0){
            double t=clamp(elapsed/duration,0.,1.);
            double u=t*t*(3-2*t);
            look=oldPan+(pan-oldPan)*u;
            double start=az(from,oldLon);
            a=start+remainder(a-start,360*rad)*u;
            b=oldLat+(b-oldLat)*u;
            // Lift the camera above the orbital plane during the crossing.
            V origin=centers[from-base];
            double span=(focus-origin).length();
            double blend=u*u/(u*u+(1-u)*(1-u));
            focus=origin+(focus-origin)*blend;
            range=exp(log(oldRange)*(1-u)+log(range)*u)+span*.65*4*blend*(1-blend);
            b+=(1.22-b)*4*u*(1-u);
        }
        V radial=x*cos(a)+y*sin(a),back=radial*cos(b)+pole*sin(b);
        V right=pole.cross(radial),up=back.cross(right),eye=focus+back*range;
        V forward=right*sin(look)-back*cos(look);
        right=right*cos(look)+back*sin(look);
        back=forward*-1;
        if(surface){
            V toward=centers[id-base].unit()*-1;
            V eq=(toward-pole*toward.dot(pole)).unit();
            double lat=viewChart(f).ll(0,0).second*rad;
            if(id==13||id==3||page){
                double lon=viewChart(f).ll(0,0).first*rad;
                eq=eq*cos(lon)+pole.cross(eq)*sin(lon);
            }
            up=eq*cos(lat)+pole*sin(lat);
            right=pole.cross(eq);
            back=right.cross(up);
            eye=focus+up*(radii[id]+(f.backdropOnly?f.geo.z:ground(east,north)+lift+1.7)*.001)+
                (right*east-back*north)*.001;
        }
        auto pack=[&](V v,double w=0){return XMFLOAT4(float(v.dot(right)),float(v.dot(up)),float(-v.dot(back)),float(w));};
        for(int j=0;j<count;j++){
            V delta=centers[j]-eye;
            f.solar[j]=pack(delta*(1/radii[base]),radii[base+j]/radii[base]);
            double spin=j?angle(centers[j]*-1):remainder(axis.spin,360.)*rad;
            if(j<5)f.solar[7+j]=pack(x*cos(spin)+y*sin(spin),targets[base+j].gain);
        }
        f.solar[12]=pack(pole,targets[base].polar);
        f.solar[13]=XMFLOAT4(float(count),float(id-base),float(base),surface?float(findSite(Body(id+3),site)->material):(id==13&&infrared?-1.f:0.f));
        f.solar[15]=pack(dyn::X,solar::au/solar::System::position(planet,date).length());
        f.solar[16]=pack(dyn::Y,date.tt/365.25);
        f.solar[17]=pack(dyn::Z,surface?44:43);
        V source=light*cos(phase)+pole.cross(light)*sin(phase)+pole*(pole.dot(light)*(1-cos(phase)));
        bool blocked=false;
        for(int j=0;j<count;j++){
            double k=j?0:1./targets[base].polar-1;
            V delta=centers[j]-eye;
            V d=delta+pole*(k*delta.dot(pole)),v=(source+pole*(k*source.dot(pole))).unit();
            if(d.dot(v)>0 && d.cross(v).length()<radii[base+j])blocked=true;
        }
        f.sun=pack(source,blocked?-1:0);
    }
    void select(GPU &g,int i){
        // Complete outstanding CPU jobs before dropping the old mapping.
        pending={};
        if(page){
            float zero=0;
            for(int slot:{0,1})g.texture(slot,1,1,&zero,sizeof zero,false,1,false,false,1,DXGI_FORMAT_R32_FLOAT);
        }
        page.reset();survey.reset();mappedHeight.reset();vector<short>().swap(heights);
        surface=descending=venusSurvey=mercurySurvey=false;
        // Orbit-only arrivals never call land(). Retire any previous site or
        // inner-system night maps while keeping valid descriptors for the atlas.
        if(!g.textures[26] || g.textures[26]->GetDesc().Width!=1){
            short zero=0;unsigned char neutral=128;
            g.texture(26,1,1,&zero,2);
            g.texture(27,1,1,&neutral,1,false,1,true);
        }
        if(id<0||id==0||id==1||id==13)upload(g,"Rings",25);
        if(id!=i)site=0;
        id=(i+int(size(targets)))%int(size(targets));
        regionalStream={};
        if(id==0){
            char legacy[2]{};
            mercurySurvey=filesystem::exists("data/orbit/MercuryMDIS.orb") &&
                !(GetEnvironmentVariableA("SIM2027_LEGACY_MERCURY",legacy,2)==1 && legacy[0]=='1');
            planet::d3d12::bindMercury(g,regionalStream,bodyRadius(Body::Mercury),mercurySurvey);
            resident=0;
        }
        if(id==1){
            venusSurvey=planet::d3d12::bindVenus(g,regionalStream);
            if(!venusSurvey){
                short zero=0;
                g.texture(23,1,1,&zero,2);
            }
            resident=0;
        }
        if(id>=2 && !family(id)){
            // Standalone outer planets have no satellite array.
            unsigned blank=0;
            g.texture(23,1,1,&blank,4,true,1);
            resident=0;
        }
        if(family(id)){
            if(family(id)==7)loadTracks();
            if(resident!=family(id)){
                resident=family(id);
                upload(g,string(targets[resident].name)+"System",23);
            }
        }
        from=-1;pan=0;estimated=false;
        upload(g,mercurySurvey?"MercuryMDIS":targets[id].name,24);
        longitude=0;latitude=id==7?.39f:.12f;distance=id==7?4.f:2.55f;phase=family(id)?0:.65f;
        if(family(id)&&id!=family(id)){distance=3.65f;latitude=.08f;pan=.24;}
    }
    void travel(GPU &g,int dest){
        int start=id;
        oldPan=pan;float previousPhase=phase;
        oldLon=longitude;oldLat=latitude;oldRange=family(id)?distance*radii[id]:1;
        select(g,dest);
        if(family(start)&&family(start)==family(id)&&start!=id){
            from=start;elapsed=0;phase=previousPhase;
        }
    }
    void update(GPU &g,float dt,double mx,double my){
        auto key=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        bool end=key(VK_END)&&!key(VK_CONTROL)&&!key(VK_SHIFT);
        if(end&&!endHeld){
            if(descending)descending=false;else beginLanding(g);
        }
        endHeld=end;
        if(id==1){
            if(key('I')&&!lastKey)venusView=(venusView+1)%7;
            lastKey=key('I');
        }
        if(descending&&(key('E')||key('Q')||key(VK_HOME)))descending=false;
        if(descending){approach(dt);return;}
        if(surface){walk(g,dt,mx,my);return;}
        bool n=key(VK_NEXT),p=key(VK_PRIOR);
        if(from<0&&((n&&!next)||(p&&!prev)))travel(g,id+(n?1:-1));
        next=n;prev=p;
        if(from>=0){
            elapsed+=dt;
            if(elapsed>=duration)from=-1;
            return;
        }
        if(id==13){
            if(key('I')&&!lastKey)infrared=!infrared;
            lastKey=key('I');
        }
        if(family(id)){
            pan=remainder(pan+dt*(key('D')-key('A')),360*rad);
            offsetDays+=dt*.25*(key(VK_OEM_PLUS)-key(VK_OEM_MINUS));
            if(key('R')){phase=0;offsetDays=0;pan=id==family(id)?0:.24;}
        }
        float scale=min(1.f,distance-1);
        longitude=remainderf(longitude+scale*(float(mx)+dt*(key(VK_RIGHT)-key(VK_LEFT))),6.2831853f);
        latitude=clamp(latitude+scale*(float(my)+dt*(key(VK_UP)-key(VK_DOWN))),-1.57f,1.57f);
        distance=1+clamp((distance-1)*expf(dt*(key('S')-key('W'))),.035f,15.f);
        phase=remainderf(phase+dt*(key('E')-key('Q')),6.2831853f);
    }
    template<class C,class W> Frame frame(C &c,W &w,float aspect,float t,bool vr){
        if(id<0)return c.frame(w,aspect,t,vr);
        c.alt=1e9;c.yaw=surface?heading:0;c.pitch=surface?tilt:0;c.viewZoom=1;c.mounted=false;c.flightAxes={};
        Frame f=c.frame(w,aspect,t,vr);
        return compose(f,c.hour,t);
    }
    Frame compose(Frame f,double hour,float t){
        f.surfaceBody=id+3;
        fill_n(f.solar,15,XMFLOAT4{});
        if(!surface && (family(id)||id==14||id==15))f.solar[14].w=t;
        if(surface){
            auto b=Body(id+3);
            f.aerialOrigin={page?(localField()?44.f:45.f):0.f,float(bodyRadius(b))};
            if(page){f.cellFraction=survey&&!survey->regional.empty()?(survey->continuous?2:1):0;f.patch.x=page->ox;f.patch.y=page->oz;}
            auto [lon,lat]=viewChart(f).ll(east,north);
            // A moving editor may outrun the fine page. Use the camera's
            // surveyed clearance instead of its clamped edge sample.
            float reference=(f.backdropOnly || (mercurySurvey && f.patch.z==2))?
                f.geo.z-f.geo.w:ground(east,north);
            f.siteSphere={float(bodyRadius(b)),float(lat*rad),float(lon*rad),(mercurySurvey||id==1||id==13)?reference-datum:0};
        }
        if((id==0||id==1)&&surface)return innerSurface(f,hour,t);
        if(family(id)){
            auto date=Astronomy_AddDays(Astronomy_MakeTime(2026,6,21,0,0,0),hour/24+t/86400.+offsetDays);
            if(surface&&seekDay){
                seekDay=false;
                float best=-10;
                double advance=0;
                for(int i=0;i<48;i++){
                    static constexpr double periods[]={0,0,0,1.769,3.551,7.155,16.689,0,.942422,1.370,1.888,2.737,4.518,15.94542};
                    double d=periods[id]*i/48;
                    systemFrame(f,Astronomy_AddDays(date,d));
                    // Prefer side light on the relief and a partly lit parent planet.
                    float score=min(f.sun.y,.23f)*4-.52f*f.sun.z-.22f*abs(f.sun.z);
                    if(findSite(Body(id+3),site)->material==6)
                        score=-abs(f.sun.y-.34f)-.14f*f.sun.z-(f.sun.w<0?3.f:0.f);
                    if(id==13)score=site==1?-abs(f.sun.y-.32f)-.22f*f.sun.z:f.sun.y;
                    if(score>best){best=score;advance=d;}
                }
                offsetDays+=advance;
                date=Astronomy_AddDays(date,advance);
            }
            systemFrame(f,date);
            if(surface&&id==13&&page&&page->hydroMask){
                f.cellFraction=page->hydroMask;
                f.solar[13].w=3;
            }
            if(surface)f.solar[14]={east,ground(east,north)+1.7f+lift,north,t};
            if(surface&&id==13)f.solar[11].w=ride==Probe?descent+1:0;
            return f;
        }
        f.solar[0]={0,0,1,1/distance};
        f.solar[1]={longitude,latitude,distance,float(id)};
        f.solar[2]={targets[id].polar,targets[id].air,targets[id].gain,phase};
        if(id==1){
            f.solar[11]={float(venusView),0,0,t};
            f.solar[10].w=venusSurvey?1.f:0.f;
        }
        f.solar[17].w=42;
        f.sun={sinf(phase),0,-cosf(phase),0};
        return f;
    }
};
