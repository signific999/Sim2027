// Run the actual parked aircraft with brake held and normal actuator commands.
inline int falconPreview(fs::path dir){
    if(fs::exists(dir))throw runtime_error("Choose a new F-16 preview directory");
    World world;Camera entry;entry.enter(placeIndex("runway"),world,0);
    {
        auto hot=make_unique<fleet::Session>("F16",entry,world);
        hot->advance(.1,world);
        auto &engine=hot->rig->engines.front();
        engine.requestJetStart();
        if(!engine.enabled || engine.rpm<=0 || engine.startSeconds>=0)
            throw runtime_error("Default hot jet start");
    }
    fleet::Session s("F16",entry,world,"Engine Off");
    auto bank=make_shared<Bank>();bank->load(s.type);
    auto &rig=*s.rig;
    auto &e=rig.engines.front();
    if(!bank->poweredCanopy || bank->jetStarter.data.empty() || !e.jetStartKey || e.enabled)
        throw runtime_error("Missing cold jet setup");
    fs::create_directories(dir);
    s.u.throttle=s.lever=0;s.u.brake=1;
    array<Mixer,2> mixers;
    array<vector<int16_t>,2> audio;
    double peak=0,crank=0,shut=0,open=0;
    for(int i=0;i<3750;i++){
        if(i==100 || i==300)e.requestJetStart();
        if(i==2800 || i==3250)rig.command("C","Canopy");
        s.advance(.01,world);
        auto x=capture(s);
        if(i%500==0 || i==2600)cout<<i*.01<<" s, RPM "<<e.rpm<<" start "<<x.jetStart
            <<" canopy "<<x.canopyTravel<<" thrust "<<e.force<<endl;
        if(i==50 && (e.rpm || e.force || e.flow))throw runtime_error("Cold thrust");
        if(i==400 && (e.rpm<=0 || e.rpm>=e.idle || e.flow || e.force || x.jetStart<2.9))
            throw runtime_error("Starter crank");
        if(i==1500 && (e.flow<=0 || e.force<=0 || e.burner))throw runtime_error("Light-off");
        if(i==2700 && (!e.enabled || abs(e.rpm-e.idle)>1 || x.jetStart>=0))
            throw runtime_error("Starter handover");
        if((i==3100 && x.canopyTravel!=0) || (i==3600 && x.canopyTravel!=1))
            throw runtime_error("Canopy endpoints");
        for(int view=0;view<2;view++){
            Target t;t.x=x;t.bank=bank;t.gain=.85;t.cabin=view==0;t.rear=view?.87:.5;
            if(t.cabin)t.insulate(*bank,x.canopyTravel);
            float out[block*2];mixers[view].mix({t},out,.65);
            for(float y:out){
                peak=max(peak,abs(double(y)));
                if(t.cabin){
                    if(i>=200 && i<400)crank+=y*y;
                    if(i>=3100 && i<3200)shut+=y*y;
                    if(i>=3600 && i<3700)open+=y*y;
                }
                audio[view].push_back(int16_t(y*32000*sat(min(i,3749-i)/15.)));
            }
        }
    }
    cout<<"Starter energy "<<crank<<" cabin closed/open "<<shut<<" "<<open<<" peak "<<peak<<endl;
    if(!(crank>.001 && open>shut && shut>0 && peak<.98))throw runtime_error("F-16 sound levels");
    for(int view=0;view<2;view++){
        ofstream wav(dir/(view?"exterior.wav":"cockpit.wav"),ios::binary);
        auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
        uint32_t bytes=uint32_t(audio[view].size()*2);
        wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
        put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
        wav.write("data",4);put(bytes);wav.write((char*)audio[view].data(),bytes);
        wav.close();if(!wav)return 1;
    }
    return 0;
}
