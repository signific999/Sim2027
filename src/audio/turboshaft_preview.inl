// The runway sequence uses the live starter, transmission, governor, rotor
// loads and coast-down. Both perspectives receive the same physics frames.
inline int shaftPreview(fs::path dir,bool piston=false){
    if(fs::exists(dir))throw runtime_error("Choose a new shaft preview directory");
    World world;Camera entry;entry.enter(placeIndex("runway"),world,0);
    fleet::Session s(piston?"R44":"AH64",entry,world);
    auto &r=*s.rig;auto &h=r.heli;
    auto bank=make_shared<Bank>();bank->load(s.type);
    if(h.running || h.hubs.size()!=2 || (piston?!bank->r44:!bank->twinShaft||h.shafts.size()!=2))
        throw runtime_error("Expected a cold helicopter with main and tail rotors");
    fs::create_directories(dir);
    array<Mixer,2> mixers;
    array<ofstream,2> audio;
    for(int j=0;j<2;j++){
        audio[j].open(dir/(j?"exterior.wav":"cockpit.wav"),ios::binary);
        audio[j].seekp(44);
    }
    bool lit=false;
    double peakLoad=0,coast=0;
    int cutoff=piston?10600:6200;
    for(int i=0;i<(piston?90000:36000);i++){
        double sec=i*.01;
        if(i==200)h.startKeyDown(true);
        h.updateStarter(s.u.throttle);
        if(h.running)h.startKeyDown(false);
        if(piston){
            if(i==800)h.toggleClutch();
            s.u.throttle=.32*sat((sec-80)/4)*sat((91-sec)/4);
            if(i==9500)h.command=0;
            if(i==cutoff)h.running=false;
        }else{
            s.u.throttle=.53*sat((sec-44)/4)*sat((55-sec)/4);
            if(i==5700)r.engines[1].enabled=false;
            if(i==cutoff)r.engines[0].enabled=false;
        }
        s.advance(.01,world);
        auto x=capture(s);
        if(i%500==0 || lit!=x.firing)
            cout<<sec<<" s, RPM "<<x.rpm<<" main Hz "<<x.blade<<" tail Hz "<<x.tailHz
                <<" load "<<x.load<<" firing "<<x.firing<<" overrun "<<x.overrun<<endl;
        lit=x.firing;
        if(i==(piston?7900:4300) && (!x.firing || abs(x.blade-(piston?12.83:19.28))>.4 ||
           abs(x.tailHz-(piston?69.36:94))>2))
            throw runtime_error("Rotor passage rates");
        if(piston && i==9600 && (x.overrun<.1 || !x.firing))throw runtime_error("Missing engine unload");
        if(!piston && i==5800 && (!x.motors[0].firing || x.motors[1].firing))
            throw runtime_error("Shaft isolation");
        peakLoad=max(peakLoad,x.load);
        if(i==cutoff+100 && (x.firing || x.blade<=0))throw runtime_error("Missing unloaded coast");
        if(i==cutoff+100)coast=x.rpm;
        for(int view=0;view<2;view++){
            Target t;t.bank=bank;t.x=x;t.gain=.85;t.cabin=view==0;t.rear=view?.86:.5;
            if(t.cabin){
                if(piston)t.insulate(*bank,0);
                else t.exposeSide(r.views.at(r.view).openSide);
            }
            float samples[block*2];mixers[view].mix({t},samples,.65);
            int16_t pcm[block*2];
            for(int j=0;j<block*2;j++){
                if(!isfinite(samples[j]) || abs(samples[j])>.995)throw runtime_error("Rotor preview overload");
                pcm[j]=int16_t(samples[j]*32000);
            }
            audio[view].write((char*)pcm,sizeof pcm);
        }
        if(i>cutoff+2300 && x.rpm<5){
            cout<<"End of rundown at "<<sec<<" s, shaft RPM "<<x.rpm<<endl;
            break;
        }
    }
    if(peakLoad<.1 || coast<=0 || h.rpm>=5)throw runtime_error("Rotor load or coast-down");
    for(int view=0;view<2;view++){
        auto &wav=audio[view];
        uint32_t bytes=uint32_t(wav.tellp())-44;
        wav.seekp(0);
        auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
        wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
        put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
        wav.write("data",4);put(bytes);
        wav.close();if(!wav)return 1;
    }
    return 0;
}

inline void testTurboshaftSound(){
    auto bank=make_shared<Bank>();bank->load("AH64");
    if(!bank->twinShaft || bank->shaftStart.data.empty() || bank->shutdown.data.empty() ||
       count_if(bank->layers.begin(),bank->layers.end(),[](auto &l){return l.mainRotor;})!=1)
        throw runtime_error("Missing turboshaft bank");
    Target t;t.bank=bank;t.cabin=true;t.gain=.85;t.exposeSide(1);
    auto &x=t.x;x.rotor=true;x.firing=false;x.count=2;
    Mixer mixer;
    auto energy=[&](int blocks){
        double total=0;
        for(int i=0;i<blocks;i++){
            float samples[block*2];mixer.mix({t},samples,.65);
            if(i>=blocks/2)for(float y:samples)total+=y*y;
        }
        return total/blocks;
    };
    if(energy(30)>1.e-9)throw runtime_error("Cold shaft sound");
    x.starter=true;
    if(energy(50)<.01)throw runtime_error("Starter audio");
    x.starter=false;
    if(energy(100)>1.e-8)throw runtime_error("Aborted startup");
    x.rpm=6000;x.norm=1;x.blade=19.28;x.tailHz=94;
    x.firing=true;
    for(auto &m:x.motors){m.rpm=6000;m.norm=1;m.firing=1;m.load=.4;}
    double idle=energy(100);
    x.load=.9;x.tailLoad=.65;x.nearGround=.8;
    if(energy(100)<idle*1.1)throw runtime_error("Rotor load response");
    x.motors[0]={};energy(2);
    auto &v=mixer.voices.front();
    if(v.shafts.stop[0]<0 || v.shafts.stop[1]>=0)throw runtime_error("Shaft shutdown selection");
    x.motors[1]={};x.firing=false;
    if(energy(1800)<.01 || v.shafts.stop[1]>=0)throw runtime_error("Rotor freewheel or repeated shutdown");
    x={};x.rotor=true;x.firing=false;
    if(energy(150)>1.e-8)throw runtime_error("Stopped rotor audio");
}
