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
    SelectObject(dc,prior);SelectObject(dc,brush);SelectObject(dc,pen);SelectObject(dc,old);
    DeleteObject(big);DeleteObject(labelFace);DeleteObject(dib);DeleteDC(dc);
}
