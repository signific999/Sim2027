#pragma once
namespace simsound {
inline int tireTest(fs::path file){
    auto check=[](bool ok,const char *msg){if(!ok)throw runtime_error(msg);};
    auto bank=make_shared<Bank>();bank->load("Corvette");bank->loadTires();
    check(!bank->spinClip.data.empty()&&!bank->slideClip.data.empty(),"Missing tire recordings");
    Wheel w{};w.driven=true;w.load=3500;w.rate=40;w.groundSpeed=12;
    auto contact=[&](double a,double b){
        State x;w.longSlip=a;w.sideSlip=b;w.slipSpeed=hypot(a,b);
        tireContact(x,w,3500);return x;
    };
    check(contact(.08,.04).scrub==0&&contact(.65,0).spin>.6&&contact(-.7,0).skid>.6
          &&contact(0,.75).slide>.6,"Tire contact threshold");
    for(auto clip:{&bank->sprayClip,&bank->wetBrakeClip,&bank->wetScrubClip,&bank->snowClip,&bank->slushClip})
        check(clip->hz==rate && !clip->data.empty(),"Missing weather recording");
    double dry=contact(-3,0).skid;
    w.tireSurface={1,0};
    check(contact(0,0).spray>0 && contact(0,0).wetBrake==0,"Wet rolling without slip");
    auto wet=contact(-3,0);
    check(wet.skid<.2*dry && wet.wetBrake>.5 && contact(3,0).wetBrake==0,"Wet braking direction");
    contact(-3,0);
    State split;
    tireContact(split,w,3500,.5);
    w.tireSurface={};
    tireContact(split,w,3500,.5);
    check(split.spray==wet.spray*.5 && split.skid==dry,"Independent tire contacts");
    w.tireSurface={0,1};
    check(contact(0,0).snowRoll>0 && contact(-3,0).skid<.05*dry,"Packed snow");
    w.tireSurface={1,1};
    auto slush=contact(-3,0);
    check(slush.slushRoll>0 && !slush.spray && !slush.wetBrake,"Slush separation");
    w.rate=w.groundSpeed=0;
    check(contact(0,0).slushRoll==0,"Stationary slush");
    w.rate=40;w.groundSpeed=12;
    w.surface=Surface::Dirt;
    check(contact(3,0).spin==0&&contact(3,0).gravel>0,"Off-road rubber squeal");
    w.load=0;check(contact(4,0).gravel==0,"Airborne tire noise");
    World world;Camera entry;entry.enter(placeIndex("runway"),world,0);
    vector<int16_t> samples;
    for(int trial=0;trial<4;trial++){
        fleet::Session s("Corvette",entry,world);
        auto &r=*s.rig;auto &v=s.vehicle;auto &d=r.car;auto &engine=r.engines.at(d.motor);
        r.parking=false;v.gear=0;
        auto advance=[&](double gas){
            s.u.rightToe=gas;if(engine.controlled)engine.throttle=gas;
            s.advance(.01,world);
        };
        for(int i=0;i<100;i++){d.cranking=!d.running;advance(0);}
        if(trial!=0){
            v.gear=2;
            for(int i=0;i<1000&&v.body.velocity.length()<19;i++)advance(.65);
        }
        Mixer outside,inside;
        vector<int16_t> pass[2];
        double spin=0,skid=0,slide=0,old=0,scrub=0;
        int audible=0;
        for(int i=0;i<500;i++){
            double gas=0;
            if(trial==0){if(i==60)v.gear=1;gas=i>=60&&i<350?1:0;}
            if(trial==1&&i>=65)s.u.brake=s.u.leftToe=1;
            if(trial==2){s.u.steer=i>=70&&i<250?.73:0;gas=i<235?.27:0;}
            advance(gas);
            State x=capture(s);
            spin=max(spin,x.spin);skid=max(skid,x.skid);slide=max(slide,x.slide);scrub=max(scrub,x.scrub);
            for(auto &wheel:v.spec.wheels)if(wheel.load>0)old=max(old,sat((wheel.slipSpeed-1)/9));
            if(max({x.spin,x.skid,x.slide})>.12)audible++;
            for(int cabin=0;cabin<2;cabin++){
                Target t;t.bank=bank;t.gain=.85;t.rear=.85;t.cabin=cabin;t.x=x;
                if(cabin)t.insulate(*bank,0);
                float b[block*2];(cabin?inside:outside).mix({t},b,.65);
                for(float y:b)pass[cabin].push_back(int16_t(y*31000*sat(min(i,499-i)/12.)));
            }
        }
        cout<<trial<<" spin "<<spin<<" brake "<<skid<<" side "<<slide<<" scrub "<<scrub
            <<" old "<<old<<" seconds "<<audible*.01<<endl;
        if(trial==3)check(audible<10,"False tire squeal during ordinary coasting");
        for(auto &clip:pass)samples.insert(samples.end(),clip.begin(),clip.end());
    }
    // Exercise the same vehicle and paved location with weather changes.
    {
        fleet::Session s("Corvette",entry,world);
        auto &g=world.roadWeather;
        g.mode=2;g.line=0;g.snow=0;g.wet=1;g.cleared=0;
        for(int i=0;i<120;i++)s.advance(.01,world);
        auto verify=[&](float water,float cover){
            s.advance(.02,world);
            int count=0;
            for(auto &wheel:s.vehicle.spec.wheels)if(wheel.load>0){
                ++count;
                check(wheel.tireSurface.wetness==water && wheel.tireSurface.snowCover==cover,
                      "Weather failed to reach loaded tire");
            }
            check(count>0,"No loaded road tires");
        };
        verify(1,0);g.snow=1;verify(1,1);g.wet=0;verify(0,1);
        g.cleared=1;verify(0,0);g.wet=1;g.mode=0;verify(0,0);
    }
    {
        auto &g=world.roadWeather;
        g={};
        auto &ap=g.airport;
        ap.enabled=true;ap.id="KSLC";ap.resolve(airfield::catalog().sites);
        ap.runway.water=6;ap.taxiMode=2;ap.taxi.snow=1;
        auto ramp=g.pavementContact(ap.site,false,{});
        check(ramp.snowCover==1 && !ramp.wetness && !g.pavementContact(ap.site+1,true,{}).wetness,
              "Airport override isolation");
        ap.taxiMode=1;
        check(g.pavementContact(ap.site,false,{.3,0}).wetness==.3,"Taxi ground fallback");
        ap.taxiMode=0;
        check(g.pavementContact(ap.site,false,{}).water==6,"Taxi runway fallback");
        ap.count=3;
        ap.rule(1).id="KPVU";ap.rule(1).runway.snow=1;ap.rule(1).taxiMode=1;
        ap.rule(2).id="*";ap.rule(2).runway.ice=.7f;
        ap.resolve(airfield::catalog().sites);
        int provo=ap.rule(1).site;
        check(provo>0 && g.pavementContact(provo,true,{}).snowCover==1 &&
              g.pavementContact(provo,false,{.4,0}).wetness==.4 &&
              g.pavementContact(99999,true,{}).ice==.7f &&
              g.pavementContact(0,true,{}).ice==0,"Airport surface rule precedence");
        auto invalid=ap;
        invalid.rule(1).id=ap.id;
        bool rejected=false;
        try{invalid.check();}catch(const runtime_error &){rejected=true;}
        check(rejected,"Duplicate airport weather target");
        invalid.count=ap.capacity+1;rejected=false;
        try{invalid.check();}catch(const runtime_error &){rejected=true;}
        check(rejected,"Excess airport weather rules");
        fleet::Session jet("F15D",entry,world);
        for(int i=0;i<150;i++)jet.advance(.01,world);
        int loaded=0;
        for(auto &gear:jet.vehicle.spec.wheels)if(gear.load>0 && gear.radius>0){
            ++loaded;
            check(gear.tireSurface.wetness==1 && gear.tireSurface.waterMm==6,"Aircraft runway contact");
            Wheel rolling=gear;rolling.groundSpeed=40;rolling.slipSpeed=10;rolling.longSlip=-10;
            rolling.utilization=1;
            State wetGear;
            tireContact(wetGear,rolling,rolling.load,1,true,true);
            check(wetGear.spray>0 && wetGear.wetBrake>0 && !wetGear.slip,"Aircraft wet audio");
        }
        check(loaded>0,"Missing aircraft gear");
        g={};
    }
    TireEvent event;
    event.update(1);
    for(int i=0;i<2*rate;i++){
        if(i%block==0)event.update(1);
        event.sample(bank->wetBrakeClip,1,1);
    }
    check(event.cursor<0 && !event.armed,"Sustained wet braking replayed onset");
    event.update(0);event.update(.6);
    check(event.cursor==0,"Wet brake did not rearm");
    // Append matched dry, wet, snow and slush mixer trials to the preview.
    double dryEnergy=0;
    for(int mode=0;mode<4;++mode){
        Target t;t.bank=bank;t.gain=.85;t.rear=.85;
        Mixer mixer;
        w.surface=Surface::Pavement;w.load=3500;w.groundSpeed=18;w.rate=18/w.radius;
        w.tireSurface={float(mode&1),float(mode>>1)};
        double energy=0;
        for(int i=0;i<300;i++){
            t.x=contact(i>=110 && i<235?-4:0,0);t.x.roll=.4;
            float b[block*2];mixer.mix({t},b,.65);
            for(float y:b){
                if(i<100)energy+=y*y;
                if(!file.empty())samples.push_back(int16_t(y*31000*sat(min(i,299-i)/12.)));
            }
        }
        if(mode==0)dryEnergy=energy;
        else check(energy>dryEnergy,"Silent weather tire sample");
    }
    if(!file.empty()){
        check(!fs::exists(file),"Preview exists");
        ofstream wav(file,ios::binary);
        auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
        auto bytes=uint32_t(samples.size()*2);
        wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
        put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
        wav.write("data",4);put(bytes);wav.write((char*)samples.data(),bytes);
        wav.close();check(bool(wav),"Tire preview write");
    }
    return 0;
}
}

