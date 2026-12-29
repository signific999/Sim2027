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

