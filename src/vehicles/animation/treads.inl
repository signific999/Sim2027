// Session-local tread history, rasterized in a world-aligned 5 cm grid.
// Rebuild only on movement across a grid cell or a newly deposited tread.
struct Treads {
    struct Mark {float x,y,dx,dy;};
    vector<Mark> marks;
    map<pair<size_t,size_t>,V> previous;
    size_t cursor=0;
    Camera origin;
    bool dirty=true;
    int left=0,bottom=0;
    vector<unsigned> page;
    void deposit(size_t id,const Session &s){
        if(!s.vehicle.manualCar || s.origin.planet==Body::Earth)return;
        if(marks.empty() && previous.empty())origin=s.origin;
        V center=delta(origin,s.origin);
        if(center.length()>15000){*this={};origin=s.origin;center={};}
        auto &b=s.vehicle.body;
        size_t index=0;
        for(auto &w:s.vehicle.spec.wheels){
            auto key=make_pair(id,index++);
            if(w.load<=0 || w.groundSpeed<.15){previous.erase(key);continue;}
            V p=center+b.attitude.rotate(w.steeredMount(w.roadAngle));
            auto [it,newPoint]=previous.try_emplace(key,p);
            V diff=p-it->second;
            double len=hypot(diff.x,diff.y);
            if(newPoint || len<.095)continue;
            if(len<4)for(double t=.095;t<=len;t+=.095){
                V at=it->second+diff*(t/len);
                Mark m{float(at.x*20),float(at.y*20),float(diff.x/len),float(diff.y/len)};
                if(marks.size()<16384)marks.push_back(m);
                else {marks[cursor]=m;cursor=(cursor+1)%marks.size();}
                dirty=true;
            }
            it->second=len>=4?p:p-diff*(fmod(len,.095)/len);
        }
    }
    void draw(GPU &gpu,const Camera &c){
        if(marks.empty() || c.planet!=origin.planet)return;
        V center=delta(origin,c)*20;
        if(abs(center.z)>1600)return;
        if(dirty || abs(center.x-left-256)>18 || abs(center.y-bottom-256)>18){
            left=int(floor(center.x))-256;bottom=int(floor(center.y))-256;
            page.assign(512*512/16,0);
            for(auto &m:marks){
                float x=m.x-left,y=m.y-bottom;
                if(x<6||x>505||y<6||y>505)continue;
                for(int j=int(y)-5;j<=int(y)+5;j++)for(int i=int(x)-5;i<=int(x)+5;i++){
                    float a=(i-x)*m.dx+(j-y)*m.dy,b=abs((j-y)*m.dx-(i-x)*m.dy);
                    if(b>3.7 || abs(a-.28*b)>1.3)continue;
                    unsigned k=j*512+i;
                    unsigned value=abs(a-.28*b)<.55 || b>3.1?3:1;
                    page[k/16]|=value<<(2*(k%16));
                }
            }
            dirty=false;
        }
        gpu.trackOffset={float(center.x-left),float(center.y-bottom),1,0};
        gpu.trackPage=page;
    }
} treads;

