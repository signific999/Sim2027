// A screen captures sampled returns at its own refresh rate. No texture
// allocation or per-eye scan. Rear screens share the pilot's tile grids.
struct RadarPicture {
    double sampled=-1,heading=0,az=0,tilt=0,clock=0;
    int scale=100,width=65,bars=4,hook=-1,lock=-1;
    bool north=false,transmitting=false,velocityScale=false;
    const char *mode="STBY";
    vector<Awg9::Return> tracks;
    void sample(const Awg9 &r,double now,double hdg){
        sampled=now;heading=hdg;clock=r.time;az=r.az;tilt=r.tilt();
        mode=r.label();scale=r.ranges[r.range];width=r.halfWidth();bars=r.rows[r.bars];
        hook=r.hooked;lock=r.locked;north=r.northUp;transmitting=r.mode!=Awg9::Standby;
        velocityScale=r.mode==Awg9::PD && lock<0;
        tracks=r.tracks;
    }
};
struct RadarPictures {
    RadarPicture detail,tactical;
    unsigned revision=0;
};
unique_ptr<RadarPictures> pictures;

static void detailScope(InstrumentList &d,const RadarPicture &p,double aspect=1.2){
    d.panel=0;
    constexpr unsigned ink=0x86ff9d,grid=0x286e4c;
    d.box(480,0,340,340,0x010a05);
    double span=min(144.,156/aspect);
    d.text(650,20,p.mode,ink,21,1);
    for(int i=0;i<=4;i++){
        d.line(650-span,52+58*i,650+span,52+58*i,grid,1);
        double x=650+span*(i*.5-1);
        d.line(x,52,x,284,grid,1);
    }
    d.text(650,38,p.velocityScale?"CLOSURE KT":to_string(p.scale)+" NM",ink,15,1);
    d.text(650,309,to_string(p.width)+" AZ   "+to_string(p.bars)+" BAR   EL "+
           to_string(int(round(p.tilt))),ink,16,1);
    if(!p.transmitting)return;
    d.line(650+span*p.az/65,52,650+span*p.az/65,284,ink,2,.62);
    for(auto &t:p.tracks){
        double a=remainder(atan2(t.offset.x,t.offset.y)-p.heading,2*pi)/rad;
        double fraction=p.velocityScale?(t.closure*3600/1852+600)/2400:t.offset.length()/(1852*p.scale);
        if(abs(a)>65 || fraction<0 || fraction>1)continue;
        double y=284-232*fraction,x=650+span*a/65;
        d.line(x-8,y,x+8,y,ink,5,max(.7,1-(p.clock-t.hit)*.08));
        if(t.id==p.lock)d.ring(x,y,11,ink);
    }
}
static void tacticalScope(InstrumentList &d,const RadarPicture &p,double left,double aspect=1){
    d.panel=1;
    constexpr unsigned ink=0x79ffab,grid=0x245944,gold=0xffdd7a;
    double x=left+170,y=170,h=p.north?0:p.heading;
    d.box(left-8,0,356,340,0x010907);
    // The rear bezel masks the corners and the outer edge of the UV square.
    double rx=left?103:133,ry=rx*min(1.,aspect);
    rx/=max(1.,aspect);
    for(double f:{1.,.5}){
        if(rx==ry)d.ring(x,y,rx*f,grid);
        else for(int j=0;j<40;++j){
            double a=j*pi/20,b=(j+1)*pi/20;
            d.line(x+rx*f*cos(a),y+ry*f*sin(a),x+rx*f*cos(b),y+ry*f*sin(b),grid,1.5);
        }
    }
    d.text(x,left?51:26,p.mode,ink,19,1);
    d.text(x,left?282:310,to_string(p.scale)+(p.north?" NM   N UP":" NM   HDG UP"),ink,16,1);
    double a=p.heading-h;
    d.line(x-6*cos(a),y-6*sin(a),x+10*sin(a),y-10*cos(a),ink,2);
    d.line(x+6*cos(a),y+6*sin(a),x+10*sin(a),y-10*cos(a),ink,2);
    if(!p.transmitting)return;
    for(int dir:{-1,1}){
        double angle=a+dir*p.width*rad;
        d.line(x,y,x+rx*sin(angle),y-ry*cos(angle),grid,1);
    }
    for(auto &t:p.tracks){
        double distance=hypot(t.offset.x,t.offset.y)/1852;
        if(distance>p.scale)continue;
        double angle=atan2(t.offset.x,t.offset.y)-h;
        double u=x+rx*distance/p.scale*sin(angle),v=y-ry*distance/p.scale*cos(angle);
        unsigned color=t.id==p.hook?gold:ink;
        d.line(u-5,v+4,u,v-4,color,2);
        d.line(u+5,v+4,u,v-4,color,2);
        if(t.id==p.hook){
            d.ring(u,v,9,color,2);
            d.text(x,left?258:286,string(t.id==p.lock?"STT ":"HOOK ")+to_string(int(round(distance)))+
                   " NM  "+to_string(int(round(t.closure*3600/1852)))+" KT",color,15,1);
        }
    }
}
