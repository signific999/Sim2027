#pragma once

// Inspector and desktop report sample the same mapped surface as the wheels.
// Only a displayed crossing uses bridge temperatures. Non-pavement readings
// represent ground accumulation before clearing.
struct WeatherProbe {
    int airport=0,material=0;
    bool runway=false;
    double inset=0;
    std::string label="Ground before plowing";
    WeatherProbe(const World &world,double lon,double lat,double eye){
        if(world.picksRoadDeck(lon,lat,eye)){
            material=3;inset=.6;
            label="Bridge";
            return;
        }
        auto &catalog=airfield::catalog();
        auto site=catalog.at(lon,lat);
        if(site && site->paved(lon,lat,&runway,&inset)){
            airport=int(site-catalog.sites.data())+1;
            material=runway?4:2;
            label=site->id+(runway?" runway":" taxiway / apron");
            return;
        }
        if(roads::region(lon,lat)){
            int type=1;
            if(roads::atlas(lon,lat).material(lon,lat,false,&inset,&type)==roads::Atlas::Material::Paved){
                material=type;
                label=type==2?"Concrete road":"Asphalt road";
            }else inset=0;
        }
    }
};
