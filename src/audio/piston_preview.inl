// Test with the real pressure schedule but prescribed crank speeds, so the
// two mixes receive identical inputs and the beat frequency is repeatable.
int pistonPreview(fs::path dir){
    if(fs::exists(dir))throw runtime_error("Choose a new piston preview directory");
    fs::create_directories(dir);
    World world;Camera entry;entry.enter(placeIndex("runway"),world,0);
    for(string id:{"P51","P38"}){
        bool twin=id=="P38";
        fleet::Session s(id,entry,world);
        auto &r=*s.rig;
        auto &v=s.vehicle;
        auto env=s.environment();
        v.body.velocity=env.wind;
        if(r.engines.size()!=(twin?2:1))throw runtime_error("Unexpected piston count");
        auto bank=make_shared<Bank>();bank->load(s.type);
        auto profile=bank->piston;
        if(profile!=(twin?Bank::Piston::Turbo:Bank::Piston::Geared))throw runtime_error("Piston profile");
        for(string scene:{"before","after","gear","parked"}){
            bool original=scene=="before",gear=scene=="gear",parked=scene=="parked";
            bank->piston=original?Bank::Piston::Standard:profile;
            Mixer mix;
            int blocks=parked?1200:2000;
            if(gear||parked){
                for(auto &a:r.actuators)
                    if(a.name=="Canopy" || a.name==r.gearName)a.value=a.target=a.shut;
                v.body.velocity=env.wind+X*(gear?48.:0.);
            }
            vector<int16_t> pcm;pcm.reserve(blocks*block*2);
            for(int i=0;i<blocks;i++){
                double sec=i*.01;
                if(gear && (i==100 || i==1000))r.gear();
                if(parked && (i==150 || i==650))r.command("C","Canopy");
                if(gear||parked)r.animate(.01);
                for(auto &e:r.engines){
                    bool right=e.prop.disks.front().hub.y<0;
                    double power=sat((sec-2)/5);
                    if(gear||parked){
                        e.rpm=gear?2150:900;
                        e.throttle=gear?.52:.09;
                    }else if(twin){
                        // Split by 30 RPM (3 Hz firing beat), then synchronize.
                        double delta=30*sat((11-sec)/5);
                        double on=right?sat((13.5-sec)/1.25)+sat((sec-15)/1.25):sat((17.75-sec)/1.25);
                        e.rpm=(2400+(right?delta:0))*on;
                        e.throttle=.72*on;
                    }else{
                        e.rpm=850+1850*power-1700*sat((sec-16)/3.5);
                        e.throttle=.06+.94*power-.84*sat((sec-9)/.4)+.78*sat((sec-12)/1.5)-.85*sat((sec-16)/.6);
                    }
                    e.enabled=e.rpm>0;e.prop.mixture=1;
                }
                r.power(v,env,0);
                Target t;t.bank=bank;t.cabin=twin||parked||gear;t.gain=.85;t.rear=.82;
                if(t.cabin)t.insulate(*bank,parked?r.amount("Canopy"):0);
                t.x=capture(s);
                if(gear){
                    double duration=twin?8.:5.;
                    double want=sat((sec+.01-1)/duration)-sat((sec+.01-10)/duration);
                    if(abs(t.x.gear-want)>.001)throw runtime_error("Gear sound travel "+id);
                }
                if(parked && (t.x.wind>0 || (i==540 && t.opening!=1) || (i==1100 && t.opening!=0)))
                    throw runtime_error("Stationary canopy travel "+id);
                if(!i){
                    auto &a=t.x.motors[0];
                    if(!a.firing || abs(a.bladeOrder-(twin?1.5:1.916))>.001 ||
                       (twin && a.pan*t.x.motors[1].pan>=0))throw runtime_error("Piston telemetry");
                }
                float b[block*2];mix.mix({t},b,.65);
                for(float y:b)pcm.push_back(int16_t(y*32000*sat(min(i,blocks-1-i)/15.)));
            }
            ofstream wav(dir/(id+"-"+scene+".wav"),ios::binary);
            auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
            uint32_t bytes=uint32_t(pcm.size()*2);
            wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
            put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
            wav.write("data",4);put(bytes);wav.write((char*)pcm.data(),bytes);
            wav.close();if(!wav)return 1;
        }
    }
    return 0;
}

inline void testPistonSound(){
    {
        Target gear;gear.bank=make_shared<Bank>();gear.bank->load("P51");
        gear.cabin=true;gear.gain=1;
        Mixer mixer;float out[block*2];
        auto move=[&](double value){
            gear.x.gear=value;mixer.mix({gear},out,.65);
            return mixer.voices[0].stopCursor;
        };
        if(move(0)>=0 || move(.5)>=0 || move(.8)>=0 || move(.4)>=0 || move(0)<0)
            throw runtime_error("Interrupted gear transit");
        for(int i=0;i<100;i++)move(0);
        if(move(0)>=0 || move(.7)>=0 || move(1)<0)throw runtime_error("Gear stop timing");
        gear.x.canopyTravel=.1;gear.opening=.1;
        mixer.mix({gear},out,.65);
        if(mixer.voices[0].rush!=0 || mixer.voices[0].leak!=0)throw runtime_error("Parked canopy airflow");
    }
    Target t;t.cabin=true;t.gain=.85;
    t.bank=make_shared<Bank>();t.bank->piston=Bank::Piston::Turbo;
    t.x.count=2;
    t.x.motors[0]={2400,.8,.8,0,1,.6f,.8f,1.5f,-1};
    t.x.motors[1]={2430,.81,.8,0,1,.6f,.8f,1.5f,1};
    Mixer mix;
    auto run=[&](int frames){
        array<double,2> energy{};
        for(int n=0;n<frames;n++){
            float b[block*2];mix.mix({t},b,.65);
            if(n>=frames/2)for(int i=0;i<2*block;i++)energy[i%2]+=b[i]*b[i];
        }
        return energy;
    };
    run(100);
    auto &p=mix.voices[0].pistons;
    auto phaseDifference=[&](){return remainder(p[1].crank-p[0].crank,1.);};
    if(abs(abs(phaseDifference())-.477)>.0001)throw runtime_error("Twin firing beat");
    t.x.motors[1].rpm=2400;run(50);
    double difference=phaseDifference();run(100);
    if(abs(phaseDifference()-difference)>1.e-6)throw runtime_error("Synchronized RPM drift");
    t.x.motors[1]={};
    auto left=run(180);
    if(left[0]<left[1]*4 || !left[0])throw runtime_error("Left engine isolation");
    t.x.motors[0].firing=0;t.x.motors[0].load=0;
    auto windmill=run(200);
    if(!(windmill[0]>0 && windmill[0]<left[0]))throw runtime_error("Windmilling prop");
    t.x.motors[0]={};
    auto stopped=run(300);
    if(stopped[0]+stopped[1]>.0001)throw runtime_error("Piston shutdown");
    t.bank=make_shared<Bank>();t.bank->piston=Bank::Piston::Geared;
    t.x.count=1;t.x.motors[0]={2700,.9,.1,0,1,0,.1f,1.916f};
    auto low=run(80);
    t.x.motors[0].load=t.x.motors[0].boost=1;
    auto high=run(80);
    if(high[0]<2*low[0] || mix.voices[0].pistons[0].boost<.99)
        throw runtime_error("Geared blower and exhaust load");
}
