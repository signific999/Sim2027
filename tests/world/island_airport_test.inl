// Check each runway in the shared Hawaii session, including seam crossings.
int runwayCount=0;
for(auto &site:airfield::catalog().sites){
    if(!site.id.starts_with("PH"))continue;
    string key=site.id;
    transform(key.begin(),key.end(),key.begin(),[](char c){return char(tolower(c));});
    camera.enter(placeIndex(key),world,22);
    world.streamPavement(gpu,camera.lon,camera.lat,true);
    if(!site.paved(camera.lon,camera.lat))throw runtime_error("Invalid start "+key);
    gpu.render(target.Get(),camera.frame(world,1.6f,0));
    dump(gpu,target,"build/start-"+key+".rgba");
    double peak=0;
    for(auto &strip:site.strips){
        ++runwayCount;
        double prev=0;
        for(int j=0;j<=int(strip.length()*2);j++){
            auto [x,y]=strip.point(0,j*.5);
            auto h=world.ground(x,y);
            if(h<=0 || !isfinite(h) || !airfield::catalog().paved(x,y))
                throw runtime_error("Invalid runway surface "+site.id+strip.name+" at "+to_string(j*.5)+" m, height "+to_string(h));
            if(j)peak=max(peak,abs(h-prev)*2);
            prev=h;
        }
        for(int end=0;end<2;end++){
            auto [x,y]=strip.point(0,end?strip.length()+95:-95);
            camera.lon=x;camera.lat=y;
            camera.alt=(end?strip.ends.x:strip.heights.x)+51;
            camera.pitch=-15*rad;
            camera.yaw=atan2(strip.axis.z,strip.axis.w)+end*180*rad;
            auto slash=strip.name.find('/');
            string label=end?strip.name.substr(slash+1):strip.name.substr(0,slash);
            gpu.render(target.Get(),camera.frame(world,1.6f,0));
            dump(gpu,target,"build/"+site.id+"-"+label+".rgba");
            if(end==0){
                auto [u,v]=strip.point(0,-660);
                camera.lon=u;camera.lat=v;camera.pitch=-4*rad;camera.hour=10;
                camera.alt=strip.heights.x+55;
                auto f=camera.frame(world,1.6f,0);
                gpu.render(target.Get(),f);
                dump(gpu,target,"build/night-"+site.id+"-"+label+".rgba");
                if((site.id=="PHNL" && label=="08R") || (site.id=="PHOG" && label=="02")){
                    vector<double> times;
                    for(int j=0;j<40;j++){
                        double ms=gpu.render(target.Get(),f);
                        if(j>8)times.push_back(ms);
                    }
                    sort(times.begin(),times.end());
                    cout<<site.id<<" night approach 1440x900 GPU median "<<times[15]<<" ms"<<endl;
                }
                camera.hour=22;
            }
        }
    }
    cout<<site.id<<" maximum centreline gradient "<<peak*100<<"%"<<endl;
    if(peak>.035)throw runtime_error("Discontinuous runway "+site.id);
}
if(runwayCount!=14)throw runtime_error("Incomplete Hawaii airport pack");
