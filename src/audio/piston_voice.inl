// Included in simsound after Target. The engine owns its phases even when both
// governors hold identical RPM. A change in RPM alters rate, never phase.
struct PistonVoice {
    double crank=0,blade=0,compressor=0,rpm=0,fire=0,load=0,boost=0,starter=0;
    double turboSpeed=0,grain=0,flutter=0,bedPos=0,throat=0;
    unsigned seed=0;
    void render(const MotorState &m,const Target &t,bool turbo,double scale,
                float *mono,float *difference){
        if(!seed){
            seed=m.pan<0?3217:5281;
            rpm=m.rpm;
            if(m.pan>0){crank=.023;blade=.17;compressor=.19;}
        }
        double dt=t.doppler/rate;
        double pan=t.cabin?.52*m.pan:0;
        double aft=t.cabin?lerp(.92,.72,t.seal):.68+.57*t.rear;
        double intake=t.cabin?lerp(.91,1.12,t.seal):1.14-.56*t.rear;
        double targetBoost=m.boost*m.firing;
        double targetTurbo=sat(.24*m.norm+.42*m.load+.34*targetBoost)*m.firing;
        const auto &bed=t.bank->pistonBed;
        bool recorded=!turbo&&!bed.data.empty();
        auto advance=[](double &phase,double delta){
            phase+=delta;phase-=floor(phase);
            return phase*2*pi;
        };
        for(int i=0;i<block;i++){
            rpm+=.003*(m.rpm-rpm);
            fire+=.002*(m.firing-fire);
            load+=.0007*(m.load-load);
            boost+=.00055*(targetBoost-boost);
            starter+=.001*(double(m.starter)-starter);
            // Exhaust-driven spool lags throttle changes. The geared blower
            // follows the crank immediately. Frequencies are artistic tuning.
            turboSpeed+=(targetTurbo>turboSpeed?.000065:.00004)*(targetTurbo-turboSpeed);
            double shaft=rpm/60;
            double angle=advance(crank,shaft*dt);
            double prop=advance(blade,shaft*m.bladeOrder*dt);
            double spinning=sat(rpm/480);
            seed=1664525*seed+1013904223;
            grain+=.19*((seed>>8)/8388608.-1-grain);
            throat+=.058*(grain-throat);
            flutter+=.0012*(grain-flutter);
            double tone=turbo?360+1420*turboSpeed:shaft*21.5;
            double whine=advance(compressor,tone*(1+.18*flutter)*dt);
            // Six firings per revolution. A weaker third order preserves
            // the two exhaust banks and keeps a steady note at synchronism.
            double bank=sin(3*angle),pulse=sin(6*angle);
            double bark=.5+.5*pulse;
            bark*=bark;
            // Narrow pressure bursts over the bank note. Vary their strength,
            // never their timing, so equal RPM stays synchronized.
            double exhaust=.54*bank+.42*pulse+.13*sin(12*angle)
                          +(.65+load)*throat*(.56+(turbo?.86:1.65)*bark);
            double y=fire*spinning*aft*(turbo?.78:recorded?.48:.95)*(.10+.20*load)*exhaust
                    *(1+flutter*(2.8-1.6*load));
            if(recorded && fire*spinning>.00001){
                // The long recorded loop carries the exhaust texture. Limit
                // resampling so its high harmonics don't race up the scale.
                double pitch=clamp(.49+rpm/4200.,.55,1.28);
                y+=bed.sample(bedPos,pitch*t.doppler)*fire*spinning*aft*(.40+.62*load);
            }
            y+=spinning*(.046+.075*fire*load)*(sin(prop)+.37*sin(2*prop)+.13*grain);
            double air=turbo?.006*turboSpeed*turboSpeed:.009*spinning*fire*boost;
            y+=intake*air*(sin(whine)+.35*grain);
            y+=starter*(.13*grain+.065*sin(14*angle));
            mono[i]+=float(scale*y);
            difference[i]+=float(scale*pan*y);
        }
    }
};
