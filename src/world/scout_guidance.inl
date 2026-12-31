// Camera and guidance are generated once for both eyes. Slot 5 is free on the
// transverse rover. Explicitly configured vehicle cameras always take priority.
struct ScoutMonitor {
    vector<unsigned> pixels;
    double next=0;
    int lastDirection=0;
    static constexpr double halfY=.48,halfX=halfY*512./240.,pitch=.38;
    static Q orientation(int direction){
        return Q::rotation(Z*(direction<0?pi:0.))*Q::rotation(Y*pitch);
    }
    void raster(const Session &s,const Session::CargoPanel &bay,int direction,V eye,bool alert){
        BITMAPINFO info{};
        auto &h=info.bmiHeader;
        h.biSize=sizeof h;h.biWidth=512;h.biHeight=-320;h.biPlanes=1;h.biBitCount=32;
        HDC dc=CreateCompatibleDC(nullptr);
        unsigned *bits=nullptr;
        auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
        if(!dc||!dib||!bits){if(dc)DeleteDC(dc);if(dib)DeleteObject(dib);return;}
        auto old=SelectObject(dc,dib);
        fill_n(bits,512*80,0x0a1823u);fill_n(bits+512*80,512*240,0u);
        SetBkMode(dc,TRANSPARENT);
        auto text=[&](int x,int y,int size,COLORREF rgb,const string &label){
            auto font=CreateFontW(-size,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Consolas");
            auto prior=SelectObject(dc,font);
            SetTextColor(dc,rgb);TextOutA(dc,x,y,label.data(),int(label.size()));
            SelectObject(dc,prior);DeleteObject(font);
        };
        auto line=[&](POINT a,POINT b,COLORREF color,int width){
            auto pen=CreatePen(PS_SOLID,width,color);
            auto prior=SelectObject(dc,pen);
            MoveToEx(dc,a.x,a.y,nullptr);LineTo(dc,b.x,b.y);SelectObject(dc,prior);DeleteObject(pen);
        };
        const COLORREF white=RGB(229,241,249),amber=RGB(255,186,58),green=RGB(81,248,141),blue=RGB(93,200,255);
        bool ready=bay.aboard||bay.recoverable;
        auto color=alert?RGB(255,93,66):bay.remote?blue:ready?green:amber;
        string headline=bay.guidance.empty()?bay.status:bay.guidance;
        text(12,3,headline.size()>27?24:31,color,headline);
        auto num=[](double x){return to_string(int(round(abs(x))));};
        double error=remainder(bay.yaw,180.),right=bay.forward*(cos(bay.yaw*rad)>0?1:-1);
        string lateral=abs(right)<.035?"CENTER":string(right>0?"< LEFT ":"RIGHT > ")+num(100*right)+" CM";
        if(abs(right)>9)lateral="OFF AXIS";
        string range=abs(bay.port)>99?"FAR":num(bay.port*100)+" CM";
        text(12,44,24,white,lateral);
        text(211,44,24,white,range);
        text(333,44,24,white,string(error>.5?"TURN R ":error<-.5?"TURN L ":"HDG ")+num(error)+" DEG");
        if(direction){
            IntersectClipRect(dc,0,80,512,320);
            // Predict both wheel tracks using the actual two/four-wheel steering
            // geometry. The display is mirrored in reverse, just like the lens.
            double front=0,aft=0,z=0,span=0;
            for(auto &wheel:s.vehicle.spec.wheels){
                auto p=wheel.mount;
                if(p.x>1)front+=.5*tan(wheel.roadAngle);
                if(p.x< -1)aft+=.5*tan(wheel.roadAngle);
                span=max(span,abs(p.x));
                z+=(p.z-wheel.radius+wheel.compression)/6.;
            }
            double k=(front-aft)/max(.1,2*span),slip=(front+aft)*.5;
            Q lens=orientation(direction).inverse();
            auto screen=[&](V p){
                V v=lens.rotate(p-eye);
                double depth=max(.10,v.x);
                return POINT{LONG(256-direction*256*v.y/(depth*halfX)),LONG(200-120*v.z/(depth*halfY))};
            };
            V origin{};
            for(int step=0;step<48;++step){
                double ds=direction*.20;
                auto rot=Q::rotation(Z*(k*ds*step));
                auto nextRot=Q::rotation(Z*(k*ds*(step+1)));
                V tip=origin+Q::rotation(Z*(k*ds*(step+.5))).rotate({ds,ds*slip,0});
                for(double side:{-.96,.96}){
                    V axle{span*direction,side,z};
                    V a=origin+rot.rotate(axle),b=tip+nextRot.rotate(axle);
                    if((a.x-eye.x)*direction>.1)
                        line(screen(a),screen(b),step<8?RGB(255,96,76):step<20?amber:green,3);
                }
                origin=tip;
            }
            // The bay centerline, projected from the actual relative pose.
            double yaw=bay.yaw*rad;
            auto guide=[&](double y){
                double l=y-bay.port;
                return V{l*cos(yaw)+bay.forward*sin(yaw),bay.forward*cos(yaw)-l*sin(yaw),z};
            };
            for(int i=0;i<32;i++){
                V a=guide(i*.5),b=guide(i*.5+.32);
                if((a.x-eye.x)*direction>.1&&(b.x-eye.x)*direction>.1)line(screen(a),screen(b),blue,3);
            }
            text(12,86,19,white,direction<0?"REAR":"FRONT");
        }
        GdiFlush();pixels.assign(bits,bits+512*320);
        SelectObject(dc,old);DeleteObject(dib);DeleteDC(dc);
    }
} scoutMonitor;

void scoutGuidance(GPU &gpu,const Camera &camera,bool /*vr*/){
    if(carrierIndex<0||roverIndex<0)return;
    auto &host=*units[carrierIndex].sim,&s=*units[roverIndex].sim;
    auto &c=host.cargo;
    if(!c.installed||c.detached||c.changing||host.origin.planet!=camera.planet)return;
    V at=delta(camera,host.origin);
    double distance=at.length();
    if(distance>75)return;
    auto q=host.vehicle.body.attitude;
    auto pack=[](V v,float w=0){return XMFLOAT4(float(v.x),float(v.z),float(v.y),w);};
    auto quad=[&](V p,V right,V up,float mode,V color){
        gpu.parts.push_back({pack(at+q.rotate(p),6),pack(q.rotate(right)),pack(q.rotate(up)),{0,0,0,mode},pack(color,1)});
    };
    // Emissive faces sit 1 mm above the existing hood lenses and deck markers.
    // No camera-facing sprites. The two nearest door lights also spill onto metal.
    bool alert=c.blocked||c.stopped||scoutPark.noticeTime>0;
    double pulse=.58+.42*sin(effects.clock*2*pi*1.25);
    bool nearby=abs(c.forward)<5&&c.port>-.2&&c.port<17;
    V tint=alert?V{4,.03,.01}:c.remote?V{.04,.52,4}:c.aboard?V{.04,2.8,.47}:
           c.recoverable?V{.04,3.8,.48}*pulse:nearby?V{3,.97,.04}:V{1.4,1.5,1.6};
    if(c.doors>.02){
        for(double side:{-1.,1.}){
            for(double x:{-3.46,-2.15,-.75,.75,2.15,3.46}){
                bool correction=nearby&&!c.recoverable&&!alert&&!c.remote&&!c.aboard&&abs(c.forward)>.12;
                V color=correction?tint*(x*c.forward<0?.6+pulse:.07):tint;
                quad({x,side*4.2075,-.888},X*(-side*.111),Z*.030,-2,color*c.doors);
            }
        }
        if(distance<25)for(double side:{-1.,1.}){
            V p=at+q.rotate({side*.75,4.225,-.888});
            if(gpu.lights.size()<64)gpu.lights.push_back({pack(p,2.4f),pack(q.rotate(V{0,.3,-1}.unit()),.2f),pack(tint*(.37*c.doors)),1,-1,.27f});
        }
        if(distance<32)for(double side:{-1.,1.})for(int j=-5;j<=5;j++){
            double chase=c.remote?.65+.35*cos(j*.82-effects.clock*5*c.remote):1;
            quad({side*1.485,j*.58,-3.1985-.57*c.lift},X*.015,Y*.211,-2,tint*(chase*c.doors));
        }
    }
    // Let the pilot's manually selected survey map retain the screen.
    if(distance>24||!gpu.surveyScreen.empty())return;
    bool seated=viewed==roverIndex&&occupied==viewed&&camera.mounted&&!expedition.mast&&s.model.options.mast;
    bool dock=seated&&!c.coupled&&c.ramp==1&&abs(c.forward)<8&&c.port> -4&&c.port<20;
    if(!dock&&distance>12)return;
    int dir=dock?(cos(c.yaw*rad)>0?-1:1):0;
    auto &lens=gpu.feeds.views[5];
    if(lens.width)dir=0;
    auto &opt=s.model.options;
    V local=dir<0?opt.mastAft:opt.mastForward;
    if(effects.clock>=scoutMonitor.next||scoutMonitor.lastDirection!=dir||scoutMonitor.pixels.empty()){
        scoutMonitor.raster(s,c,dir,local,alert);
        scoutMonitor.next=effects.clock+(dir?.05:.1);
        scoutMonitor.lastDirection=dir;
    }
    if(scoutMonitor.pixels.empty())return;
    gpu.surveyScreen=scoutMonitor.pixels;
    if(distance<12)for(double side:{-1.,1.})
        quad({2.16,side*4.226,-2.155},X*(-side*.276),Z*.069,-3,{1,1,1});
    if(!dir)return;
    auto body=s.vehicle.body.attitude;
    V origin=delta(camera,s.origin);
    Q look=body*ScoutMonitor::orientation(dir);
    V eye=origin+body.rotate(local);
    lens.right=pack(look.rotate(Y*(-1)),float(eye.x));
    lens.up=pack(look.rotate(Z),float(eye.z));
    lens.forward=pack(look.rotate(X),float(eye.y));
    lens.width=512;lens.height=240;
    float h=float(ScoutMonitor::halfY),w=float(ScoutMonitor::halfX);
    lens.frustum={-w,w,-h,h};gpu.feeds.enabled=true;
    double half=opt.surveyWidth*.5;
    gpu.parts.push_back({pack(origin+body.rotate(opt.surveyCenter),6),pack(body.rotate(Y*(-half))),
                         pack(body.rotate(opt.surveyUp*half*.625)),{float(dir),0,0,-1},{1,1,1,1}});
}
