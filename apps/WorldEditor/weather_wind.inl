// Wind tab. The variability controls are multipliers of the seeded field.
auto &profile=a.windProfile;
if(a.dynamic.enabled && a.dynamic.count)headingRow("Keys set speed and direction");
if(a.windMode==WindField::Dynamic){
    headingRow("GUSTS AND TURBULENCE");
    toggle("Set gust peak",profile.gustKts>=0,[](Launch &n,bool on){
        auto &w=n.weather;
        w.windProfile.gustKts=on?clamp(w.windKts+10,10.f,200.f):-1;
    });
    if(profile.gustKts>=0)
        numeric("Peak",profile.gustKts,0,200,[](Launch &n,float f){n.weather.windProfile.gustKts=f;},wind);
    numeric("Gust rate x",profile.gustRate,.1f,5,[](Launch &n,float f){n.weather.windProfile.gustRate=f;});
    numeric("Variation x",profile.variability,0,5,[](Launch &n,float f){n.weather.windProfile.variability=f;});
    numeric("Turbulence x",profile.turbulence,0,5,[](Launch &n,float f){n.weather.windProfile.turbulence=f;});
    numeric("Vertical x",profile.vertical,0,5,[](Launch &n,float f){n.weather.windProfile.vertical=f;});
}
if(a.windMode==WindField::Uniform)headingRow("Uniform ignores wind layers");
else{
    headingRow("WINDS ALOFT   /   AGL");
    for(int i=0;i<profile.count;i++){
        auto &layer=profile.layers[i];
        float lower=i?profile.layers[i-1].height:10.f;
        float upper=i+1<profile.count?profile.layers[i+1].height:20001.f;
        actionRow("Remove layer "+to_string(i+1),[change,i]{
            change([i](Launch &n){
                auto &p=n.weather.windProfile;
                for(int j=i;j+1<p.count;j++)p.layers[j]=p.layers[j+1];
                --p.count;
            });
        });
        numeric("Height",layer.height,min(layer.height,lower+1),max(layer.height,upper-1),
                [i](Launch &n,float f){n.weather.windProfile.layers[i].height=f;},length);
        numeric("Speed",layer.speed,0,200,[i](Launch &n,float f){n.weather.windProfile.layers[i].speed=f;},wind);
        numeric("From deg",layer.from,0,360,[i](Launch &n,float f){n.weather.windProfile.layers[i].from=f;});
    }
    if(profile.count<int(profile.layers.size()))
        actionRow("+ Add wind layer",[change]{
            change([](Launch &n){
                auto &p=n.weather.windProfile;
                auto layer=p.count?p.layers[p.count-1]:WindProfile::Layer{};
                if(p.count)layer.height=min(20000.f,layer.height+1000.f);
                if(p.count && layer.height<=p.layers[p.count-1].height)
                    throw runtime_error("Lower the top layer before adding another.");
                p.layers[p.count++]=layer;
            });
        });
}
