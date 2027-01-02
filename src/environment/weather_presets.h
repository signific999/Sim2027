#pragma once
inline constexpr const char *weatherPresetNames[]={
    "Clear training","Wasatch winter","Dawn valley fog","Gusty crosswind",
    "Passing shower","Winter front","Thaw and refreeze","Low ceiling approach"
};
// Replace weather only. Preserve the session, time, graphics and departure.
template<class Config> void applyWeatherPreset(Config &c,int i){
    auto &w=c.weather;
    auto seed=w.seed;
    w={};w.seed=seed;w.mode=1;
    c.preset(1);c.seaState=1;c.whitecaps=true;
    w.windKts=5;w.windFrom=290;
    auto &d=w.dynamic;d.enabled=true;
    switch(i){
    case 0:w.windKts=0;w.windMode=2;w.custom=true;c.cloudCover=0;w.clarity=1;break;
    case 1:
        c.preset(2);d.temperature=12;w.humidity=.65f;
        w.ground.mode=2;w.ground.line=1850;w.ground.width=55;w.ground.cleared=.8f;break;
    case 2:
        w.humidity=.99f;w.windKts=2;d.autoFog=true;w.depthM=200;w.featherM=65;w.confined=true;break;
    case 3:
        c.preset(2);w.windKts=14;w.windFrom=280;w.windProfile.gustKts=26;w.windProfile.turbulence=1.6f;
        w.windProfile.count=2;w.windProfile.layers[0]={650,22,295};w.windProfile.layers[1]={2500,40,315};break;
    case 4:
        c.preset(2);d.autoSurface=true;d.count=4;
        d.keys[0]={0,21,.55f,0,.35f,7,240,90};
        d.keys[1]={.35f,18,.95f,9,1,16,275,5};
        d.keys[2]={.8f,19,.85f,0,.7f,12,300,25};
        d.keys[3]={3,23,.45f,0,.2f,5,310,110};break;
    case 5:
        c.preset(3);d.autoSurface=true;d.count=4;
        d.keys[0]={0,14,.7f,0,.55f,9,230,50};
        d.keys[1]={1,11,.96f,5,1,17,310,3};
        d.keys[2]={3,7,.95f,2,.95f,13,320,4};
        d.keys[3]={6,12,.55f,0,.25f,5,350,90};break;
    case 6:
        c.preset(2);d.autoSurface=true;d.count=4;d.drying=8;
        d.keys[0]={0,4,.96f,4,1,10,300,6};
        d.keys[1]={2,7,.8f,0,.75f,6,310,25};
        d.keys[2]={5,15,.65f,0,.2f,3,330,90};
        d.keys[3]={8,5,.75f,0,.4f,3,10,65};break;
    case 7:
        c.preset(4);w.presetAir(2);w.windKts=8;w.humidity=.95f;w.visibilityKm=3;break;
    default:throw std::runtime_error("Unknown weather preset");
    }
    w.validate();
}
