auto &t=a.thermal;
auto &d=a.dynamic;
bool keyed=d.enabled && d.count;
auto setting=[&](string title,float Thermal::*field,float low,float high,Measure unit={}){
    numeric(title,t.*field,low,high,[field](Launch &n,float f){n.weather.thermal.*field=f;},unit);
};
if(weatherPage==11){
    cycle("Temperature",t.mode,{"Legacy","Manual","Natural"},[](Launch &n,int i){n.weather.thermal.mode=i;});
    actionRow(string("Map   /   ")+temperatureMapNames[temperatureMap],[]{
        temperatureMap=(temperatureMap+1)%int(size(temperatureMapNames));
        temperatureReadings.refreshAt=0;
    },temperatureMap!=0);
    if(!t.mode){
        headingRow("Legacy uses Dynamic or standard air");
        actionRow("Use natural climate",[change]{change([](Launch &n){n.weather.thermal.mode=2;});});
        actionRow("Use manual temperatures",[change]{change([](Launch &n){n.weather.thermal.mode=1;});});
    }else{
        pairRow("Local readings",[]{weatherTab(9);},"Moving area",[]{weatherTab(12);});
        if(keyed)actionRow(t.mode==2?"Climate bias from Keys":"Sea level from Keys",[]{weatherTab(8);});
        else if(t.mode==2)
            numeric("Climate bias C",d.temperature-15,-75,45,[](Launch &n,float f){n.weather.dynamic.temperature=f+15;});
        else numeric("Sea level C",d.temperature,-60,60,[](Launch &n,float f){n.weather.dynamic.temperature=f;});
        setting("Adjustment C",&Thermal::adjustment,-40,40);
        numeric("Lapse C/km",d.lapse,1,12,[](Launch &n,float f){n.weather.dynamic.lapse=f;});
        toggle("Day / night",t.daily,[](Launch &n,bool b){n.weather.thermal.daily=b;});
        if(t.daily && t.mode==1)setting("Daily range C",&Thermal::range,0,60);
        cycle("Inversion",t.inversion,{"Off","Automatic","Fixed"},[](Launch &n,int i){n.weather.thermal.inversion=i;});
        if(t.inversion){
            setting("Cooling C",&Thermal::strength,0,35);
            setting("Top MSL",&Thermal::ceiling,-500,10000,length);
        }
        toggle("Surface temperatures",t.surfaces,[](Launch &n,bool b){n.weather.thermal.surfaces=b;});
        if(t.surfaces)toggle("Solar heating",t.solar,[](Launch &n,bool b){n.weather.thermal.solar=b;});
        if(!d.enabled || !d.autoSurface)
            actionRow("Accumulation off   /   Dynamic",[]{weatherTab(7);});
        if(t.mode==2 && v.c.planet==Body::Earth)
            headingRow(temperatureAtlas.sample(v.c.lon,v.c.lat,v.c.hour).valid?
                       "Camera   /   climate atlas":"Camera   /   latitude estimate");
    }
}else{
    actionRow("< Temperature   /   Moving area",[]{weatherTab(11);});
    headingRow("WARM +   /   COLD -");
    setting("Change C",&Thermal::anomaly,-50,50);
    placeRegion("Draw temperature area",WeatherBrush::Anomaly);
    actionRow("Center on camera",[change]{
        change([](Launch &n){
            auto &zone=n.weather.thermal;
            zone.lon=float(v.c.lon);zone.lat=float(v.c.lat);
            if(!zone.radius)zone.radius=100;
        });
    });
    actionRow("Copy precipitation track",[change]{
        change([](Launch &n){
            auto &t=n.weather.thermal;
            auto &d=n.weather.dynamic;
            t.lon=d.lon;t.lat=d.lat;t.radius=d.radius;t.fade=d.fade;
            t.east=d.east;t.north=d.north;t.start=0;
        });
    });
    setting("Start h",&Thermal::start,0,720);
    setting("Duration h",&Thermal::duration,0,720);
    if(t.duration==0)headingRow("Duration 0 has no end");
    setting("Latitude",&Thermal::lat,-90,90);
    setting("Longitude",&Thermal::lon,-180,180);
    setting("Radius",&Thermal::radius,0,5000,distance);
    if(t.radius){
        setting("Fade",&Thermal::fade,.1f,5000,distance);
        setting("East",&Thermal::east,-100,100,speed);
        setting("North",&Thermal::north,-100,100,speed);
    }else headingRow("Radius 0 covers Earth");
}
