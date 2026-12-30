// Reproducible listening fixture. Prescribe propulsion and density, and
// exercise the actual lunar airlock controller and cockpit capture path.
inline int rocketPreview(fs::path dir){
    if(fs::exists(dir))throw runtime_error("Choose a new rocket preview directory");
    World world;Camera entry;entry.enter(placeIndex("runway"),world,0);
    fleet::Session s("Raceta",entry,world);
    auto bank=make_shared<Bank>();bank->load(s.type);
    if(!bank->rocket || !s.model.raceta)throw runtime_error("Rocket definition");
    fs::create_directories(dir);
    for(string view:{"cabin","exterior","airlock"}){
        bool lock=view=="airlock",inside=view!="exterior";
        Mixer mixer;Track track;vector<int16_t> pcm;
        double peak=0,energy=0,coast=0,jets=0;
        if(lock){
            s.origin.planet=Body::Moon;
            s.clearanceM=s.lever=0;s.vehicle.body.velocity={};
            s.walking=true;s.rig->seat.x=-12;
            s.chamber=s.cabinKpa=101.3;
        }
        int blocks=lock?5200:1900;
        for(int i=0;i<blocks;i++){
            double sec=.01*i;
            if(lock){
                if(i==100 || i==3700){
                    if(!s.lockAction('P'))throw runtime_error("Airlock pressure command");
                }
                if(i==1400 || i==2500){
                    if(!s.lockAction('C'))throw runtime_error("Airlock door command");
                }
                s.mechanisms(.01);
            }
            s.vehicle.spool=!lock && i>=200 && i<1200?.25+.75*sat((sec-2)/3):0;
            s.wash=!lock && i>=100 && i<500?.48:0;
            s.rcsLoad=!lock && ((i>=1450 && i<1470)||(i>=1530 && i<1560))?.85:0;
            s.translationLoad=!lock && i>=1640 && i<1680?.6:0;
            auto x=capture(s);
            if(!lock)x.gas=sat((10-sec)/4);
            x.trueSpeed=x.airspeed=x.wind=x.roll=x.compression=0;
            auto t=track.hear({sec,340,{},{},X,x},{},{},Y,inside);
            t.bank=bank;
            float b[block*2];mixer.mix({t},b,.65);
            for(float y:b){
                peak=max(peak,abs(double(y)));
                if(i>=1050 && i<1150)energy+=y*y;
                if(i>=1300 && i<1400)coast+=y*y;
                if(i>=1450 && i<1470)jets+=y*y;
                pcm.push_back(int16_t(y*32000*sat(min(i,blocks-1-i)/15.)));
            }
        }
        cout<<view<<" peak "<<peak<<" vacuum power "<<energy<<" coast "<<coast<<" jets "<<jets<<endl;
        if(!isfinite(peak)||peak<.01 || peak>.97)throw runtime_error("Rocket levels");
        if(!inside && energy+coast+jets>1e-8)throw runtime_error("Vacuum leakage");
        if(inside && !lock && (energy<coast*3 || coast<=0 || jets<coast*.3))throw runtime_error("Cabin cues");
        if(lock && (s.cycling || !s.sealed() || !s.equal(s.cabinKpa)))throw runtime_error("Lock cycle");
        ofstream wav(dir/(view+".wav"),ios::binary);
        auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
        uint32_t bytes=uint32_t(pcm.size()*2);
        wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
        put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
        wav.write("data",4);put(bytes);wav.write((char*)pcm.data(),bytes);
        wav.close();if(!wav)return 1;
    }
    return 0;
}

inline void testRocketSound(){
    auto bank=make_shared<Bank>();bank->load("Raceta");
    if(!bank->rocket || bank->motor)throw runtime_error("Unexpected legacy rocket motors");
    auto energy=[&](RocketState r,double gas,bool cabin){
        Mixer m;Track track;State x;x.rocket=r;x.gas=gas;
        double sum=0;
        for(int i=0;i<60;i++){
            auto t=track.hear({.01*i,340,{},{},X,x},{},{},Y,cabin);
            t.bank=bank;float out[block*2];m.mix({t},out,.65);
            if(i>=10)for(float y:out)sum+=y*y;
        }
        return sum;
    };
    RocketState x;x.main=1;x.inside=1;
    double air=energy(x,1,false),thin=energy(x,.2,false);
    if(!(air>thin && thin>0 && energy(x,0,false)==0 && energy(x,0,true)>0))
        throw runtime_error("Rocket atmospheric transition");
    x={};x.pumping=true;x.proximity=1;
    double pump=energy(x,0,true);
    x.pressure=1;
    double vent=energy(x,0,true);
    x.proximity=0;
    if(!(pump>0 && vent>pump*2 && energy(x,0,true)<vent*.25 && energy(x,1,false)==0))
        throw runtime_error("Pressure or airlock isolation");
    x={};x.main=1;
    RocketVoice voice;Target t;t.bank=bank;t.cabin=true;t.x.rocket=x;
    float mono[block]{};voice.render({},t,mono);
    if(voice.start==0)throw runtime_error("Rocket ignition");
    t.x.rocket={};voice.render(x,t,mono);
    if(voice.stop==0)throw runtime_error("Rocket cutoff");
    x={};x.door[1]=.9f;t.x.rocket.door[1]=1;voice.render(x,t,mono);
    if(voice.seal==0)throw runtime_error("Ramp door stop");
}
