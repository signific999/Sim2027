// Included inside bridge(). Cargo controls stay full height in every layout.
d.compact=false;
d.box(sx(0),38,sw(1200),194,black);
const unsigned stateColor=cargo.blocked?red:cargo.stopped?gold:cargo.secured||cargo.recoverable?green:cyan;
d.box(sx(0),38,sw(1200),31,navy);
mid(sx(cargo.modular?450:600),54,cargo.guidance.empty()?cargo.status:cargo.guidance,stateColor,narrow?16:20);

auto progressBar=[&](int y,string label,double fraction,unsigned color){
    txt(sx(16),y,label,white,narrow?15:18);
    txt(sx(281),y,fmt(fraction*100)+"%",color,narrow?15:18,2);
    d.box(sx(16),y+12,sw(265),5,grid);
    if(fraction>0)d.box(sx(16),y+12,sw(265*fraction),5,color);
};
progressBar(86,"DOORS OPEN",cargo.doors,cyan);
progressBar(124,"LIFT DOWN",cargo.lift,cyan);
progressBar(162,"RAMP OUT",cargo.ramp,cyan);
progressBar(200,"LOCKED",cargo.locks,cargo.secured?green:gold);

auto reading=[&](int y,string label,string value,unsigned color){
    txt(sx(914),y,label,muted,narrow?14:18);
    txt(sx(1184),y,value,color,narrow?15:18,2);
};
auto offsetText=[&](double meters){
    return abs(meters)>=1000?fmt(meters*.001,1)+" KM":fmt(meters,2)+" M";
};
reading(88,cargo.forward<0?"AFT":"FWD",offsetText(abs(cargo.forward)),white);
reading(118,cargo.port<0?"STBD":"PORT",offsetText(abs(cargo.port)),white);
reading(148,"YAW",fmt(remainder(cargo.yaw,180.),1)+" DEG",cargo.aligned?green:gold);
reading(178,"SPEED",fmt(cargo.speed,1)+" M/S",white);
reading(208,"CHARGE",fmt(100*cargo.charge)+"%",cargo.charge<.2?gold:green);

// Orthographic docking aid in ship coordinates. Keep the scale isotropic
// across the forward and wide displays and show range beyond the local view.
d.box(sx(302),72,sw(596),157,0x0a192a);
mid(sx(600),85,cargo.secured?"SECURED":cargo.aboard?"ON DECK":cargo.recoverable?"AUTO READY":cargo.aligned?"ALIGNED":"PORT <   /   FWD UP",stateColor,narrow?14:16);
if(abs(cargo.port)<=18&&abs(cargo.forward)<=6){
    double halfSpan=sw(284);
    double scale=min(58./(abs(cargo.forward)+2.7),halfSpan/(abs(cargo.port)+3.5));
    double cx=sx(600),cy=162;
    d.line(sx(316),cy,sx(884),cy,grid,1);
    d.line(cx,100,cx,224,grid,1);
    d.box(cx-3.3*scale,cy-1.65*scale,6.6*scale,3.3*scale,navy);
    for(int side:{-1,1}){
        double rail=cy+side*1.65*scale;
        d.line(cx-3.3*scale,rail,cx+3.3*scale,rail,cyan,2);
    }
    double rx=cx-cargo.port*scale,ry=cy-cargo.forward*scale;
    double a=cargo.yaw*rad;
    auto stroke=[&](double x,double y,double x2,double y2,unsigned color,double thickness){
        auto u=[&](double f,double l){return rx+scale*(-f*cos(a)+l*sin(a));};
        auto v=[&](double f,double l){return ry+scale*(f*sin(a)+l*cos(a));};
        d.line(u(x,y),v(x,y),u(x2,y2),v(x2,y2),color,thickness);
    };
    unsigned hull=cargo.aligned?green:white;
    for(int side:{-1,1}){
        stroke(-2,side*.72,1.5,side*.72,hull,2);
        stroke(1.5,side*.72,2.15,0,hull,2);
        for(double axle:{-1.6,0.,1.6})
            stroke(axle-.35,side*.99,axle+.35,side*.99,hull,max(2.,.26*scale));
    }
    stroke(-2,-.72,-2,.72,hull,2);
}else mid(sx(600),161,"OUTSIDE DOCKING VIEW",muted,narrow?16:20);

static constexpr const char* commandLabels[]={"DEPLOY","SECURE","ROLL OUT","RECOVER","STOP","RESUME"};
for(int i=0;i<6;i++){
    double x=i*cargoKeyWidth;
    d.box(sx(x+3),cargoKeyTop,sw(cargoKeyWidth-6),56,i==4?0x8a2235:navy);
    d.box(sx(x+3),cargoKeyTop,sw(cargoKeyWidth-6),3,i==4?red:i==5&&cargo.stopped?gold:i==3&&cargo.recoverable?green:cyan);
    mid(sx(x+cargoKeyWidth*.5),264,commandLabels[i],white,narrow?17:21);
}
