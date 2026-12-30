// One transmission, independent turbine cutoffs. Rotor motion may continue
// without either source of power. All clocks follow the received emission.
struct TurboshaftVoice {
    double start=-1,starterGain=0,light=0,shaft=0,main=0,tail=0;
    double mid=0,low=0,deep=0,slow=0,speed=0,load=0,tailLoad=0,wash=0,torque=0;
    double pressure=0,enclosure=0,opening=0;
    array<double,2> stop{-1,-1},stopGain{};
    bool starting=false;
    unsigned random=712389;

    static double once(const Clip &clip,double &cursor,double pitch){
        if(cursor<0 || clip.data.empty())return 0;
        double pos=cursor;
        double sample=clip.sample(cursor,pitch);
        if(cursor<pos)cursor=-1;
        return sample;
    }
    void render(const State &prev,const Target &t,float *mono,float *difference){
        const auto &x=t.x;
        auto &bank=*t.bank;
        if(x.starter&&!starting)start=0;
        starting=x.starter!=0;
        double drive=0;
        for(size_t j=0;j<2;j++){
            auto &m=x.motors[j];
            drive+=.5*m.load;
            if(m.firing && !prev.motors[j].firing)light=1;
            if(!m.firing && prev.motors[j].firing){
                stop[j]=0;
                stopGain[j]=.32*prev.norm;
            }
        }
        // Match the recorded starter to the shared gearbox run-up. An
        // interrupted start fades immediately and never fires a shutdown.
        double dt=t.doppler/rate;
        double turbulence=x.gas*x.load*x.nearGround;
        double advance=sat(x.trueSpeed/54);
        double starterTarget=x.starter?.58:0;
        for(int i=0;i<block;i++){
            random=1664525*random+1013904223;
            double white=(random>>8)/8388608.-1;
            mid+=.16*(white-mid);
            low+=.035*(mid-low);
            deep+=.009*(low-deep);
            slow+=.0008*(white-slow);
            starterGain+=.00055*(starterTarget-starterGain);
            speed+=.001*(x.norm-speed);
            load+=.00045*(x.load-load);
            tailLoad+=.00045*(x.tailLoad-tailLoad);
            wash+=.00022*(turbulence-wash);
            torque+=.00038*(drive-torque);
            double y=starterGain*(once(bank.shaftStart,start,.61*t.doppler)+.26*mid)
                    +light*(.92*low+1.25*deep);
            light*=.99986;
            for(size_t j=0;j<2;j++){
                stopGain[j]*=x.motors[j].firing?.999:1.;
                y+=stopGain[j]*once(bank.shutdown,stop[j],t.doppler*(j?.976:1.));
            }
            main+=dt*x.blade;main-=floor(main);
            tail+=dt*x.tailHz;tail-=floor(tail);
            shaft+=dt*x.rpm/60;shaft-=floor(shaft);
            // Smooth zero-mean pressure pulse at each blade passage. More
            // modulation as the advancing blade sees higher relative flow.
            double lobe=.5+.5*cos(2*pi*main);
            lobe*=lobe;lobe*=lobe;
            double thump=lobe*lobe-.196380615234375;
            // Attenuate the infrasonic fundamental during coast-down while
            // keeping the faster blade edges and their audible harmonics.
            pressure+=.005*(thump-pressure);
            double slap=(.12+.55*load)*(1+.45*advance);
            y+=x.gas*speed*slap*((thump-pressure)*(1.08+1.2*low+2*slow)+lobe*.38*mid);
            double tailPulse=cos(2*pi*tail);
            y+=x.gas*speed*(.045+.12*tailLoad)*(.3+1.1*t.rear)
               *(tailPulse*.34+(mid-low)*(.58+.42*tailPulse));
            y+=speed*wash*(deep*1.85+low*.32)*(1+9*slow);
            // Structure-borne transmission texture follows torque even at
            // constant governed RPM. Keep the shaft tone under the recording.
            double mesh=sin(2*pi*shaft);
            y+=speed*(t.cabin?.92:.30)*(.19+.81*torque)
               *(.25*(mid-low)*(.72+.28*mesh)+.038*mesh);
            mono[i]+=float(y);
            // Pass more outside detail through the open side while keeping
            // the low-frequency structure-borne sound near the center.
            enclosure+=.036*(mono[i]-enclosure);
            opening+=.001*(t.openSide-opening);
            difference[i]+=float(.15*opening*(mono[i]-enclosure));
        }
    }
};
