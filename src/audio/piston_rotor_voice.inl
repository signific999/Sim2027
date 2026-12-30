// Crank and hub speeds can differ. Engine pitch may fall towards
// idle on a throttle chop, while both rotors always follow hub speed.
struct PistonRotorVoice {
    double cycle=0,main=0,tail=0,fire=0,starter=0,catchLevel=0;
    double load=0,speed=0,effort=0,tailLoad=0,ground=0,pressure=0;
    double grain=0,body=0,slow=0,flutter=0;
    double overrun=0;
    unsigned seed=7331;

    // Filter once per audio block. Both the sample and the exhaust pulses
    // use the same unloading transient. Never pitch the rotor down with it.
    void updateDrive(const State &x){
        if(x.firing){
            double tau=x.overrun>overrun?.32:.18;
            overrun+=(x.overrun-overrun)*(1-exp(-double(block)/(rate*tau)));
        }else if(x.starter || x.rpm<1)overrun=0;
    }
    void render(const State &prev,const Target &t,float *mono){
        auto &x=t.x;
        if(!prev.firing && x.firing && x.engineSpeed()>0)catchLevel=1;
        double dt=t.doppler/rate;
        double drive=sat(.57*x.power+.43*x.torque)*(1-overrun);
        double engineHz=x.engineSpeed()*(1-overrun)*(2718./1632.)/120;
        double synthesis=!t.bank->layers.empty() && t.bank->layers.front().source==R44Engine?.15:1.;
        double travel=sat(x.trueSpeed/42);
        double forwardSlap=1+.36*travel+.72*x.vortex;
        for(int i=0;i<block;i++){
            seed=1664525*seed+1013904223;
            grain+=.15*((seed>>8)/8388608.-1-grain);
            body+=.037*(grain-body);
            slow+=.008*(body-slow);
            flutter+=.0007*(grain-flutter);
            load+=.00055*(x.load-load);
            speed+=.001*(x.norm-speed);
            tailLoad+=.00055*(x.tailLoad-tailLoad);
            ground+=.00028*(x.load*x.nearGround-ground);
            effort+=.0006*(drive-effort);
            starter+=.001*(x.starter-starter);
            fire+=.001*((x.firing?sat(x.engineSpeed()/350):0)-fire);
            cycle+=dt*engineHz;cycle-=floor(cycle);
            main+=dt*x.blade;main-=floor(main);
            tail+=dt*x.tailHz;tail-=floor(tail);

            // Six exhaust events per two crank revolutions. Let the field
            // recording carry most of the high-frequency detail.
            double a=2*pi*cycle;
            double pulse=sin(6*a+.045*sin(a));
            double y=starter*(.22*body+.10*grain)*(.75+.25*pulse)
                    +catchLevel*(.92*body+.26*grain);
            catchLevel*=.99982;
            double exhaust=.61*pulse+.21*sin(12*a-.4)+.31*sin(3*a)
                          +body*(.85+.54*pulse);
            y+=fire*synthesis*(.073+.105*effort+.046*load+.095*(1-speed))*(1+.10*cos(a)+1.8*flutter)*exhaust;

            // A broad low pulse with a shorter noisy edge, continuous at wrap.
            double lobe=.5+.5*cos(2*pi*main);
            // A wide single crest keeps the twice-passage harmonic subdued.
            double thump=.78*(lobe-.5)+.22*(lobe*lobe-.375);
            pressure+=.004*(thump-pressure);
            double slap=(.21+.63*load)*forwardSlap;
            double rotor=slap*((thump-pressure)*(.94+2*flutter)+lobe*(.34*grain+.63*body))
                        +ground*(1.24*slow+.24*body)*(1+8*flutter);
            double tailPulse=cos(2*pi*tail);
            rotor+=(.024+.075*tailLoad)*(.42+t.rear)*(.13*tailPulse+(grain-body)*(.65+.35*tailPulse));
            mono[i]+=float(y+speed*x.gas*rotor);
        }
    }
};
