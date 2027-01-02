{
    SkyWeather w;
    auto &d=w.dynamic;
    d.enabled=d.autoSurface=true;
    d.count=3;
    d.keys[0]={0,14,.9f,6,.9f,10,350,5};
    d.keys[1]={1,14,.7f,0,.6f,14,10,15};
    d.keys[2]={4,14,.4f,0,.2f,5,80,80};
    d.drying=1;
    w.validate();
    auto low=[&](double hour){return w.sample(0,0,1200,hour,hour);};
    auto rain=low(.5),wet=low(1),dry=low(5),peak=w.sample(0,0,2800,1,1);
    if(rain.from!=0 || rain.speed!=12 || rain.precipitation!=3 || rain.visibility!=10 ||
        wet.precipitation!=0 || wet.wet<.9 || wet.water<.5 || dry.wet!=0 ||
        wet.snow!=0 || peak.snow<.99 || peak.wet!=0 || low(1).water!=wet.water)
        throw runtime_error("Weather interpolation, snowline, accumulation, seek or drying failed");
    auto copy=w;
    float cover=.5f;
    copy.resolveFrame(wet,1,cover);
    auto contact=copy.ground.roadContact(0,0,1200,1,0,0);
    if(contact.water!=wet.water || contact.wetness!=wet.wet)
        throw runtime_error("Automatic surface and wheel mismatch");
    d.keys[2].temperature=-10;d.drying=24;
    if(low(4).ice<.95 || low(4).water>0)throw runtime_error("Missing pavement refreeze");
    d.keys[2].temperature=28;
    auto thaw=w.sample(0,0,2300,4,4);
    if(thaw.snow>.1 || thaw.wet<=0)throw runtime_error("Missing meltwater");
    d.count=0;d.precipitation=5;d.radius=30;d.fade=5;d.lat=0;d.lon=179.9f;d.east=20;
    auto crossing=w.sample(-179.45,0,0,1,1);
    if(crossing.precipitation!=5 || crossing.wet<=0 || w.sample(175,0,0,1,1).wet!=0 ||
        w.sample(179.9,0,0,1,1).wet<=0 || w.sample(179.9,0,0,1,1).precipitation!=0)
        throw runtime_error("Moving storm, historic swath or dateline error");
    d.autoFog=true;w.humidity=1;w.windKts=1;
    if(low(0).visibility>1 || low(12).visibility<100)throw runtime_error("Fog sunrise recovery");
    w.windKts=20;
    if(low(0).visibility<100)throw runtime_error("Wind failed to disperse fog");
    auto fixture=filesystem::absolute("build/weather-check/dynamic.xml");
    for(bool invalid:{false,true}){
        ofstream(fixture)<<"<scenario entry=\"runway\"><dynamicWeather autoSurface=\"1\" gustKts=\"20\">"
            "<windLayer height=\"800\" speed=\"24\"/><key hour=\"0\"/><key hour=\""<<(invalid?0:1)
            <<"\" precipitation=\"5\"/></dynamicWeather></scenario>";
        bool failed=false;
        Launch launch;
        try{launch.selectScenario(fixture.string());launch.scenarioClouds();}
        catch(const runtime_error &){failed=true;}
        if(failed!=invalid || (!invalid && (launch.weather.dynamic.at(.5).precipitation!=2.5 ||
            launch.weather.windProfile.layers[0].speed!=24)))throw runtime_error("Weather scenario validation");
    }
    cout<<"Dynamic weather, seeks, thaw, refreeze, moving storm and fog passed"<<endl;
}
