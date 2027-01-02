start("F14B");
auto &s=*scene.driver();
s.u.throttle=1;
for(auto &e:s.rig->engines)e.spool=1;
advance(20);
s.origin.alt+=1800;
auto &body=s.vehicle.body;
body.velocity=body.attitude.rotate(X)*145;
scene.distanceScale=1.6;
scene.azimuth=1.05;
scene.elevation=.48;
scene.draw(camera,gpu,world,false);
#include "vapor_sources_test.inl"
auto tickVapor=[&](int count){
    for(int i=0;i<count;++i){
        V stepV=body.velocity*(1./60);
        s.origin.translate(stepV.x,stepV.y);
        s.origin.alt+=stepV.z;
        fx.update(scene.units,world,s.origin,1./60);
    }
};
fx.moisture.condensation=1;
fx.moisture.humidity=0;
tickVapor(3);
check(fx.trails.empty()&&fx.sheets.empty(),"Dry air");
check(fx.vaporVisibility(true,220,.6,1)>0 && !fx.vaporVisibility(true,270,.95,1),"Cold contrails");
for(auto &load:s.vehicle.wingLoad)load.liftN=body.mass*15;
fx.moisture.humidity=.98f;
tickVapor(30);
check(fx.trails.size()>=2 && fx.sheets.size()==4,"Humid high load");
fx.moisture.condensation=0;
tickVapor(1);
check(fx.trails.empty()&&fx.sheets.empty(),"Off clears vapor");
fx.moisture.humidity=0;
fx.moisture.condensation=2;
tickVapor(960);
check(fx.trails.size()>=4 && fx.sheets.size()==4,"Forced vapor");
for(auto &t:fx.trails)check(t.points.size()<=68 && t.points.size()>10,"Bounded histories");
capture("vapor");
auto countVapor=[&](){return count_if(gpu.sprites.begin(),gpu.sprites.end(),[](auto &v){return v.axis.w>=16;});};
auto submitted=countVapor();
check(submitted>10 && submitted<=int(fx.budget()/3),"Sprite budget");
scene.draw(camera,gpu,world,true);
check(countVapor()>0,"VR vapor submission");
auto stereoSprites=gpu.sprites;
for(float x:{-.032f,.032f}){
    auto eye=camera.frame(world,1.6f,0,true);
    eye.right.w=x;
    eye.frustum={-1,1,-.625f,.625f};
    gpu.sprites=stereoSprites;
    gpu.render(target.Get(),eye);
    dump(gpu,target,"build/vapor-eye.rgba");
    erase_if(gpu.sprites,[](auto &v){return v.axis.w>=16;});
    gpu.render(target.Get(),eye);
    dump(gpu,target,"build/vapor-base.rgba");
    auto on=readFile("build/vapor-eye.rgba"),off=readFile("build/vapor-base.rgba");
    int visible=0;
    for(size_t j=0;j<on.size();j+=4)
        visible+=int(uint8_t(on[j]))-int(uint8_t(off[j]))>12;
    check(visible>100,"Missing visible stereo condensation");
    cout<<"Eye "<<x<<" vapor pixels "<<visible<<endl;
}
fx.moisture.condensation=1;
tickVapor(1500);
check(fx.trails.empty()&&fx.sheets.empty(),"Vapor expiry");
cout<<"Vapor OK, "<<submitted<<" vapor instances"<<endl;
