// All times are measured in audio samples. Pressure, load and position
// originate in the flight computer, independent of the display frame rate.
struct RocketVoice {
    double cursor=0,power=0,jet=0,start=0,stop=0,valve=0;
    double slow=0,mid=0,fast=0,sub=0,ring=0,fan=0,pump=0,hiss=0,seal=0,drive=0;
    int hold=0;
    unsigned rng=78911;
    void render(const RocketState &old,const Target &t,float *mono){
        auto &r=t.x.rocket;
        auto &clip=t.bank->exhaust;
        double thrust=sqrt(sat(r.main+.64*r.lift));
        auto firing=[](float v){return v>.008f;};
        if(firing(r.main) && !firing(old.main)){start=1;cursor=0;}
        if(!firing(r.main) && firing(old.main))stop=power;
        if(r.jets>.025 && old.jets<=.025)valve=sqrt(r.jets);
        for(int j=0;j<3;j++){
            double position=r.door[j];
            if(position==old.door[j])continue;
            if(position==0 || position==1){
                seal=position==0?1.:.65;
            }else hold=rate/12;
        }
        double nearLock=.26+.74*r.proximity;
        // Track::hear already attenuates exterior sound with atmospheric density.
        double air=t.cabin?.24*t.x.gas:.75+.55*t.rear;
        double pitch=(.72+.30*thrust+.08*r.lift)*t.doppler;
        double flow=sqrt(r.pressure);
        for(int i=0;i<block;i++){
            rng=rng*1664525u+1013904223u;
            double noise=double(rng)/2147483648.-1;
            fast+=.45*(noise-fast);mid+=.09*(fast-mid);
            slow+=.018*(mid-slow);sub+=.003*(slow-sub);
            double hull=slow-sub;
            power+=(thrust-power)*(thrust>power?.00028:.0014);
            jet+=.002*(sqrt(r.jets)-jet);
            double recorded=power>.00001 && !clip.data.empty()?clip.sample(cursor,pitch):0.;
            double exhaust=power*(.86*recorded+1.45*hull+.58*mid+.12*fast);
            double transient=start*(2.8*hull+.29*fast)+stop*(1.7*hull+.17*mid);
            double maneuver=jet*(.25*(fast-mid)+.32*mid)+valve*.19*noise;
            double y=air*(exhaust+transient+maneuver);
            if(t.cabin){
                // A separate solid path survives loss of external air.
                ring+=2*pi*42/rate;if(ring>=2*pi)ring-=2*pi;
                fan+=2*pi*91/rate;if(fan>=2*pi)fan-=2*pi;
                pump+=.001*((r.pumping?1.:0.)-pump);
                hiss+=.001*(flow-hiss);
                drive+=.001*((hold>0?1.:0.)-drive);
                y+=power*(1.7*hull+.29*mid+.026*sin(ring))+.68*transient+.51*maneuver;
                y+=r.inside*(.089*(mid-slow)+.009*sin(fan)+.004*sin(2*fan));
                y+=nearLock*(pump*(.032*sin(fan-ring)+.14*mid)+hiss*.43*(fast-slow)
                    +drive*(.18*mid+.041*sin(2*fan-ring))+seal*(.35*fast+1.7*hull));
            }
            if(hold>0)--hold;
            start*=.99976;stop*=.99987;valve*=.998;seal*=.99924;
            mono[i]+=float(y);
        }
    }
};
