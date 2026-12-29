    vector<Camera> falconRoute;
    size_t steerpoint=0;
    void falconKeys(auto pressed){
        using namespace input;
        auto &c=rig->flcs;
        if(falconRoute.empty())falconRoute.push_back(origin);
        for(int i=0;i<2;i++){
            if(pressed(i?FalconRight:FalconLeft)){
                do c.page[i]=(c.page[i]+1)%4;while(c.page[i]==c.page[1-i]);
            }
            if(pressed(i?FalconRightBright:FalconLeftBright))c.brightness[i]=min(1.f,c.brightness[i]+.15f);
            if(pressed(i?FalconRightDim:FalconLeftDim))c.brightness[i]=max(0.f,c.brightness[i]-.15f);
        }
        if(pressed(FalconSwap))swap(c.page[0],c.page[1]);
        if(pressed(FalconRange))c.range=c.range>=80?5:c.range*2;
        if(pressed(FalconMark)&&falconRoute.size()<16){
            falconRoute.push_back(origin);
            steerpoint=falconRoute.size()-1;
        }
        if(pressed(FalconNext))steerpoint=(steerpoint+1)%falconRoute.size();
        if(pressed(FalconClear)){falconRoute.resize(1);steerpoint=0;}
    }
    void falconDisplays(GPU &gpu){
        if(falconRoute.empty())falconRoute.push_back(origin);
        if(!instruments)instruments=make_unique<InstrumentList>();
        auto &d=*instruments;d.begin();d.words[0]={0,0,0,1.5f};
        auto &c=rig->flcs;
        auto &b=vehicle.body;
        // Feed the selected HSD point to the collimated HUD even when HSD is hidden.
        auto waypoint=delta(origin,falconRoute.at(steerpoint));
        c.waypointBody=b.attitude.inverse().rotate(waypoint);
        c.waypointIndex=int(steerpoint);
        c.bearing=fmod(360+atan2(waypoint.x,waypoint.y)/rad,360.);
        auto forward=b.attitude.rotate(X);
        double hdg=atan2(forward.x,forward.y);
        auto num=[](double v){return to_string(int(round(v)));};
        for(int i=0;i<2;i++){
            d.panel=i;
            d.box(0,0,340,340,0x010604);
            float light=c.brightness[i];
            if(light<=0)continue;
            unsigned ink=(unsigned(115*light)<<16)|(unsigned(255*light)<<8)|unsigned(156*light);
            unsigned faint=ink&0xfefefe;faint=(faint>>1)&0x7f7f7f;
            auto text=[&](double x,double y,string label,int size=18){d.text(x,y,label,ink,size,1);};
            int page=c.page[i];
            text(170,19,page==0?"FLCS":page==1?"HSD":page==2?"TEST":"HUD",22);
            d.line(16,36,324,36,faint);
            if(page==0){
                int j=0;
                for(string name:{"LeftStabilator","RightStabilator","LeftAileron","RightAileron","Rudder"}){
                    auto it=find_if(rig->sections.begin(),rig->sections.end(),[&](auto &s){return s.name==name;});
                    if(it==rig->sections.end())continue;
                    double y=73+43*j;
                    const char *labels[]={"L STAB","R STAB","L AIL","R AIL","RUD"};
                    text(55,y,labels[j++]);
                    d.line(115,y,252,y,faint,2);d.line(183,y-8,183,y+8,faint,2);
                    double x=183+67*clamp(it->value/45.,-1.,1.);
                    d.box(x-3,y-10,6,20,ink);
                    text(292,y,num(it->value));
                }
                text(170,281,"DEFLECTION DEG",16);
            }else if(page==1){
                text(48,53,num(c.range)+" NM",16);
                text(277,53,"HDG "+num(fmod(360+hdg/rad,360.)),16);
                for(int r:{40,80,120})d.ring(170,174,r,faint,1.6);
                for(int j=0;j<12;j++){
                    double a=j*pi/6-hdg;
                    d.line(170+112*sin(a),174-112*cos(a),170+120*sin(a),174-120*cos(a),ink,2);
                }
                text(170-100*sin(hdg),174-100*cos(hdg),"N");
                double lastX=0,lastY=0;
                bool visible=false;
                for(size_t k=0;k<falconRoute.size();k++){
                    auto mark=delta(origin,falconRoute[k]);
                    double scale=120./(1852*c.range);
                    double east=scale*(mark.x*cos(hdg)-mark.y*sin(hdg));
                    double north=scale*(mark.y*cos(hdg)+mark.x*sin(hdg));
                    bool inside=hypot(east,north)<119;
                    if(inside){
                        if(visible && hypot(east-lastX,north-lastY)>1)
                            d.line(170+lastX,174-lastY,170+east,174-north,faint);
                        d.ring(170+east,174-north,k==steerpoint?6:3,ink,1.5);
                    }
                    visible=inside;lastX=east;lastY=north;
                }
                auto v=delta(origin,falconRoute[steerpoint]);
                double dist=hypot(v.x,v.y)/1852,az=atan2(v.x,v.y)-hdg;
                double r=min(119.,120*dist/c.range),x=170+r*sin(az),y=174-r*cos(az);
                if(r>8){d.line(170,174,x,y,ink,1.5);d.ring(x,y,5,ink,2);}
                d.line(170,161,170,187,ink,3);d.line(157,174,183,174,ink,3);
                d.line(164,184,176,184,ink,2);
                text(170,286,(steerpoint?"STPT "+to_string(steerpoint):string("HOME"))+" "+num(dist)+" NM",16);
            }else if(page==3){
                V up=b.attitude.inverse().rotate(Z);
                double bank=atan2(-up.y,up.z),pitch=asin(clamp(up.x,-1.,1.))/rad;
                text(170,56,"HDG "+num(fmod(360+hdg/rad,360.)));
                text(52,86,num((b.velocity-environment().wind).length()*1.94384)+" KT",16);
                text(278,86,num(origin.alt/.3048)+" FT",16);
                for(int j=-9;j<=9;j++){
                    double h=(pitch-j*10)*3;
                    if(abs(h)>78)continue;
                    double x=170-h*sin(bank),y=174+h*cos(bank),w=j?32:78;
                    d.line(x-w*cos(bank),y-w*sin(bank),x+w*cos(bank),y+w*sin(bank),ink,2);
                    if(j)text(x+47*cos(bank),y+47*sin(bank),num(j*10),15);
                }
                d.line(145,174,163,174,ink,3);d.line(177,174,195,174,ink,3);
                d.ring(170,174,5,ink,2);
                text(170,275,num(b.velocity.z*196.85)+" FPM");

            }else{
                text(170,80,c.active?"FLCS   ON":"FLCS   DIRECT");
                text(170,127,rig->optic.style?"HUD   CONFIGURED":"HUD   OFF");
                text(170,174,"RPM   "+num(rig->engines.at(0).rpm));
                text(170,221,"FUEL   "+num(vehicle.fuel/.45359237)+" LB");
                text(170,268,"G   "+num(10*rig->gLoad)+" / 10");
            }
            d.line(16,300,324,300,faint);
            text(52,320,"SWAP");text(170,320,"NEXT");text(286,320,page==1?"RNG":"");
        }
        d.finish();gpu.bridgeScreen=d.words;
    }
