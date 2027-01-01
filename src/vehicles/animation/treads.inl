// Session-local tread history, rasterized in a world-aligned 5 cm grid.
// Rebuild only on movement across a grid cell or a newly deposited tread.
struct Treads {
    struct Mark {float x,y,dx,dy;bool boot=false;};
    vector<Mark> marks;
    map<pair<size_t,size_t>,V> previous;
    size_t cursor=0;
    Camera origin;
    bool dirty=true;
    int left=0,bottom=0;
    vector<unsigned> page;
    // Alternate soles at walking stride intervals. Accumulate distance,
    // not frames, so headset refresh does not affect the trail.
    double stride=0;
    bool leftBoot=false;
    void record(Mark m){
        if(marks.size()<16384)marks.push_back(m);
        else {marks[cursor]=m;cursor=(cursor+1)%marks.size();}
        dirty=true;
    }
    void walk(const Camera &a,const Camera &b){
        if(a.planet!=b.planet || (a.planet!=Body::Moon && a.planet!=Body::Mars))return;
        auto travel=delta(a,b);
        double len=hypot(travel.x,travel.y);
        if(len<1e-6 || len>2)return;
        if((marks.empty() && previous.empty()) || origin.planet!=a.planet || delta(origin,a).length()>15000){
            *this={};origin=a;
        }
        auto start=delta(origin,a);
        auto dir=travel*(1/len);
        for(double step=.64-stride;step<=len;step+=.64){
            double side=leftBoot?-.11:.11;
            leftBoot=!leftBoot;
            record({float(20*(start.x+dir.x*step-dir.y*side)),
                    float(20*(start.y+dir.y*step+dir.x*side)),float(dir.x),float(dir.y),true});
        }
        stride=fmod(stride+len,.64);
    }
    // Record radial scours only on a new landing or after substantial
    // drift. Repeated hovering must not evict the entire trail history.
    map<size_t,V> washCenters;
    void scour(size_t id,const Camera &at,double intensity){
        if(at.planet!=Body::Moon && at.planet!=Body::Mars)return;
        if(intensity<.12){washCenters.erase(id);return;}
        if(intensity<.4)return;
        if((marks.empty() && previous.empty()) || origin.planet!=at.planet || delta(origin,at).length()>15000){
            *this={};origin=at;
        }
        V center=delta(origin,at);
        auto known=washCenters.find(id);
        if(known!=washCenters.end() && (known->second-center).length()<3)return;
        washCenters[id]=center;
        for(int ray=0;ray<48;++ray){
            double a=ray*2.399963;
            float x=float(cos(a)),y=float(sin(a));
            double start=2.1+.6*sin(a*3.7);
            for(int j=0;j<8;++j){
                double r=start+j*.12;
                record({float(20*(center.x+r*x)),float(20*(center.y+r*y)),x,y});
            }
        }
    }
    void deposit(size_t id,const Session &s){
        if(!s.vehicle.manualCar || s.origin.planet==Body::Earth)return;
        if((marks.empty() && previous.empty()) || origin.planet!=s.origin.planet){*this={};origin=s.origin;}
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
                record(m);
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
                    if(m.boot){
                        // 32 x 14 cm sole with a tapered toe, heel and lug bands.
                        if(b>1.4 || a*a*.093+b*b*.36>1 || (a<-.4 && a>-.95))continue;
                    }else if(b>3.7 || abs(a-.28*b)>1.3)continue;
                    unsigned k=j*512+i;
                    unsigned value=m.boot?(abs(a)>1.8 || b>1 || abs(a)<.45?3:2):
                        (abs(a-.28*b)<.55 || b>3.1?3:1);
                    page[k/16]|=value<<(2*(k%16));
                }
            }
            dirty=false;
        }
        gpu.trackOffset={float(center.x-left),float(center.y-bottom),1,0};
        gpu.trackPage=page;
    }
} treads;

