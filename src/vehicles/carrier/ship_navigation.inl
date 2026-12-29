// One north-up chart shared by both eyes. Rebuild the coastline only when
// the ship moves by several pixels or the operator changes the range.
struct ShipChart {
    Camera center;
    int range=-1;
    vector<unsigned> land;
} shipChart;
void navigationDisplay(World &w,GPU &gpu,Session &s){
    constexpr int W=640,H=400;
    auto &b=s.vehicle.body;auto &a=s.orders;
    auto &chart=shipChart;
    const double metres=a.rangeNM()*1852/130;
    V disp=delta(chart.center,s.origin);
    if(!a.page && (chart.range!=a.range || hypot(disp.x,disp.y)>metres*8)){
        chart.center=s.origin;chart.range=a.range;disp={};
        // Expand the cached terrain to display resolution once per move.
        // Interpolate coverage, so the shoreline has one-pixel antialiasing.
        vector<unsigned> samples(180*144);
        for(int y=0;y<144;y++)for(int x=0;x<180;x++){
            double lat=s.origin.lat+(144-2*y)*metres/111195.;
            double lon=wrap(s.origin.lon+(2*x-180)*metres/(111195*max(.01,cos(lat*rad))));
            double h=w.rawHeight(lon,clamp(lat,-90.,90.));
            samples[y*180+x]=h>300?0x66765a:h>65?0x627e67:h>0?0x94aa80:0x0b3043;
        }
        auto mix=[](unsigned a,unsigned b){return (a&b)+(((a^b)&0xfefefe)>>1);};
        chart.land.resize(360*288);
        for(int y=0;y<288;y++)for(int x=0;x<360;x++){
            int i=y/2*180+x/2,dx=(x&1)&&x<359,dy=((y&1)&&y<287)?180:0;
            chart.land[y*360+x]=mix(mix(samples[i],samples[i+dx]),mix(samples[i+dy],samples[i+dx+dy]));
        }
    }
    BITMAPINFO info{};auto &h=info.bmiHeader;h.biSize=sizeof h;
    h.biWidth=W;h.biHeight=-H;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
    HDC dc=CreateCompatibleDC(nullptr);
    unsigned *bits=nullptr;
    auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
    if(!dc || !dib || !bits){if(dib)DeleteObject(dib);if(dc)DeleteDC(dc);throw runtime_error("Bridge display allocation");}
    auto old=SelectObject(dc,dib);
    fill_n(bits,W*H,0x071720u);
    if(!a.page){
        for(int y=0;y<244;y++)for(int x=0;x<316;x++){
            int row=y+22-int(round(disp.y/metres)),col=x+22+int(round(disp.x/metres));
            bits[(y+32)*W+x+4]=chart.land[row*360+col];
        }
    }
    auto font=[](int height){return CreateFontW(-height,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Consolas");};
    auto labelFace=font(21),big=font(28);
    auto prior=SelectObject(dc,labelFace);
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH)),pen=SelectObject(dc,GetStockObject(DC_PEN));
    SetBkMode(dc,TRANSPARENT);
    constexpr COLORREF white=RGB(232,246,239),cyan=RGB(90,228,221),amber=RGB(255,188,82),
        green=RGB(142,247,135),grid=RGB(47,101,112),navy=RGB(13,42,56);
    auto text=[&](int x,int y,COLORREF c,string v,bool large=false){
        SelectObject(dc,large?big:labelFace);SetTextColor(dc,c);TextOutA(dc,x,y,v.c_str(),int(v.size()));
    };
    auto rect=[&](int x,int y,int u,int v,COLORREF c){
        SetDCBrushColor(dc,c);SetDCPenColor(dc,c);Rectangle(dc,x,y,u,v);
    };
    auto line=[&](int x,int y,int u,int v,COLORREF c){
        SetDCPenColor(dc,c);MoveToEx(dc,x,y,nullptr);LineTo(dc,u,v);
    };
    auto num=[](double v,int precision=1){
        char buf[48];snprintf(buf,sizeof buf,"%.*f",precision,v);return string(buf);
    };
    auto deg=[](double x){
        char buf[16];snprintf(buf,sizeof buf,"%03d",(int(round(x))%360+360)%360);return string(buf);
    };
    auto q=b.attitude;
    double heading=s.trueHeading(),course=atan2(b.velocity.x,b.velocity.y)/rad;
    double heel=atan2(q.rotate(Y).z,q.rotate(Z).z)/rad,pitch=asin(q.rotate(X).z)/rad;
    double turn=-b.omega(q,b.L).z*60/rad;
    auto wind=windField.sample(sea::weather.velocity(),s.origin.lon,s.origin.lat,s.origin.alt+25.32,s.windTime).atHeight(max(0.,s.origin.alt+25.32));
    V flow=b.velocity+ b.omega(q,b.L).cross(q.rotate(Z*25.32))-V{wind.east,wind.north,wind.up};
    auto &motor=s.rig->engines.front();
    rect(0,0,W,30,navy);
    text(9,4,cyan,a.page?"CVN 75   MOTION":"CVN 75   NORTH UP");
    text(219,4,white,a.page?"CONN":num(a.rangeNM(),0)+" NM");
    text(328,4,cyan,"TRAFFIC "+num(a.radarNM(),2)+" NM");
    int utc=int(fmod(hours*3600+86400,86400));
    char clock[24];snprintf(clock,sizeof clock,"%02d:%02d Z",utc/3600,utc/60%60);
    text(532,4,white,clock);
    if(!a.page){
        for(int dx=-130;dx<=130;dx+=65)line(162+dx,32,162+dx,275,grid);
        for(int dy=-65;dy<=65;dy+=65)line(4,154+dy,319,154+dy,grid);
        SelectObject(dc,GetStockObject(NULL_BRUSH));SetDCPenColor(dc,grid);
        Ellipse(dc,97,89,227,219);
        SelectObject(dc,GetStockObject(DC_BRUSH));
        // Three-minute ground vector and the true bow line.
        for(int i=0;i<180;i+=10){
            int x=int(b.velocity.x*i/metres),y=int(-b.velocity.y*i/metres);
            if(abs(x)>148 || abs(y)>110)break;
            rect(160+x,152+y,164+x,156+y,green);
        }
        for(int i=-1;i<=1;i++)line(162,154+i,162+int(80*sin(heading*rad)),154+i-int(80*cos(heading*rad)),amber);
        for(int i=1;i<=int(gpu.shipPlot[0].x);i++){
            auto p=gpu.shipPlot[i];V v=q.rotate({p.y,-p.x,0});
            int x=162+int(v.x/metres),y=154-int(v.y/metres);
            if(abs(x-162)<151 && abs(y-154)<115)rect(x-3,y-3,x+4,y+4,green);
        }
        rect(156,148,168,160,white);rect(159,151,165,157,navy);
        rect(6,228,318,275,navy);
        text(12,230,white,num(abs(s.origin.lat),5)+(s.origin.lat>=0?" N":" S"));
        text(12,252,white,num(abs(s.origin.lon),5)+(s.origin.lon>=0?" E":" W"));
        text(201,230,amber,"HDG");text(201,252,green,"3 MIN");
    }else{
        text(12,42,cyan,"ROLL / DEG");text(184,39,white,num(heel,2),true);
        text(12,103,cyan,"PITCH / DEG");text(184,100,white,num(pitch,2),true);
        for(int j=0;j<2;j++){
            int y=83+j*61;
            rect(16,y-3,303,y+3,grid);
            int x=159+int(clamp((j?pitch:heel)*18,-138.,138.));
            rect(x-4,y-10,x+4,y+10,amber);
            line(159,y-12,159,y+12,white);
        }
        text(12,169,cyan,"RUDDER DEG");text(184,166,white,num(motor.rudder*60),true);
        text(12,204,cyan,"SHAFT RPM");text(184,201,white,num(motor.rpm,0),true);
        text(12,239,cyan,"ORDER %");text(184,236,white,num(motor.throttle*100,0),true);
    }
    string labels[]={"HDG T","COG T","SOG KT","WIND REL","WIND KT","TURN /MIN"};
    string values[]={deg(heading),s.shipKnots()<.1?"---":deg(course),num(s.shipKnots()),
        hypot(flow.x,flow.y)<.05?"---":deg(atan2(flow.x,flow.y)/rad-heading),num(hypot(flow.x,flow.y)*3600/1852),num(turn)};
    for(int j=0;j<6;j++){
        int y=33+j*41;
        rect(324,y,638,y+38,j%2?navy:RGB(15,52,64));
        text(335,y+8,cyan,labels[j]);text(506,y+4,white,values[j],true);
    }
    for(int i=0;i<4;i++){
        bool active=i<2?a.course:a.speed;
        rect(i*160+2,282,i*160+158,339,navy);
        string title=i<2?"HDG ":"KTS ";
        title+=active?(i<2?deg(a.heading):num(a.knots)):"MAN";
        text(i*160+9,299,active?green:white,title);
        text(i*160+130,295,amber,i%2?"+":"-",true);
    }
    string keys[]={a.page?"CHART":"CONN","RANGE","HDG","SPEED",array<string,3>{"AUTO","RED","WHITE"}[a.light],
        array<string,3>{"100%","55%","25%"}[a.dim],"WIPE","RAIN"};
    bool active[]={false,false,a.course,a.speed,a.light!=0,a.dim!=0,a.wipers,a.wet};
    for(int i=0;i<8;i++){
        rect(80*i+2,345,80*i+78,398,active[i]?RGB(12,89,72):navy);
        text(80*i+40-int(keys[i].size())*6,361,active[i]?green:amber,keys[i]);
    }
    GdiFlush();
    gpu.navScreen.assign(bits,bits+W*H);gpu.navDirty=true;
    // Four repeaters share the chart's 8 Hz update and both eyes.
    gpu.operations.resize(4*W*H);
    for(int page=0;page<4;page++){
        rect(0,0,W,H,RGB(5,19,27));rect(0,0,W,42,navy);
        text(14,7,cyan,page==0?"CVN 75   /   AIR OPERATIONS":page==1?"01   /   FLIGHT DECK":"02   /   HANGAR",true);
        text(515,11,white,clock);
        if(page==3){
            double nm=array<double,3>{1,4,16}[a.flagRange];
            rect(0,0,507,41,navy);
            text(12,6,cyan,"FLAG   /   "+num(nm,0)+" NM   NORTH UP",true);
            SelectObject(dc,GetStockObject(NULL_BRUSH));SetDCPenColor(dc,grid);
            for(int radius:{54,108,162})Ellipse(dc,320-radius,215-radius,320+radius,215+radius);
            SelectObject(dc,GetStockObject(DC_BRUSH));
            line(25,215,610,215,grid);line(320,47,320,383,grid);
            line(320,215,320+int(28*sin(heading*rad)),215-int(28*cos(heading*rad)),amber);
            text(9,59,amber,"HDG "+deg(heading));text(9,85,white,num(s.shipKnots())+" KT");
            for(auto &u:units){
                if(u.sim.get()==&s)continue;
                auto v=delta(s.origin,u.sim->origin);double scale=162/(nm*1852);
                if(hypot(v.x,v.y)*scale>162)continue;
                int x=320+int(v.x*scale),y=215-int(v.y*scale);
                V speed=u.sim->vehicle.body.velocity-b.velocity;
                line(x,y,x+int(speed.x*scale*6),y-int(speed.y*scale*6),amber);
                rect(x-4,y-4,x+4,y+4,green);text(x+6,y,white,u.id);
            }
            text(8,365,cyan,"RANGE +");
        }else if(!page){
            V relative=q.inverse().rotate(flow);
            text(16,53,white,"WIND  "+deg(atan2(-relative.y,relative.x)/rad)+" REL   "+num(flow.length()*1.944)+" KT");
            text(385,53,white,"SHIP  "+deg(heading)+"   "+num(s.shipKnots())+" KT");
            text(16,87,cyan,"ROLL "+num(heel)+"    PITCH "+num(pitch)+"    HEAVE "+num(s.origin.alt+4,2)+" M");
            for(int k=0;k<4;k++){
                int x=12+156*k;
                rect(x,127,x+148,264,navy);
                string id=to_string(k+1);
                text(x+6,139,white,"CAT "+id);
                text(x+6,165,green,s.occupiedRails.count(k)?"CONNECTED":"FREE");
                text(x+6,201,amber,"WIRE "+id+(s.occupiedWires.count(k)?" LOAD":" FREE"));
                text(x+6,231,cyan,"LIFT "+id+" "+num(100*s.rig->amount("Elevator-"+id),0)+"%");
            }
            text(15,282,cyan,"FINAL APPROACH    /    FLOLS");
            text(15,365,amber,string("DECK ")+(s.rig->deckDark?"OFF":"ON")+"    LIGHTS   DIM    FLOLS "+to_string(int(s.rig->landingLights.mode)));
        }else{
            rect(23,115,615,284,RGB(36,68,77));
            for(int x=25;x<605;x+=30)line(x,200,x+17,200,white);
            if(page==1){
                line(31,174,439,239,amber);line(31,113,439,178,amber);
                rect(208,253,278,281,navy);text(211,256,white,"ISLAND");
                for(int k=0;k<4;k++)line(136+k*17,140,136+k*17,207,white);
            }
            text(27,68,cyan,"STERN");text(560,68,cyan,"BOW");
            text(24,347,amber,"LIVE POSITION    /    SHIP RELATIVE");
        }
        int row=0;
        for(auto &u:units){
            if(u.sim.get()==&s)continue;
            V rel=delta(s.origin,u.sim->origin),p=q.inverse().rotate(rel);
            if(page==0){
                auto signal=s.rig->landingLights.sample(rel,q);
                if(signal.visible && row<2)
                    text(16,310+25*row++,white,u.id+"   "+num(rel.length(),0)+" M     BALL "+num(signal.ball)+" CELLS");
            }else if(p.x> -190 && p.x<160 && abs(p.y)<42 && p.z>7 && p.z<35 && (p.z>21)==(page==1)){
                int x=int(23+(p.x+190)*1.69),y=int(200-p.y*2);
                V dir=q.inverse().rotate(u.sim->vehicle.body.attitude.rotate(X));
                line(x,y,x+int(18*dir.x),y-int(18*dir.y),amber);
                rect(x-7,y-3,x+7,y+3,green);rect(x-2,y-9,x+2,y+9,green);
                text(x-18,y+10,white,u.id.substr(0,10));
            }
        }
        GdiFlush();copy_n(bits,W*H,gpu.operations.begin()+page*W*H);
    }
    SelectObject(dc,prior);SelectObject(dc,brush);SelectObject(dc,pen);SelectObject(dc,old);
    DeleteObject(big);DeleteObject(labelFace);DeleteObject(dib);DeleteDC(dc);
}
