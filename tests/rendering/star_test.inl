if(mode=="--star-test"){
    GPU::StarBudget control;
    for(int i=0;i<600;i++)control.update(2,8.33,1./60);
    if(control.limit<10.79)throw runtime_error("Star ramp up");
    control.limit=8.3f;control.average=.58;
    for(int i=0;i<240;i++)control.update(4.9,8.33,1./60);
    if(control.limit!=8.3f)throw runtime_error("Star budget oscillation");
    for(int i=0;i<360;i++)control.update(10,11.11,1./90);
    if(control.limit>6.61)throw runtime_error("Star ramp down");
    auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1440,900,1,1,gpu.format,{1,0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                        D3D12_RESOURCE_STATE_COMMON);
    camera.alt=1100000;
    auto sys=SpaceFlight::systemAt(camera,0);
    auto aim=[&](double ra,double dec){
        double a=ra*15*rad,b=dec*rad;
        auto s=sys.axes[0].local({cos(a)*cos(b),sin(a)*cos(b),sin(b)});
        camera.lon=atan2(s.y,s.x)/rad;camera.lat=asin(s.z)/rad;
        camera.pitch=90*rad;camera.yaw=0;
    };
    aim(6.752481,-16.716116);
    auto f=camera.frame(world,1.6f,0);
    int last=0;
    for(float limit:{-5.f,6.6f,8.7f,10.8f}){
        gpu.stars.limit=limit;
        vector<double> times;
        for(int j=0;j<65;j++){
            double ms=gpu.render(target.Get(),f);
            if(j>=14)times.push_back(ms);
        }
        sort(times.begin(),times.end());
        string name="build/stars-"+to_string(int(round(limit*10)))+".rgba";
        dump(gpu,target,name);
        auto pixels=readFile(name);
        int lit=0,peak=0;
        for(int y=0;y<900;y++)for(int x=0;x<1440;x++){
            int v=uint8_t(pixels[(1440*y+x)*4+2]);
            lit+=v>6;
            if(abs(y-450)<4 && abs(x-720)<4)peak=max(peak,v);
        }
        cout<<"Limit "<<limit<<" stars "<<gpu.stars.count(limit)<<" lit "<<lit<<" Sirius "<<peak<<" median GPU ms "<<times[25]<<endl;
        if(limit>0){
            auto flux=[&](int x,int y,int channel){
                int sum=0;
                for(int j=y-4;j<y+4;j++)for(int i=x-4;i<x+4;i++)
                    sum+=uint8_t(pixels[4*(1440*j+i)+channel]);
                return sum;
            };
            if(flux(418,550,2)<flux(418,550,0)*1.15 || flux(545,778,0)<flux(545,778,2)*1.5)
                throw runtime_error("Rigel or Betelgeuse color");
        }
        if(limit>0 && (peak<200 || lit<=last))throw runtime_error("Star field detail");
        last=lit;
    }
    // Mintaka (magnitude 2.25) should rise continuously through the fade.
    int before=-1;
    for(float limit:{2.25f,2.55f,2.85f,3.15f,3.45f}){
        gpu.stars.limit=limit;
        gpu.render(target.Get(),f);
        dump(gpu,target,"build/star-fade.rgba");
        auto pixels=readFile("build/star-fade.rgba");
        int flux=0;
        for(int y=660;y<668;y++)for(int x=466;x<474;x++)
            flux+=uint8_t(pixels[4*(1440*y+x)+2]);
        if(flux<=before)throw runtime_error("Star fade discontinuity");
        before=flux;
    }
    return 0;
}
