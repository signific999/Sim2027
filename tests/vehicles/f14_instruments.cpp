#include "src/vehicles/pcfs.h"
#include "src/vehicles/instruments/combined_asi.h"
#include <cassert>
#include <chrono>
using namespace fleet;
using namespace dyn;
struct Screens {
#include "src/vehicles/instruments/instrument_list.inl"
#include "src/vehicles/instruments/tomcat_display.inl"
#include "src/vehicles/instruments/radar_display.inl"
};

static void checkLandingPanel(Rig &r,Vehicle &v)
{
    auto section=[&](string name)->const Rig::Section&{
        for(auto &s:r.sections)if(s.name==name)return s;
        throw runtime_error(name);
    };
    auto shown=[&](string name){
        auto &s=section(name);
        assert(s.nodes.size()==1);
        return !r.nodes.at(s.nodes.front()).hidden;
    };
    auto step=[&](int ticks){
        for(int i=0;i<ticks;i++)r.evaluate({},v,Camera{},Environment{},1./240);
        r.evaluate({},v,Camera{},Environment{},0);
    };
    auto check=[&](int gear,double lever,int brake){
        for(string leg:{"Nose","Left","Right"}){
            assert(shown(leg+"GearDownIndicator")==(gear==0));
            assert(shown(leg+"GearUpIndicator")==(gear==2));
        }
        assert(shown("GearLever") && abs(section("GearLever").value-lever)<1e-6);
        assert(shown("SPDBRK_In")==(brake==0));
        assert(shown("SPDBRK_Partial")==(brake==1));
        assert(shown("SPDBRK_Full")==(brake==2));
        assert(!shown("SPDBRK_Off"));
    };
    r.startup(true,"Ready for Takeoff",&v);
    step(0);check(0,-18,0);
    r.gear();r.command("B","Airbrake");
    step(60);check(1,6,1);
    step(60);check(1,30,1);
    step(120);check(1,30,2);
    step(1200);check(1,30,2); // Legs up, doors still closing.
    assert(section("Left Gear").value==-92 && section("Left Fw Gear Door").value<0);
    step(960);check(2,30,2);
    assert(section("Left Fw Gear Door").value==0);
    r.gear();r.command("B","Airbrake");
    step(60);check(1,6,1);
    r.gear();r.command("B","Airbrake");
    step(60);check(2,30,2);
    r.gear();r.command("B","Airbrake");
    step(240);check(1,-18,0);
    step(2160);check(0,-18,0);
    r.startup(false,"Fast and Clean",&v);
    step(0);check(2,30,0);
    cout<<"Landing panel travel, reversal and startup passed"<<endl;
}

int main(int argc,char **argv)
{
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    fs::path file=argc>1?argv[1]:"vehicles/F14B/F14Bv6.veh";
    auto model=loadNative(file);
    auto &r=*model.native;
    assert(r.combinedAirspeed && r.attitudeScreen && r.headingScreen);
    assert(r.radar && r.radar->keys.size()==19 && r.radar->ddd.period==.05 && r.radar->tid.period==.1);
    auto &sensor=*r.radar;
    int ticks=0;
    auto targets=[&](auto report){
        ++ticks;
        report(1,{7000,0,0},{-180,0,0});
        report(2,{6000,0,0},{0,150,0});
        report(3,{200000,0,0},{-150,0,0});
        report(4,{-4000,0,0},{-150,0,0});
    };
    sensor.update(.1,{},X*200,targets);
    assert(!ticks);
    sensor.command(2);
    sensor.command(4);sensor.command(4); // Four bars to eight to one.
    for(int j=0;j<10;j++)sensor.update(.01,{},X*200,targets);
    assert(ticks==2 && sensor.tracks.size()==1 && sensor.find(1)->closure==380);
    sensor.command(7);sensor.command(9);
    assert(sensor.locked==1);
    for(int j=0;j<42;j++)sensor.update(.05,{},X*200,[](auto){});
    assert(sensor.locked<0);
    sensor.command(2);
    assert(sensor.tracks.empty() && sensor.mode==Awg9::Standby);
    sensor.command(2);sensor.command(14);
    sensor.update(.05,{},X*200,targets);
    assert(sensor.locked==1);
    sensor.command(101);
    assert(sensor.repeat);
    {
        Awg9 test;
        test.command(1);
        test.command(4);test.command(4);
        test.update(.05,{},X*200,[](auto emit){
            emit(0,{6000,0,0},{-100,0,0},[]{return false;});
        });
        assert(test.tracks.empty());
        test.command(1);test.command(1);
        assert(test.mode==Awg9::TWS && test.halfWidth()==40);
        test.command(13);test.command(3);
        assert(test.automatic && test.halfWidth()==20);
        test.command(1);test.command(14);
        test.update(.05,{},X*200,[](auto emit){
            for(int i=0;i<40;++i)emit(i,{6000.+i,0,0},{0,150,0});
        });
        assert(test.mode==Awg9::Pulse && test.tracks.size()==24 && test.locked==0);
    }
    Vehicle v(model.spec);
    checkLandingPanel(r,v);
    r.startup(false,"",&v);
    Environment env;
    Camera origin{};
    auto read=[&](string name){
        for(auto &s:r.sections)if(s.name==name){
            assert(!s.nodes.empty() && s.active);
            return s.value;
        }
        throw runtime_error(name);
    };
    const pair<double,double> dial[]={{0,0},{80,0},{100,42},{200,138},{300,182},
                                     {500,245},{661.7,283.34},{800,311},{1100,340}};
    for(auto [knots,expectedAngle]:dial){
        v.body.velocity={knots*1852/3600,0,0};
        r.evaluate({},v,origin,env,0);
        double angle=read("ASI"),disk=read("ASIMach");
        cout<<knots<<" kt: "<<angle<<" / "<<disk<<endl;
        assert(abs(angle-expectedAngle)<.1);
        if(knots==0)assert(abs(disk-46.5408)<.01);
        assert(disk>=0 && disk<360);
        if(knots==661.7)assert(abs(disk-175)<.1);
    }
    env.altitude=9000;
    v.body.velocity={300*1852./3600,0,0};
    r.evaluate({},v,origin,env,0);
    assert(read("ASI")<160 && abs(read("ASIMach")-175)>20);
    env.altitude=0;
    v.body.velocity={100,20,-10};
    r.evaluate({},v,origin,env,0);
    auto &panel=v.spec.panels.at(0);
    double expected=(atan2(-v.body.velocity.dot(panel.normal),100.)+panel.incidence)/rad;
    assert(abs(read("AOA_Tape")-expected/30)<1e-6);
    for(double fpm:{-9000.,-6000.,0.,6000.,9000.}){
        v.body.velocity.z=fpm*.3048/60;
        r.evaluate({},v,origin,env,0);
        auto angle=read(fpm<0?"VSI-Low":fpm>0?"VSI-High":"VSI-Mid");
        assert(fpm==0?angle==0:angle*fpm>0 && abs(angle)>160);
    }
    auto &engine=r.engines.at(0);
    assert(engine.egtLag==2.5);
    engine.enabled=false;
    double hot=engine.indicatedEgt;
    r.power(v,env,.1);
    assert(hot>400 && engine.indicatedEgt<hot && engine.indicatedEgt>400);
    cout<<r.folder<<endl;
    auto mesh=resource::stream(r.folder/"geometry.bin");
    legacy::Vertex vertex;
    int faces[4]={};
    while(mesh.read(reinterpret_cast<char*>(&vertex),sizeof vertex)){
        if(vertex.color[3]!=-40 && vertex.color[3]!=-43)continue;
        bool rear=vertex.u>.31;
        ++faces[2*rear+(vertex.color[3]==-43)];
        double u=vertex.u*1200-(rear?480:0);
        // Circular TID bezel extends up to 2% past the rotated UV square.
        assert(u>=-7 && u<=347 && vertex.v>=-.021 && vertex.v<=1.021);
    }
    for(auto count:faces)assert(count>=6);
    Screens::InstrumentList d;
    Screens::RadarPicture picture;
    picture.sample(sensor,1,pi/2);
    d.begin(); // Warm the shared font.
    auto start=chrono::steady_clock::now();
    size_t peak=0;
    for(int i=0;i<720;i++){
        d.begin();
        Screens::pilotAttitude(d,1.55*sin(i*rad),i*rad);
        Screens::pilotHeading(d,i*rad,v.body.velocity,r.headingAspect);
        Screens::detailScope(d,picture);
        Screens::tacticalScope(d,picture,480);
        d.finish();
        peak=max(peak,d.words.size());
        assert(!d.bins[8*50+7].empty() && !d.bins[850+8*50+7].empty());
        assert(d.words.size()<=GPU::bridgeCount/4);
    }
    auto duration=chrono::duration<double,micro>(chrono::steady_clock::now()-start);
    cout<<"Four screens: "<<duration.count()/720<<" us mean, "<<peak*16<<" peak bytes"<<endl;
    auto definition=pilot::Element::read(file);
    for (auto limit : {"-1", "150", "200"})
    {
        auto malformed = definition;
        for (auto &list : malformed.children)
            if (list.tag == "MeshList")
                for(auto &mesh:list.children)
                    if(mesh.attr("Filename")=="CockpitDistant.fbx")mesh.attrs["MinViewRange"]=limit;
        try {
            legacy::assemble(file, malformed);
            throw runtime_error("Accepted invalid interior LOD interval");
        } catch (const runtime_error &error) {
            if (string(error.what()).find("MinViewRange") == string::npos) throw;
        }
    }
    {
        auto malformed=definition;
        for(auto &controls:malformed.children)if(controls.tag=="Controls")
            for(auto &sections:controls.children)if(sections.tag=="Sections")
                for(auto &s:sections.children)if(s.attr("Name")=="SPDBRK_Partial")
                    for(auto &field:s.children)if(field.tag=="VisibilityValueLow")field.text="2";
        try{
            legacy::assemble(file,malformed);
            throw runtime_error("Accepted inverted visibility limits");
        }catch(const runtime_error &error){
            if(string(error.what()).find("Inverted visibility range SPDBRK_Partial")==string::npos)throw;
        }
    }
    definition.attrs["Name"]="Instrument fixture";
    for(auto &av:definition.children)if(av.tag=="Avionics")
        for(auto &actions:av.children)if(actions.tag=="Actions")
            for(auto &action:actions.children)for(auto &field:action.children)
                if(field.tag=="Name" && field.text=="F14AWG9")field.text="AWG9";
    auto renamed=legacy::assemble(file.parent_path()/"Renamed.veh",definition);
    assert(renamed.native->attitudeScreen && renamed.native->headingScreen && renamed.native->combinedAirspeed);
    assert(renamed.native->radar && renamed.native->radar->reference==90);
    assert(renamed.native->stores.size()==6);
    auto &stores=renamed.native->stores;
    for(int i=0;i<6;i+=2){
        auto &port=stores[i],&starboard=stores[i+1];
        assert(port.attached && starboard.attached && port.radar==(i==4));
        assert(port.model && port.model==starboard.model && port.radar==starboard.radar);
        assert(port.position.y>0 && port.position.y==-starboard.position.y);
    }
    {
        auto malformed=definition.child("Weapons");
        for(auto &entry:malformed.children)if(entry.tag=="Missiles")
            entry.children.at(0).attrs["MountName"]="Missing fixture station";
        try{
            legacy::loadMunitionStores(file,malformed,r,false);
            throw runtime_error("Accepted unresolved missile mount");
        }catch(const runtime_error &error){
            if(string(error.what()).find("Missing missile mount")==string::npos)throw;
        }
    }
    auto invalid=definition;
    for(auto &av:invalid.children)if(av.tag=="Avionics")
        for(auto &actions:av.children)if(actions.tag=="Actions")
            for(auto &action:actions.children)if(action.child("Name").text=="AWG9")
                for(auto &field:action.children)if(field.tag=="Data")field.children.at(1).text="ScanRateDps=0";
    try{
        legacy::assemble(file,invalid);
        throw runtime_error("Accepted zero scan rate");
    }catch(const runtime_error &error){
        if(string(error.what()).find("Invalid AWG9 setting ScanRateDps")==string::npos)throw;
    }
    for(auto &av:definition.children)if(av.tag=="Avionics")
        for(auto &actions:av.children)if(actions.tag=="Actions")
            for(auto &action:actions.children)if(action.child("Name").text=="F14HSD")
                for(auto &field:action.children)if(field.tag=="Materials")field.children.clear();
    try{
        legacy::assemble(file,definition);
        throw runtime_error("Accepted a screen with no material");
    }catch(const runtime_error &error){
        if(string(error.what()).find("Missing display material for F14HSD")==string::npos)throw;
    }
    cout<<"Renamed definition and missing-material checks passed"<<endl;
}
