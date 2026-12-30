// A single starter recording follows the simulated start. The canopy motor
// has a short release to bridge repeated audio blocks between physics frames.
struct JetAccessories {
    double cursor=0,drive=0,motor=0,click=0,lock=0,phase=0,low=0,mid=0,vent=0;
    unsigned seed=797;
    int hold=0;
    void render(const State &prev,const Target &t,float *mono,double running){
        auto &x=t.x;
        auto &clip=t.bank->jetStarter;
        if(x.jetStart>=0 && clip.hz>0 && (prev.jetStart<0 || abs(cursor/clip.hz-x.jetStart)>.18))
            cursor=x.jetStart*clip.hz;
        double delta=x.canopyTravel-prev.canopyTravel;
        if(t.bank->poweredCanopy && abs(delta)>1e-6){
            if(prev.canopyTravel==0)click=1;
            if(x.canopyTravel==0 || x.canopyTravel==1){
                hold=0;
                lock=x.canopyTravel==0?1.:.45;
                click=x.canopyTravel==0?.95:.22;
            }else{
                hold=rate/16;
                drive=delta>0?1.:.84;
            }
        }
        double cabin=t.cabin?1.:.34;
        double startGain=lerp(.86,.63,t.cabin?t.seal:0.);
        for(int i=0;i<block;i++){
            seed=1664525u*seed+1013904223u;
            double white=double(seed)/2147483648.-1;
            mid+=.23*(white-mid);low+=.034*(mid-low);
            double y=0;
            if(x.jetStart>=0){
                if(cursor+1<clip.data.size()){
                    auto j=size_t(cursor);
                    y+=startGain*lerp(double(clip.data[j]),double(clip.data[j+1]),cursor-j);
                    cursor+=clip.hz/rate;
                }else if(clip.data.empty())
                    y+=.27*(mid-low)*sat(x.jetStart)*sat((24-x.jetStart)/6);
            }
            if(t.bank->poweredCanopy){
                motor+=.00085*((hold?drive:0.)-motor);
                if(hold)--hold;
                phase+=(105+50*motor+5*low)*t.doppler/rate;phase-=floor(phase);
                double angle=2*pi*phase;
                y+=cabin*(motor*(.025*sin(angle)+.012*sin(3*angle)+.14*mid+.21*low)
                         +click*(.29*white+.28*mid)+lock*(1.8*low+.17*mid));
                click*=.997;lock*=.99926;
                vent+=.00035*(running-vent);
                if(t.cabin)y+=vent*(.06+.05*t.seal)*(mid-low);
            }
            mono[i]+=float(y);
        }
    }
};
