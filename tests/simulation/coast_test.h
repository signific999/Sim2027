#pragma once
namespace simsound {
inline int coastTest(fs::path dir){
    if(!dir.empty())fs::create_directories(dir);
    World world;Camera entry;entry.enter(placeIndex("runway"),world,0);
    auto bank=make_shared<Bank>();bank->load("Corvette");
    auto check=[](bool ok,const char* msg){if(!ok)throw runtime_error(msg);};
    double endSpeed[4]{},endRPM[4]{};
    // Run identical second-gear accelerations. The fourth run disables
    // the optional transmission element for a legacy fifth-gear comparison.
    enum Trial {Second,Neutral,Fifth,LegacyFifth};
    for(int trial=Second;trial<=LegacyFifth;trial++){
        fleet::Session s("Corvette",entry,world);
        auto &v=s.vehicle;auto &r=*s.rig;auto &d=r.car;auto &engine=r.engines.at(d.motor);
        check(d.lockRPM>0,"Missing Corvette Overrun configuration");
        if(trial==LegacyFifth)d.lockRPM=0;
        r.parking=false;v.gear=0;
        auto speed=[&](){return v.body.attitude.inverse().rotate(v.body.velocity).x/.44704;};
        auto advance=[&](double gas){
            s.u.rightToe=gas;
            if(engine.controlled)engine.throttle=gas;
            s.advance(.01,world);
        };
        for(int i=0;i<100;i++){d.cranking=!d.running;advance(0);}
        check(d.running,"Corvette starter");
        v.gear=2;
        int ticks=0;
        deque<State> lead;
        while(speed()<60&&ticks<3000){
            advance(.9);ticks++;
            if(!dir.empty()){
                lead.push_back(capture(s));
                if(lead.size()>200)lead.pop_front();
            }
        }
        cout<<"Second gear: "<<ticks*.01<<" s to "<<speed()<<" mph at "<<v.rpm<<" rpm"<<endl;
        check(speed()>=60,"Could not reach 60 mph");
        string name=array<string,4>{"second","neutral","fifth","legacy_fifth"}[trial];
        ofstream csv;
        if(!dir.empty()){
            check(!fs::exists(dir/(name+".csv"))&&!fs::exists(dir/(name+".wav")),"Output exists");
            csv.open(dir/(name+".csv"));
            csv<<"seconds,mph,gear,rpm,wheel_equivalent_rpm,slip_rpm,axle_Nm,fuel_kg_s,lock,fuel_cut,crank_transfer_Nm,pumping_Nm\n";
        }
        Mixer mix;vector<int16_t> audio;
        int prefix=int(lead.size());
        for(int i=-prefix;i<=800;i++){
            if(i==0&&trial!=Second)v.gear=trial==Neutral?0:5;
            if(i>=0)advance(0);
            double wheel=0,axle=0;
            for(auto link:d.links){
                auto &w=v.spec.wheels.at(link.wheel);
                wheel+=w.rate*link.ratio;axle+=w.motorTorque;
            }
            wheel*=d.gears.at(v.gear+1)*d.finalDrive*30/pi/d.links.size();
            if(i>=0&&csv)csv<<i*.01<<','<<speed()<<','<<v.gear<<','<<v.rpm<<','<<wheel<<','<<v.rpm-wheel<<','<<axle<<','<<engine.flow<<','<<d.lock<<','<<d.fuelCut<<','<<d.transmittedNm<<','<<d.pumpingLoss<<'\n';
            if(i==100 && trial==Second){
                check(abs(v.rpm-wheel)<80&&axle<0&&d.fuelCut&&d.lock>.99,"Second gear backdrive");
                check(capture(s).overrun>0&&capture(s).fuelCut,"Missing overrun audio state");
            }
            if(i==200&&trial==Fifth)check(abs(v.rpm-wheel)<80&&d.lock>.99,"Fifth gear lock");
            if(i==0||i==100||i==400||i==800)
                cout<<name<<" "<<i*.01<<" s "<<speed()<<" mph engine "<<v.rpm<<" shaft "<<wheel<<" axle "<<axle<<" Nm flow "<<engine.flow<<endl;
            if(!dir.empty()){
                Target t;t.bank=bank;t.x=i<0?lead[prefix+i]:capture(s);t.gain=.85;t.rear=.9;
                float buf[block*2];mix.mix({t},buf,.65);
                for(float y:buf)audio.push_back(int16_t(y*31000*sat(min(i+prefix,800-i)/15.)));
            }
        }
        if(!dir.empty()){
            ofstream wav(dir/(name+".wav"),ios::binary);
            auto put=[&](uint32_t n,int bytes=4){wav.write((char*)&n,bytes);};
            auto bytes=uint32_t(audio.size()*2);
            wav.write("RIFF",4);put(bytes+36);wav.write("WAVEfmt ",8);
            put(16);put(1,2);put(2,2);put(rate);put(rate*4);put(4,2);put(16,2);
            wav.write("data",4);put(bytes);wav.write((char*)audio.data(),bytes);
            wav.close();csv.close();check(wav&&csv,"Coast output write failed");
        }
        endSpeed[trial]=speed();endRPM[trial]=v.rpm;
        if(trial==Fifth){
            v.gear=2;
            for(int k=0;k<100;k++)advance(0);
            check(v.rpm>endRPM[Fifth]*2&&d.transmittedNm<0&&d.fuelCut,"Downshift and coast");
        }
        if(trial==Second){
            // Exercise the fuel path even when the supplied Corvette is unmetered.
            auto probe=d;
            auto wheels=v;
            probe.metered=true;probe.fuelRate=.02;
            double rpm=v.rpm,fuel=1.;
            Controls pedal;
            probe.tick(wheels,pedal,step,rpm,fuel,2);
            check(probe.fuelCut&&fuel==1.&&probe.combustionNm==0,"Metered fuel cut");
            pedal.rightToe=pedal.throttle=.3;
            probe.tick(wheels,pedal,step,rpm,fuel,2);
            check(!probe.fuelCut&&fuel<1.&&probe.combustionNm>0,"Metered fuel restart");
            advance(.65);
            check(!d.fuelCut&&d.combustionNm>0,"Fuel restart on throttle");
            s.u.clutch=1;advance(0);
            check(d.lock==0&&d.transmittedNm==0,"Clutch release");
            s.u.clutch=0;
            for(int k=0;k<500;k++){s.u.leftToe=s.u.brake=1;advance(0);}
            check(abs(speed())<1,"Service brake stop");
            check(!d.fuelCut&&d.lock==0&&d.running&&v.rpm>500,"Stop and unlock");
        }
    }
    check(endSpeed[0]+3<endSpeed[1]&&endRPM[0]>2000&&abs(endRPM[1]-900)<30,"Coast comparison");
    check(endSpeed[Second]<endSpeed[Fifth]&&endSpeed[Fifth]<endSpeed[Neutral],"Gear braking order");
    check(endRPM[Fifth]>endRPM[LegacyFifth]+300,"High gear coast slip");
    cout<<"Coast checks passed"<<endl;
    return 0;
}
}

