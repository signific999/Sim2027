// Standalone scenario and optional D3D12 cockpit capture.
#include "src/world/scene.h"
#include "tests/performance/Capture.h"
#include "src/xr/xr.h"
int main(int argc,char **argv) try {
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    World world;
    Camera camera;
    pilot::Actor actor;
    actor.load("actors/Actor1.XML");
    Launch config;
    config.selectScenario("RadarFlight.xml");
    pilot::Scene scene;
    scene.init(config,world,actor);
    auto &s=*scene.driver();
    auto &r=*s.rig;
    auto &sensor=r.radar.value();
    sensor.command(2);
    auto tick=[&](){scene.update({},1./60,world,camera,false,0,0);};
    for(int i=0;i<480;++i)tick();
    cout<<sensor.label()<<" tracks "<<sensor.tracks.size()<<endl;
    if(sensor.tracks.size()!=2)throw runtime_error("Expected both flights in the scan");
    sensor.command(7);
    if(argc>1 && string_view(argv[1])=="--capture"){
        GPU gpu;
        gpu.init();gpu.pipeline();world.init(gpu,s.origin.lon,s.origin.lat,true);
        s.pilotDisplays(gpu);
        auto first=s.pilotDrawTime;
        r.time=first+.010;
        sensor.command(5);
        s.pilotDisplays(gpu);
        if(s.pilotDrawTime!=first)throw runtime_error("Radar command resampled VDI early");
        r.time=first+.016;
        s.pilotDisplays(gpu);
        if(s.pilotDrawTime!=r.time)throw runtime_error("VDI missed its own interval");
        sensor.command(6);
        r.time=first;
        auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,720,1,1,gpu.format,
                {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
        r.cockpit=true;
        for(int seat:{2,0}){
            if(!seat)sensor.command(101);
            r.selectView(seat);
            s.origin.hour=19;
            s.draw(camera,gpu,world,true);
            XrView eye{XR_TYPE_VIEW};
            float pitch=seat?-.55f:-.565f;
            eye.pose.orientation.x=sinf(pitch*.5f);eye.pose.orientation.w=cosf(pitch*.5f);
            float w=seat?.72f:.587f,h=w*9/16;
            eye.fov={-atanf(w),atanf(w),atanf(h),-atanf(h)};
            auto frame=XR::eyeFrame(camera.frame(world,16.f/9,2,true),eye);
            for(int i=0;i<8;++i)gpu.render(target.Get(),frame);
            dump(gpu,target,seat?"build/radar-rear.rgba":"build/radar-repeat.rgba");
        }
    }
    sensor.command(9);
    for(int i=0;i<180;++i)tick();
    if(sensor.locked<0 || !r.optic.cue)throw runtime_error("Lost track or missing HUD cue");
    sensor.command(2);tick();
    if(r.optic.cue || !sensor.tracks.empty())throw runtime_error("Stale contact on standby");
    cout<<"Scene tracking and standby passed"<<endl;
    return 0;
}catch(const exception &e){cerr<<e.what()<<endl;return 1;}
