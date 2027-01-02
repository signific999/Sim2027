// Simulation-side sound snapshot. Keep the launch/impact transients even
// when the flight disappears before the wavefront reaches the listener.
struct StoreFrame {
    struct Source {
        uint64_t key=0;
        int kind=0;
        bool radar=false;
        double gain=0,pan=0,cutoff=0,pitch=1;
    };
    array<Source,48> sources{}; // 32 retained events, up to 16 moving motors
    size_t count=0;
    void add(uint64_t key,int kind,bool radar,V ray,V relative,V right,bool cabin,double age){
        if(count==sources.size())return;
        double distance=ray.length();
        if(kind!=3){
            double heard=age-distance/340.;
            if(heard<0 || heard>(kind==0?.6:2.4))return;
        }else if(age<.2||age>=3||distance>2000)return;
        auto dir=ray.unit();
        double range=kind==0?45.:kind==3?80.:190.;
        auto &s=sources[count++];
        s.key=key;s.kind=kind;s.radar=radar;
        s.gain=(cabin?.56:1.)*range/(range+distance);
        s.pan=clamp(dir.dot(right),-1.,1.)*(cabin?.55:.95);
        s.cutoff=(cabin?.16:.85)/(1.+distance/500);
        if(kind==3)s.pitch=clamp(340./max(1.,340.+relative.dot(dir)),.45,1.85);
    }
};

struct StoreMixer {
    struct Voice {
        uint64_t key=0;
        unsigned seed=0;
        double age=0,phase=0,low=0,mid=0,filtered=0,left=0,right=0;
        const StoreFrame::Source *source=nullptr;
    };
    array<Voice,48> voices{};
    void render(const StoreFrame &frame,float *out){
        // Resolve by event or station identity, independent of list erasures.
        for(auto &v:voices)v.source=nullptr;
        for(size_t i=0;i<frame.count;i++){
            auto &s=frame.sources[i];
            auto it=find_if(voices.begin(),voices.end(),[&](auto &v){return v.key==s.key;});
            if(it==voices.end())it=find_if(voices.begin(),voices.end(),[](auto &v){return !v.key;});
            if(it==voices.end())continue;
            if(!it->key){it->key=s.key;it->seed=unsigned(s.key)*7919u+37u;}
            it->source=&s;
        }
        for(auto &v:voices){
            if(!v.key)continue;
            auto *s=v.source;
            if(!s){
                // Short release ramp on motor cutoff, impact or view change.
                for(int i=0;i<block;i++){
                    v.filtered*=.975;
                    out[2*i]+=float(v.left*v.filtered);
                    out[2*i+1]+=float(v.right*v.filtered);
                }
                v={};continue;
            }
            double duration=s->kind==0?.6:s->kind==3?3.:2.4;
            double l=s->gain*sqrt(.5-.5*s->pan),r=s->gain*sqrt(.5+.5*s->pan);
            for(int i=0;i<block&&v.age<duration;i++,v.age+=1./rate){
                v.seed=v.seed*1664525u+1013904223u;
                double noise=double(v.seed)/2147483648.-1.;
                v.low+=.016*(noise-v.low);
                v.mid+=.26*(noise-v.mid);
                double t=v.age,x;
                if(s->kind==0){
                    // Rack clunk and a short, bright trailing hiss.
                    x=(.44*sin(2*pi*(s->radar?104:144)*t)+.67*v.mid)*exp(-38*t)
                        +.25*noise*exp(-8*t);
                }else if(s->kind==3){
                    // Moving motor, with pitch and combustion flutter.
                    v.phase+=s->pitch*(s->radar?137:180)/rate;
                    x=(.32*v.mid+.68*v.low+.046*sin(2*pi*v.phase))*(1+.19*sin(2*pi*13*t));
                }else{
                    // A short crack, falling pressure thump and diffuse tail.
                    double bass=s->radar?43:58;
                    double thump=sin(2*pi*(bass*t+1.8*(1-exp(-35*t))));
                    x=(.65*thump+v.mid)*exp(-13*t)+1.6*v.low*exp(-2.6*t);
                    if(s->kind==2)x=.68*x+.44*(v.mid-v.low)*sat(t*18)*exp(-2.8*t);
                    else x+=.46*noise*exp(-52*t);
                }
                v.filtered+=s->cutoff*(x*sat((duration-t)*60)-v.filtered);
                v.left+=.024*(l-v.left);v.right+=.024*(r-v.right);
                out[2*i]+=float(v.left*v.filtered);
                out[2*i+1]+=float(v.right*v.filtered);
            }
        }
    }
};
