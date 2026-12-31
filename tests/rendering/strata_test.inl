// Matched views for checking subpixel texture breakup, stereo and altitude handoffs.
if(mode=="--strata-test"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1280,800,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    string root="build/strata/";
    filesystem::create_directories(root);
    for(string id:{"coprim","coprille","huygens","caloris","pele","europaice","enceladusjets","grooves","basins","mimasice","tethysice","dioneice","rheaice"}){
        const auto &p=places[placeIndex(id)];
        World w(p.body);w.init(g,p.lon,p.lat,true);g.beginObjects();
        Camera c;c.planet=p.body;c.lon=p.lon;c.lat=p.lat;c.yaw=0;
        double r=bodyRadius(p.body),ground=w.ground(p.lon,p.lat);
        auto capture=[&](int metres,int angle,int heading=0){
            c.alt=ground+(metres?metres:1.8);c.yaw=heading*rad;
            c.pitch=-.21-acos(r/(r+c.alt-ground));
            w.stream(g,c.lon,c.lat,c.alt);
            auto frame=c.frame(w,1.6f,0);
            float el=float(angle*rad);
            frame.sun={.6f*cosf(el),sinf(el),.8f*cosf(el),0};
            string key=id+"_"+to_string(metres)+"_"+to_string(angle)+"_"+to_string(heading);
            vector<double> ms;
            for(int i=0;i<12;i++){
                double t=g.render(target.Get(),frame);
                if(i>=3)ms.push_back(t);
            }
            sort(ms.begin(),ms.end());
            dump(g,target,root+key+".rgba");
            if(angle==10 && heading==0){
                for(float offset:{-.032f,.032f}){
                    XrView eye{XR_TYPE_VIEW};eye.pose.orientation.w=1;eye.pose.position.x=offset;
                    eye.fov={-.78f,.78f,.555f,-.555f};
                    auto f=XR::eyeFrame(frame,eye);
                    g.render(target.Get(),f);
                    dump(g,target,root+key+(offset<0?"_L":"_R")+".rgba");
                }
            }
            cout<<key<<" "<<ms[4]<<" "<<ms[8]<<endl;
        };
        if(p.body==Body::Titan){
            for(int h:{100,1000,2990,3010,5000,8000,10000,15000,20000,25000,29990,30010,35000,40000,50000,60000,72000,90000,120000})
                for(int a:{10,60,-25})capture(h,a);
        }else{
            for(int h:{0,10,100,1000})for(int a:{10,60})capture(h,a);
            if(p.body==Body::Moon){
                for(int h:{25,50,75,125,150,200,500,2000})capture(h,10);
                for(int az:{90,180,270})capture(100,10,az);
            }
        }
    }
    return 0;
}
