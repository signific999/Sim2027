// North-up terrain display. Rasterize once for both eyes, with a world-space
// quad so the display has consistent depth and follows the cab in VR.
struct Expedition {
    bool visible=false,started=false;
    int zoom=1,target=0;
    Camera home{},mark{},last{};
    bool marked=false;
    vector<Camera> path;
    vector<unsigned> pixels;
    double refresh=0,distance=0,used=0,startEnergy=-1,hold=0,noticeTime=0,elapsed=0;
    string notice;
    int mast=0;
    array<bool,7> held{};
    void update(World &w,Session* s,const Camera &walker,double dt,bool vr){
        if(w.body==Body::Earth || (s && !s->explorer()))return;
        const auto &at=s?s->origin:walker;
        if(!started){home=last=at;path.push_back(at);started=true;}
        elapsed+=dt;
        double step=delta(last,at).length();
        if(step>1.5){
            if(step<100)distance+=step;
            path.push_back(at);last=at;
            if(path.size()>4096)path.erase(path.begin(),path.begin()+512);
        }
        if(s){
            if(startEnergy<0)startEnergy=s->rig->car.energy;
            used=startEnergy-s->rig->car.energy;
        }
        refresh-=dt;noticeTime-=dt;
        auto say=[&](string text){notice=text;noticeTime=3;refresh=0;visible=true;};
        auto down=[&](int key){return input::focused && (GetAsyncKeyState(VK_CONTROL)&0x8000) &&
                                                    (GetAsyncKeyState(key)&0x8000);};
        auto press=[&](int i,char key,int xr=-1){
            bool state=down(key)||(vr && xr>=0 && input::xrValues[xr]>.6);
            bool edge=state&&!held[i];held[i]=state;
            if(edge)refresh=0;
            return edge;
        };
        if(!s || !s->model.options.mast)mast=0;
        else if(press(6,'I'))mast=(mast+1)%3;
        if(press(0,'M',9))visible=!visible;
        if(press(1,'J',visible?8:-1)){zoom=(zoom+1)%3;visible=true;}
        if(press(2,'B')){mark=at;marked=true;target=2;say("WAYPOINT SAVED");}
        if(press(3,'N',visible?10:-1)){target=(target+1)%(marked?3:2);visible=true;}
        if(press(4,'K',visible?11:-1)&&s){
            if(s->vehicle.body.velocity.length()>.6)say("STOP TO SELECT DRIVE");
            else {s->trailMode=(s->trailMode+1)%3;say("DRIVE MODE SET");}
        }
        if(s && (down('U') || (vr && input::xrValues[6]>.9 && input::xrValues[7]>.9))){
            if(hold==0)say("HOLD 2 SEC TO RECOVER");
            hold+=dt;
            if(hold>=2 && !held[5]){
                held[5]=true;
                say(s->rightVehicle(w)?"UPRIGHT / PARKED":"RECOVERY UNAVAILABLE");
            }
        }else {hold=0;held[5]=false;}
    }
    void draw(GPU &gpu,World &w,const Camera &camera,Session *s,bool vr){
        if(!visible || !started || w.body==Body::Earth || (s&&!s->explorer()))return;
        const auto &at=s?s->origin:camera;
        if(refresh<=0 || pixels.empty()){
            refresh=.2;
            raster(w,at,s);
        }
        gpu.surveyScreen=pixels;
        V f{sin(camera.yaw)*cos(camera.pitch),cos(camera.yaw)*cos(camera.pitch),sin(camera.pitch)};
        V right{cos(camera.yaw),-sin(camera.yaw),0},up=right.cross(f);
        if(camera.mounted){
            auto q=vr && s?s->vehicle.body.attitude:camera.mount;
            f=q.rotate(X);right=q.rotate(Y)*-1;up=q.rotate(Z);
        }else if(vr){
            f={sin(camera.yaw),cos(camera.yaw),0};up=Z;
        }
        auto pack=[](V a,float v=0){return XMFLOAT4(float(a.x),float(a.z),float(a.y),v);};
        double reach=camera.mounted?.48:.84;
        double width=(vr?.41:.39)*reach/(vr?1.:camera.viewZoom);
        V center=f*reach+right*(width*(vr?1.18:1.46))+up*(width*(camera.mounted?.24:-.74));
        if(mast && camera.mounted)return;
        if(camera.mounted && s && s->model.options.mast){
            auto q=s->vehicle.body.attitude;
            const auto &mount=s->model.options;
            width=mount.surveyWidth*.5;
            center=q.rotate(mount.surveyCenter)-delta(s->origin,camera);
            right=q.rotate(Y*(-1));
            up=q.rotate(mount.surveyUp);
        }
        gpu.parts.push_back({pack(center,6),pack(right*width),pack(up*(width*.625)),{}, {1,1,1,1}});
    }
    void raster(World &w,Camera at,Session *s){
        constexpr int W=512,H=320;
        BITMAPINFO info{};auto &h=info.bmiHeader;h.biSize=sizeof h;
        h.biWidth=W;h.biHeight=-H;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        HDC dc=CreateCompatibleDC(nullptr);
        unsigned *bits=nullptr;
        auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
        if(!dc || !dib || !bits){if(dc)DeleteDC(dc);throw runtime_error("Survey display allocation");}
        auto old=SelectObject(dc,dib);
        fill_n(bits,W*H,0x0c1822u);
        auto font=CreateFontW(-18,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Consolas");
        auto prior=SelectObject(dc,font);
        SetBkMode(dc,TRANSPARENT);
        constexpr COLORREF white=RGB(223,240,245),aqua=RGB(74,232,215),gold=RGB(255,191,87);
        auto text=[&](int x,int y,COLORREF c,string v){SetTextColor(dc,c);TextOutA(dc,x,y,v.data(),int(v.size()));};
        auto fmt=[](double v){return to_string(int(round(v)));};
        auto line=[&](int x,int y,int u,int v,COLORREF c,int width=1){
            auto pen=CreatePen(PS_SOLID,width,c);auto save=SelectObject(dc,pen);
            MoveToEx(dc,x,y,nullptr);LineTo(dc,u,v);SelectObject(dc,save);DeleteObject(pen);
        };
        double span=zoom==0?128:zoom==1?512:2048,ds=span/64;
        double grid[65][65];
        double metres=rad*(bodyRadius(w.body)+at.alt);
        double east=metres*max(.01,cos(rad*at.lat));
        for(int y=0;y<=64;y++)for(int x=0;x<=64;x++)
            grid[y][x]=w.ground(wrap(at.lon+(x-32)*ds/east),clamp(at.lat+(32-y)*ds/metres,-90.,90.));
        // Local grade and hillshade plus contour lines in metres.
        for(int j=0;j<256;j++)for(int i=0;i<256;i++){
            int x=i/4,y=j/4;
            double z=grid[y][x],u=(i%4)*.25,v=(j%4)*.25;
            double a=grid[y][x+1]-z,b=grid[y+1][x]-z;
            double height=lerp(z+u*a,lerp(grid[y+1][x],grid[y+1][x+1],u),v);
            double slope=hypot(a,b)/ds;
            int light=int(clamp(68+96*(a+b)/ds,26.,148.));
            if(abs(remainder(height,span/64))<min(ds*.07,slope*ds*.17))light+=35;
            if(i%64==0||j%64==0)light+=12;
            bits[(j+34)*W+i+8]=slope>.31?0xad5430:slope>.18?0x866237:unsigned((light/2)<<16|(light+12)<<8|(light+21));
        }
        text(10,7,aqua,string(bodyNames[int(w.body)])+"  /  TRAVERSE");
        text(196,7,white,fmt(span)+" M");
        line(8,29,502,29,RGB(47,102,113));
        Camera goal=target==2?mark:home;
        if(target==1){goal.lon=w.native?home.lon:w.siteLon();goal.lat=w.native?home.lat:w.siteLat();goal.alt=w.ground(goal.lon,goal.lat);}
        auto bearing=[](V v){return int(round(atan2(v.x,v.y)/rad+360))%360;};
        V d=delta(at,goal);
        double range=d.length();
        double head=s?s->heading:at.yaw;
        int clip=SaveDC(dc);
        IntersectClipRect(dc,8,34,264,290);
        auto plot=[&](V v){return POINT{LONG(136+v.x*256/span),LONG(162-v.y*256/span)};};
        for(size_t i=1;i<path.size();i++){
            auto p=plot(delta(at,path[i-1])),q=plot(delta(at,path[i]));
            if(abs(p.x-q.x)+abs(p.y-q.y)<100)line(p.x,p.y,q.x,q.y,aqua,2);
        }
        auto t=plot(d);
        if(range>2){
            line(136,162,t.x,t.y,gold,1);
            line(t.x-6,t.y,t.x+7,t.y,gold,3);line(t.x,t.y-6,t.x,t.y+7,gold,3);
        }
        for(int k:{-1,1})line(136+int(12*sin(head)),162-int(12*cos(head)),
            136-int(9*sin(head+k*.86)),162+int(9*cos(head+k*.86)),white,3);
        text(17,40,white,"N");
        RestoreDC(dc,clip);
        text(276,6,white,s?(s->trailMode==1?"CRAWL  /  4WS":s->trailMode==2?"CRAB   /  4WS":"NORMAL  /  2WS"):"ON FOOT");
        text(276,38,gold,target==0?"START":target==1?(w.native?"ENTRY":"BASE"):"WAYPOINT");
        text(276,59,white,fmt(range)+" M   "+to_string(bearing(d))+" DEG");
        auto hit=w.contact(at.lon,at.lat);
        text(276,86,aqua,"HDG "+to_string(int(round(head/rad+360))%360)+"   "+fmt(s?s->vehicle.body.velocity.length()*3.6:0)+" KM/H");
        text(276,108,white,"ALT "+fmt(hit.height)+" M");
        text(276,129,white,"SLOPE "+fmt(acos(clamp(double(hit.normal.y),0.,1.))/rad)+" DEG");
        Camera obs=at;obs.hour+=elapsed/3600;
        auto sun=obs.frame(w,1,0).sun;
        text(276,150,white,"SUN "+fmt(asin(clamp(double(sun.y),-1.,1.))/rad)+" DEG");
        auto wind=MarsWind::at(at.lon,at.lat,obs.hour);
        text(276,171,white,w.body==Body::Titan?"N2 / CH4":w.body!=Body::Mars?"VACUUM":"WIND "+fmt(hypot(wind.east,wind.north))+" M/S  "+fmt(wind.dust*100)+"% DUST");
        text(276,193,aqua,"TRIP "+fmt(distance)+" M");
        if(s){
            auto &car=s->rig->car;
            text(276,215,white,"BAT "+fmt(car.energy/car.capacityKWh*100)+"%   "+fmt(s->packC)+" C");
            text(276,237,white,"BUS "+fmt(car.batteryKW+s->cabinKW)+" KW");
            string cost=distance>=50 && used>0?fmt(ceil(used*range/distance))+" KWH":"LEARNING";
            text(276,260,gold,"EST DIRECT "+cost);
        }
        text(10,295,noticeTime>0?gold:aqua,noticeTime>0?notice:"NORTH UP   /   AMBER >10 DEG   RED >17 DEG");
        GdiFlush();pixels.assign(bits,bits+W*H);
        SelectObject(dc,prior);SelectObject(dc,old);DeleteObject(font);DeleteObject(dib);DeleteDC(dc);
    }
} expedition;

