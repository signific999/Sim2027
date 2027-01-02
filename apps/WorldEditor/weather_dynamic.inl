auto &d=a.dynamic;
double elapsed=max(0.,v.c.hour-v.c.startHour);
if(weatherPage==7){
    actionRow("Presets   /   Save, load",[]{weatherTab(10);});
    toggle("Dynamic weather",d.enabled,[](Launch &n,bool b){n.weather.dynamic.enabled=b;});
    if(!d.enabled)headingRow("Enable to run keys and automation");
    if(d.enabled && d.count)actionRow("Edit conditions in Keys",[]{weatherTab(8);});
    else{
        if(a.thermal.mode==2)
            numeric("Climate bias C",d.temperature-15,-75,45,[](Launch &n,float f){n.weather.dynamic.temperature=f+15;});
        else numeric("Sea level C",d.temperature,-60,60,[](Launch &n,float f){n.weather.dynamic.temperature=f;});
        toggle("Fixed humidity",a.humidity>=0,[](Launch &n,bool b){n.weather.humidity=b?.7f:-1.f;});
        if(a.humidity>=0)
            numeric("RH %",a.humidity,0,1,[](Launch &n,float f){n.weather.humidity=f;},{"",100.});
        numeric("Precip mm/h",d.precipitation,0,100,[](Launch &n,float f){n.weather.dynamic.precipitation=f;});
    }
    numeric("Lapse C/km",d.lapse,1,12,[](Launch &n,float f){n.weather.dynamic.lapse=f;});
    toggle("Automatic fog",d.autoFog,[](Launch &n,bool b){n.weather.dynamic.autoFog=b;});
    toggle("Automatic surfaces",d.autoSurface,[](Launch &n,bool b){n.weather.dynamic.autoSurface=b;});
    if(d.autoSurface)
        numeric("Drying h",d.drying,.1f,48,[](Launch &n,float f){n.weather.dynamic.drying=f;});
    headingRow("PRECIPITATION   /   START AREA");
    placeRegion("Draw precipitation area",WeatherBrush::Storm);
    actionRow("Center on camera",[change]{
        change([](Launch &n){
            auto &cell=n.weather.dynamic;
            cell.lon=float(v.c.lon);cell.lat=float(v.c.lat);
            if(cell.radius==0)cell.radius=35;
        });
    });
    numeric("Latitude",d.lat,-90,90,[](Launch &n,float f){n.weather.dynamic.lat=f;});
    numeric("Longitude",d.lon,-180,180,[](Launch &n,float f){n.weather.dynamic.lon=f;});
    numeric("Radius",d.radius,0,2000,[](Launch &n,float f){n.weather.dynamic.radius=f;},distance);
    if(d.radius>0){
        numeric("Fade",d.fade,.1f,2000,[](Launch &n,float f){n.weather.dynamic.fade=f;},distance);
        numeric("East",d.east,-100,100,[](Launch &n,float f){n.weather.dynamic.east=f;},speed);
        numeric("North",d.north,-100,100,[](Launch &n,float f){n.weather.dynamic.north=f;},speed);
    }else headingRow("Radius 0 covers Earth");
}else if(weatherPage==8){
    using K=DynamicWeather::Key;
    headingRow("HOURS FROM START   /   "+shortNum(elapsed));
    actionRow("Start sequence now",[]{
        if(live::tape.active())throw runtime_error("Exit playback to set the weather start.");
        live::clockSync=false;
        rate=0;
        v.c.startHour=v.c.hour;
    });
    if(!d.enabled && d.count)actionRow("Enable key playback",[change]{
        change([](Launch &n){n.weather.dynamic.enabled=true;});
    });
    if(d.count){
        double last=max(1.,double(d.keys[d.count-1].hour));
        if(visibleRow()){
            rangeField(x,y,w,"Preview h",elapsed,0,last,[](string s){
                previewWeatherHour(SkyWeather::number(s,0,720));
            },true);
            y+=35;
        }
    }
    if(d.count<int(d.keys.size())){
        actionRow(d.count?"+ Append weather key":"+ Create first weather key",[change]{
            change([](Launch &n){
                auto &w=n.weather;
                auto &cell=w.dynamic;
                K key;
                if(cell.count){
                    key=cell.keys[cell.count-1];
                    if(key.hour>=720)throw runtime_error("Move the last key earlier than 720 hours.");
                    key.hour=min(720.f,key.hour+1);
                }else{
                    key.temperature=cell.temperature;
                    key.humidity=w.humidity>=0?w.humidity:.7f;
                    key.precipitation=cell.precipitation;
                    key.cover=n.cloudCover;
                    key.speed=max(0.f,w.windKts);
                    key.from=w.windFrom;
                    key.visibility=w.airPreset?w.visibilityKm:250.f;
                }
                cell.enabled=true;
                cell.keys[cell.count++]=key;
            });
            weatherKey=environment.weather.dynamic.count-1;
        });
    }
    if(d.count){
        weatherKey=clamp(weatherKey,0,d.count-1);
        int i=weatherKey;
        auto &key=d.keys[i];
        pairRow("< Previous",[i,count=d.count]{weatherKey=(i+count-1)%count;},
                "Next >",[i,count=d.count]{weatherKey=(i+1)%count;});
        actionRow("Go to key "+to_string(i+1)+" of "+to_string(d.count)+"   /   "+shortNum(key.hour)+" h",
                  [t=key.hour]{previewWeatherHour(t);},abs(elapsed-key.hour)<.0001);
        auto keyField=[&](string name,float K::*member,float low,float high,Measure unit={}){
            numeric(name,key.*member,low,high,[i,member](Launch &n,float f){
                n.weather.dynamic.keys[i].*member=f;
            },unit);
        };
        keyField("Hour",&K::hour,i?min(key.hour,d.keys[i-1].hour+.001f):0,
                 i+1<d.count?max(key.hour,d.keys[i+1].hour-.001f):720);
        if(a.thermal.mode==2)
            numeric("Climate bias C",key.temperature-15,-75,45,[i](Launch &n,float f){n.weather.dynamic.keys[i].temperature=f+15;});
        else keyField("Sea level C",&K::temperature,-60,60);
        keyField("RH %",&K::humidity,0,1,{"",100.});
        keyField("Precip mm/h",&K::precipitation,0,100);
        keyField("Cover %",&K::cover,0,1,{"",100.});
        keyField("Wind",&K::speed,0,200,wind);
        keyField("From deg",&K::from,0,360);
        keyField("Sight",&K::visibility,.1f,250,distance);
        actionRow("Remove selected key",[change,i]{
            change([i](Launch &n){
                auto &cell=n.weather.dynamic;
                for(int j=i;j+1<cell.count;++j)cell.keys[j]=cell.keys[j+1];
                --cell.count;
            });
            scroll[2]=0;
        });
    }else{
        headingRow("Up to 8 keys   /   720 hours");
        headingRow("Use the time ruler to preview");
    }
}else if(weatherPage==9){
    if(v.c.planet!=Body::Earth)headingRow("Select Earth to inspect weather");
    else{
        double lon=hover?longitude(*hover):v.c.lon,lat=hover?latitude(*hover):v.c.lat;
        double msl=hover?hover->length()-v.radius():world->surfaceAt(lon,lat,v.c.alt);
        WeatherProbe probe(*world,lon,lat,v.c.alt);
        auto s=groundConditions(inspectionWeather(),lon,lat,msl,probe.material);
        auto &climate=s.climate;
        auto row=[&](string name,string value){
            if(!visibleRow())return;
            label(x,y,w*45/100,30,name,muted);
            label(x+w*45/100,y,w*55/100,30,value,ink);
            y+=35;
        };
        auto fmt=[](double f,Measure u,int digits=0){return shortNum(f*u.factor,digits)+u.suffix;};
        auto percent=[](double f){return shortNum(100*f,0)+"%";};
        headingRow(hover?"CURSOR   /   GROUND":"GROUND BELOW CAMERA");
        row("Lat / lon",shortNum(lat,3)+", "+shortNum(lon,3));
        row("Elevation",fmt(msl,length));
        row("Elapsed",shortNum(elapsed)+" h");
        auto temp=[&](string name,double celsius){row(name,shortNum(celsius,1)+" C");};
        temp("Air temp",s.temperature);
        temp("Dew point",climate.dewPoint);
        row("Freezing",fmt(climate.freezing,length));
        if(a.thermal.mode)row("Falling snow",fmt(climate.snowLevel,length));
        row("Humidity",percent(s.humidity));
        row("Precipitation",shortNum(s.precipitation,1)+" mm/h");
        row("Layer sight",fmt(s.visibility,distance,1));
        row("Cloud target",a.mode==2 && !(d.enabled && d.count)?"Natural":percent(s.cover));
        row("Wind at 10 m",s.speed>0?shortNum(s.from,0)+" / "+fmt(s.speed,wind,1):"Calm");
        if((d.enabled && d.autoSurface) || a.ground.mode)row("Snowline",fmt(s.snowline,length));
        if(probe.material){
            auto contact=a.ground.pavementContact(probe.airport,probe.runway,
                {s.wet,s.snow*(1-a.ground.cleared*DynamicWeather::smooth(probe.inset/.6)),s.ice,s.water});
            s.wet=contact.wetness;s.snow=contact.snowCover;s.ice=contact.ice;s.water=contact.water;
        }
        headingRow(probe.label);
        row("Wetness",percent(s.wet));
        row("Water",shortNum(s.water,1)+" mm");
        row("Snow / ice",percent(s.snow)+" / "+percent(s.ice));
        if(d.enabled && d.radius>0)row("Cell center",shortNum(s.lat,3)+", "+shortNum(s.lon,3));
        if(a.thermal.mode){
            if(a.thermal.mode==2)headingRow(climate.atlas?"CLIMATE ATLAS":"LATITUDE ESTIMATE");
            if(a.thermal.anomaly){
                temp("Area change",climate.anomaly);
                if(a.thermal.radius)row("Area center",shortNum(climate.lat,2)+", "+shortNum(climate.lon,2));
            }
            if(a.thermal.inversion)temp("Pool cooling",climate.inversion);
            if(a.thermal.surfaces){
                headingRow("MATERIALS AT THIS LOCATION");
                if(a.thermal.solar)row("Sun exposure",percent(climate.solar));
                temp("Asphalt",climate.asphalt);
                temp("Concrete",climate.concrete);
                temp("Bridge",climate.bridge);
                temp("Runway",climate.runway);
                temp("Soil",climate.soil);
                temp("Snow",climate.snow);
                temp("Water",climate.water);
            }
        }
        actionRow("Temperature controls",[]{weatherTab(11);});
    }
}else{
    actionRow("< Dynamic weather",[]{weatherTab(7);});
    pairRow("Load preset",[]{weatherPresetFile(frame,false);},"Save preset",[]{weatherPresetFile(frame,true);});
    headingRow("ENVIRONMENT PRESETS");
    for(int i=0;i<int(size(weatherPresetNames));i++)
        actionRow(weatherPresetNames[i],[change,i]{
            change([i](Launch &n){applyWeatherPreset(n,i);});
            weatherKey=0;
            previewClouds=previewFog=true;
            weatherTab(7);
        });
}
