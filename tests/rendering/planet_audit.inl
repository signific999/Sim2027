if(mode=="--planet-audit"){
    GPU g;g.init();g.pipeline();g.autoExposure=false;
    auto target=g.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,960,600,1,1,g.format,{1,0},
        D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
    string root="build/audit";
    filesystem::create_directories(root);
    for(Body body:{Body::Mimas,Body::Tethys}){
        roaming::Source source(body);
        bool mimas=body==Body::Mimas;
        double lon=mimas?-111.76:-128.89,lat=mimas?-1.38:32.82;
        double arc=(mimas?69500.:222500.)/bodyRadius(body)/rad;
        double rim=source.height(lon,lat+arc,true);
        double floor=source.height(lon,lat+.42*arc,true);
        if(rim-floor<1500 || abs(rim-source.height(lon+360,lat+arc,true))>.01)
            throw runtime_error("Impact basin profile or longitude seam");
    }
    for(string id:{"caloris","venera13","huygens","coprim","jezmesa","pele","europaice","enceladusjets",
                   "grooves","basins","mimasice","tethysice","dioneice","rheaice","orbitjupiter","orbitsaturn","orbituranus","orbitneptune"}){

        auto &p=places[placeIndex(id)];
        World w(p.body);bool solid=localWorld(p.body)||!outerWorld(p.body);
        w.init(g,p.lon,p.lat,solid);g.beginObjects();
        Camera c;c.planet=p.body;c.lon=p.lon;c.lat=p.lat;c.yaw=0;
        double r=bodyRadius(p.body);
        double ground=solid?w.ground(c.lon,c.lat):0;
        int index=0;
        for(double h:{4*r,r,min(.55*r,200000.),100000.,30000.,10000.,1000.,100.,1.8}){
            if(!solid&&index>1)break;
            c.alt=h+ground;
            c.pitch=h>=r? -1.57:-min(1.52,.21+acos(r/(r+h)));
            if(!solid){
                c.pitch=0;
                c.lat=index==0?0:18;
            }
            w.stream(g,c.lon,c.lat,c.alt);
            for(int angle:{10,60,-25}){
                auto f=c.frame(w,1.6f,0);
                float el=float(angle*rad);
                f.sun={.6f*cosf(el),sinf(el),.8f*cosf(el),0};
                if(!solid){
                    f.sun={cosf(el),0,-sinf(el),0};
                    if(p.body==Body::Uranus || p.body==Body::Neptune)f.solar[2].w=float(90*rad-el);
                }
                vector<double> ms;
                for(int j=0;j<7;j++){
                    double t=g.render(target.Get(),f);
                    if(j>=2)ms.push_back(t);
                }
                sort(ms.begin(),ms.end());
                string key=id+"_"+to_string(index)+"_"+to_string(angle);
                dump(g,target,root+"/"+key+".rgba");
                double pairMs=0;
                if(angle==10){
                    for(float offset:{-.032f,.032f}){
                        XrView eye{XR_TYPE_VIEW};
                        eye.pose.orientation.w=1;
                        eye.pose.position.x=offset;
                        eye.fov={-.86f,.86f,.664f,-.664f};
                        Frame stereo=XR::eyeFrame(f,eye);
                        g.render(target.Get(),stereo);
                        pairMs+=g.render(target.Get(),stereo);
                        dump(g,target,root+"/"+key+(offset<0?"_L.rgba":"_R.rgba"));
                    }
                }
                cout<<key<<" "<<h<<" "<<ms[2]<<" "<<pairMs<<endl;
            }
            index++;
        }
    }
    return 0;
}
