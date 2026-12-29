#pragma once
// Site coordinates use the same east/north/up tangent frame as PlanetSite.
namespace lunar {
using dyn::V;
inline V local(const Camera &c){
    if(meridian::nearby(c))return meridian::lockPoint(c);
    Camera origin=c;
    origin.lon=-20.11145;origin.lat=9.739097222222224;origin.alt=-3495;
    return fleet::delta(origin,c);
}
struct Hub {
    double outer=0,inner=0,pressure=0;
    int request=0;
    double hangar=0,shutter=1;
    bool opening=false,remoteHeld=false;
    static bool atShutter(V p,double reach){
        return abs(p.x+96)<2.75 && abs(p.y-71)<reach && abs(p.z-1.6)<2.5;
    }
    void driveDoor(double dt,bool occupied,bool crossing=false){
        // Isolate the tunnel before admitting a vehicle. No closing on a walker.
        if(opening && shutter>0){
            if(crossing){opening=false;return;}
            shutter=max(0.,shutter-dt/2);
            return;
        }
        if(!opening && hangar==0){
            shutter=min(1.,shutter+dt/2);
            return;
        }
        if(occupied && hangar>0)opening=true;
        hangar=clamp(hangar+(opening?dt:-dt)/9.,0.,1.);
    }
    bool moving=false;
    double openTime=0;
    double hiss=0;
    static bool nearHub(const Camera &c){
        if(meridian::nearby(c))return true;
        return c.planet==Body::Moon && abs(c.lon+20.11145)<.003 && abs(c.lat-9.73909722)<.003;
    }
    int panel(const Camera &c) const {
        if(!nearHub(c))return 0;
        V p=local(c);
        if(abs(p.x)>2.45 || p.z<0 || p.z>3.4)return 0;
        return abs(p.y+18)<2.95?1:abs(p.y+12)<2.95?2:0;
    }
    bool operate(const Camera &c){
        if(onSite(c) && atShutter(sitePoint(c),3) && (opening || shutter<1)){
            opening=false;return true;
        }
        if(onSite(c) && nearDoor(sitePoint(c),4)){
            opening=!opening;return true;
        }
        int side=panel(c);
        if(!side)return false;
        request=request==side?0:side;
        return true;
    }
    void tick(double dt,const Camera &c,bool walking){
        // Interlock, with obstruction protection on either threshold.
        V p=walking && nearHub(c)?local(c):V{100,0,0};
        auto blocked=[&](double y){return abs(p.x)<1.5 && abs(p.y-y)<.65 && abs(p.z-1.6)<1.6;};
        if((request==1 && outer==1)||(request==2 && inner==1)){
            openTime=blocked(request==1?-18:-12)?0:openTime+dt;
            if(openTime>12)request=0;
        }else openTime=0;
        double last=pressure,prev=outer+inner;
        if(request!=1 && !blocked(-18))outer=max(0.,outer-dt*.68);
        if(request!=2 && !blocked(-12))inner=max(0.,inner-dt*.68);
        if(!outer && !inner && request){
            pressure=clamp(pressure+(request==2?1:-1)*dt/5.,0.,1.);
        }
        if(request==1 && pressure==0 && !inner)outer=min(1.,outer+dt*.68);
        if(request==2 && pressure==1 && !outer)inner=min(1.,inner+dt*.68);
        moving=prev!=outer+inner;
        hiss=pressure!=last?.28+.72*sin(pressure*rad*180):0;
    }
    string status(const Camera &c,string key) const{
        if(onSite(c) && atShutter(sitePoint(c),3) && (opening || shutter<1))
            return (key.empty()?"Tab":key)+"  close hangar and unlock B1";
        if(onSite(c) && nearDoor(sitePoint(c),4))
            return (key.empty()?"Tab":key)+"  "+(opening?"close":"open")+" hangar  |  "+to_string(int(hangar*100))+"%";
        if(!nearHub(c))return {};
        V p=local(c);
        if(key.empty())key="Tab";
        if(panel(c) || (abs(p.x)<2.45 && p.y>-18 && p.y<-12)){
            return "Airlock "+to_string(int(round(pressure*101)))+" kPa  |  "+
                (hiss>0?(request==2?"Pressurizing":"Venting"):moving?"Door moving":
                 panel(c)?key+"  "+(panel(c)==1?"outer":"inner")+" door":"Approach a door");
        }
        return {};
    }
    // Two 2 m rises per storey. The landing connects the two flights.
    static double support(double x,double y,double z){
        if(abs(x)>=2.2 || y<=-3 || y>=5)return 4*round(z/4);
        double t=clamp((y+3)/6,0.,1.);
        double h=x<0?2*t:4-2*t;
        return h+4*round((z-h)/4);
    }
    bool walk(const Camera &from,Camera &to,double eye) const{
        if(to.planet==Body::Mars)return meridian::walk(from,to,eye,outer,inner);
        if(!onSite(to))return true;
        auto next=sitePoint(to),prev=sitePoint(from);
        if(shutter<1 && atShutter(next,.48))return false;
        double feet=from.alt+3495-eye,level=0,old=0;
        bool onRoute=routeFloor(prev,feet,old),inRoom=roomFloor(prev,old);
        bool portal=abs(prev.x)<11.55 && abs(prev.y)<1.65 && abs(feet+3.84)<.38;
        if((onRoute || inRoom || portal) && routeFloor(next,feet,level)){
            to.alt=-3495+eye+level;return true;
        }
        if(roomFloor(next,level)){
            if(abs(feet-level)>.38 || blocked(to,hangar))return false;
            to.alt=-3495+eye+level;return true;
        }
        if(nearDoor(next,2) && abs(next.y-95)<9.65 && !blocked(to,hangar)){
            to.alt=-3495+eye+.015;return true;
        }
        if(onRoute && !(abs(next.x)<11.55 && abs(next.y)<1.65 && abs(feet+3.84)<.38))return false;
        if(lunar::blocked(to,hangar))return false;
        if(!nearHub(to))return true;
        V a=local(from),p=local(to);
        double x=abs(p.x),y=p.y,z=a.z-eye-.16;
        if(x>13 || abs(y)>20)return true;
        if(y< -18.32 && y> -19.72 && x<1.88){
            to.alt=-3495+eye+.16*clamp((y+19.72)/1.4,0.,1.);
            return true;
        }
        bool room=x<11.5 && abs(y)<11.5;
        bool lock=x<2.08 && y>=-18.32 && y<=-11.5;
        if(!room && !lock){
            if((x<12.48 && abs(y)<12.48)||(x<2.85 && y<-11 && y>-18.32))return false;
            if(abs(a.x)<11.5 && abs(a.y)<11.5)return false;
            return true;
        }
        if(y<-11.49 && y>-12.5 && (x>1.29*inner-.25 || abs(z)>.55))return false;
        if(abs(y+18)<.33 && x>1.29*outer-.25)return false;
        if(lock && abs(z)>.55)return false;
        double floor=room?support(p.x,y,z):0;
        if(floor< -8.01 || floor>12.01 || abs(floor-z)>.42)return false;
        if(room){
            if(y>-3 && y<3 && x<.18)return false;
            if(y>-3 && y<5.18 && abs(x-2.2)<.24)return false;
            if(y>=4.8 && y<5.28 && x<2.4)return false;
            if(y>=-3 && y<3 && ((floor>10 && p.x<0 && x<2.2)||(floor< -6 && p.x>0 && x<2.2)))return false;
            if(x>8.6 && abs(y)<8.6 && floor<11 && !(floor==-4 && abs(y)<1.59))return false;
            if(abs(x-3.23)<1.02 && abs(y+3.2)<.31)return false;
            if(y>9.1 && x<8.6 && floor<11)return false;
        }
        to.alt=-3495+.16+floor+eye;
        return true;
    }
    static bool inside(const Camera &c,double eye){
        if(c.planet==Body::Mars)return meridian::inside(c,eye);
        if(onSite(c)){
            auto q=sitePoint(c);double level;
            if(roomFloor(q,level)||routeFloor(q,q.z-eye,level))return true;
        }
        if(!nearHub(c))return false;
        auto p=local(c);
        return (abs(p.x)<11.55 && abs(p.y)<11.55)||(abs(p.x)<2.1 && p.y<=-11.5 && p.y>=-18.32)||(abs(p.x)<1.88 && p.y< -18.32 && p.y> -19.72);
    }
};
}

