// Pilot screens share Raceta's tile lists and font. Angles are radians,
// positive pitch up, positive bank right, heading clockwise from north.
static void pilotAttitude(InstrumentList &d,double pitch,double bank)
{
    d.panel=0;
    constexpr unsigned green=0x73ff91,reference=0xffdc70;
    d.box(0,0,340,340,0x032418);
    double c=cos(bank),s=sin(bank);
    auto line=[&](double x,double y,double u,double v,unsigned color,double w){
        d.line(170+c*x+s*y,170-s*x+c*y,170+c*u+s*v,170-s*u+c*v,color,w);
    };
    // Clip the horizon to the screen by drawing just one broad ground stroke.
    double horizon=pitch/rad*4.5;
    if(horizon < -241)d.box(0,0,340,340,0x145633);
    else if(horizon<=241){
        line(-245,horizon+245,245,horizon+245,0x145633,490);
        line(-245,horizon,245,horizon,green,2.5);
    }
    for(int deg=-90;deg<=90;deg+=5){
        double y=horizon-deg*4.5;
        if(!deg || abs(y)>144)continue;
        for(int sign:{-1,1}){
            double end=sign*(deg%10?34:57);
            if(deg>0)line(sign*13,y,end,y,green,2);
            else for(double x=13;x<abs(end);x+=12)
                line(sign*x,y,sign*min(x+7,abs(end)),y,green,2);
            if(deg%10==0){
                line(end,y,end,y+(deg>0?6:-6),green,2);
                d.text(170+c*sign*76+s*y,170-s*sign*76+c*y,to_string(abs(deg)),green,17,1);
            }
        }
    }
    for(int sign:{-1,1}){
        d.line(170+sign*47,170,170+sign*15,170,reference,3);
        d.line(170+sign*15,170,170+sign*8,179,reference,3);
        d.line(170+sign*8,179,170,170,reference,3);
    }
}
static void pilotHeading(InstrumentList &d,double heading,V velocity,double aspect,const Awg9 *sensor=nullptr)
{
    d.panel=1;
    constexpr unsigned ink=0x80ffd1,dim=0x37ae87,track=0xffdf81;
    d.box(0,0,340,340,0x010908);
    auto digits=[](int deg){return to_string(1000+(deg+360)%360).substr(1);};
    auto spoke=[&](double angle,double a,double b,unsigned color,double width){
        double x=sin(angle),y=-cos(angle)*aspect;
        d.line(170+x*a,170+y*a,170+x*b,170+y*b,color,width);
    };
    for(int deg=0;deg<360;deg+=5){
        double a=deg*rad-heading;
        spoke(a,deg%10?126:118,133,deg%10?dim:ink,deg%10?1.5:2.5);
        if(deg%30==0){
            string label=deg%90?to_string(deg/10):string(1,"NESW"[deg/90]);
            d.text(170+102*sin(a),170-102*cos(a)*aspect,label,ink,21,1);
        }
    }
    d.text(170,20,digits(int(round(heading/rad))),ink,23,1);
    spoke(0,128,148,ink,3);
    if(sensor && sensor->bugSet)spoke(sensor->bug*rad-heading,126,145,track,5);
    if(sensor && sensor->courseSet){
        spoke(sensor->course*rad-heading,31,87,dim,3);
        spoke(sensor->course*rad-heading,-87,-31,dim,3);
        d.text(12,22,"CRS "+digits(int(sensor->course)),ink,16);
    }
    d.line(170,145,170,193,ink,3);
    d.line(144,167,196,167,ink,3);
    d.line(160,187,180,187,ink,3);
    double speed=hypot(velocity.x,velocity.y);
    if(speed>1){
        double angle=atan2(velocity.x,velocity.y)-heading;
        spoke(angle,31,83,track,2);
        d.ring(170+88*sin(angle),170-88*cos(angle)*aspect,5,track,2);
    }
    d.text(170,318,"GS "+to_string(int(round(speed*3600/1852)))+" KT",ink,18,1);
}
