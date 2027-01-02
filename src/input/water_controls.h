#pragma once
namespace sea {
inline Weather configure(Weather result,const pilot::Element &root,Swell *direction=nullptr){
    if(root.tag.empty())return result;
    if(root.tag!="Water")throw runtime_error("Expected Water XML");
    auto number=[](const pilot::Element &e,string key,float lo,float hi){
        string value=e.attr(key);
        size_t n=0;
        float f=stof(value,&n);
        if(n!=value.size() || !isfinite(f) || f<lo || f>hi)
            throw runtime_error("Invalid water "+key);
        return f;
    };
    for(auto &e:root.children){
        if(e.tag=="Swell" && direction){
            direction->from=number(e,"fromDeg",0,360);
            direction->period=number(e,"periodS",7,22);
            direction->spread=number(e,"spreadDeg",0,60);
            if(e.attrs.count("moderateHsM"))direction->moderateHeight=number(e,"moderateHsM",0,3);
            if(e.attrs.count("lon"))direction->lon=number(e,"lon",-180,180);
            if(e.attrs.count("lat"))direction->lat=number(e,"lat",-90,90);
            continue;
        }
        if(e.tag=="Wind"){
            result.wind=number(e,"speedKts",0,200);
            double angle=rad*number(e,"directionDeg",0,360);
            result.east=float(sin(angle)); result.north=float(cos(angle));
            continue;
        }
        if(result.count>=15) throw runtime_error("Maximum 15 water overrides");
        Rule r;
        if(e.tag=="Body"){
            r.id=number(e,"id",0,1427688);
            if(floor(r.id)!=r.id)throw runtime_error("Expected integer lake ID");
        }else if(e.tag=="Region"){
            r.lon=number(e,"lon",-180,180);r.lat=number(e,"lat",-90,90);
            r.radius=number(e,"radiusM",1,2000000);
            r.blend=e.attrs.count("blendM")?number(e,"blendM",0,r.radius):r.radius*.2f;
        }else if(e.tag!="Global")throw runtime_error("Unknown water rule "+e.tag);
        r.state=e.attrs.count("state")?number(e,"state",0,4):-1;
        if(e.attrs.count("roughnessMultiplier"))r.scale=number(e,"roughnessMultiplier",0,10);
        else if(r.state<0)throw runtime_error("Expected state or roughnessMultiplier");
        result.rules[int(result.count++)]=r;
    }
    return result;
}
struct Controls {
    Weather scenario{},base{};
    Swell initial{};
    int lastKey=0,preset=-1,bodyId=-1;
    float amount=0,previous=0;
    void start(const string &scenarioName,const SkyWeather &sky=SkyWeather{}){
        scenario={};initial={};
        if(!scenarioName.empty())
            scenario=configure({},pilot::Element::read(pilot::resolve("scenarios",scenarioName)).child("Water"),&initial);
        if(sky.windKts>=0){
            scenario.wind=sky.windKts;
            scenario.east=float(sin(rad*sky.windFrom));
            scenario.north=float(cos(rad*sky.windFrom));
        }
        windField={sky.windMode,sky.seed,sky.windProfile};
        swell=initial;
        weather=base=scenario;
    }
    void update(World &world,const Camera &camera,bool focused,double dt,GPU &gpu){
        int key=0;
        if(focused && (GetAsyncKeyState(VK_CONTROL)&0x8000)){
            if(GetAsyncKeyState(VK_F7)&0x8000)key=7;
            if(GetAsyncKeyState(VK_F8)&0x8000)key=8;
        }
        if(key && key!=lastKey){
            if(key==8){
                try{
                    auto next=initial;
                    base=configure(scenario,pilot::Element::read("WaterLive.xml"),&next);
                    auto previousWind=weather;
                    weather=base;
                    gpu.windChanged(previousWind);
                    swell=next;
                    preset=bodyId=-1;amount=0;
                    cout<<"WaterLive.xml applied"<<endl;
                }catch(const exception &e){cerr<<"Water unchanged: "<<e.what()<<endl;}
            }else if(world.body==Body::Earth){
                auto c=world.water(camera.lon,camera.lat);
                if(c.wet()){
                    float current=world.waterState(camera.lon,camera.lat,c.id);
                    preset=c.id==bodyId && preset<4?preset+1:(c.id==bodyId?-1:0);
                    bodyId=c.id;
                    previous=current;amount=0;
                    cout<<"Water body "<<bodyId<<" preset "<<preset<<" (-1 restores scenario)"<<endl;
                }
            }
        }
        lastKey=key;
        weather=base;
        amount=min(1.f,amount+float(dt)/3);
        if(bodyId>=0 && (preset>=0 || amount<1)){
            auto &r=weather.rules[int(weather.count++)];
            r.id=float(bodyId);
            r.state=preset<0?previous:lerp(previous,float(preset),amount);
            r.weight=preset<0?1-amount:1;
        }
    }
};
}
