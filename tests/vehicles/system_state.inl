    {
        using Systems=fleet::Rig::DamageSystems;
        Systems s;
        double kg=100;
        s.hit(-1,1);
        s.hit(Systems::Fuel,-1);
        s.hit(4,1);
        s.step(10,0,1,kg);
        check(!s.active && kg==100 && s.controlAuthority()==1 && s.powerLimit()==1,
              "invalid damage changed healthy systems");
        s.hit(Systems::Hydraulic,.7);
        s.hit(Systems::Hydraulic,.6);
        s.step(0,0,1,kg);
        check(s.pressure==1 && s.damage[Systems::Hydraulic]==1,"hydraulic damage saturation or pause");
        s.step(4,0,1,kg);
        check(s.controlAuthority()<.4 && s.powerLimit()==1 && kg==100,"hydraulic damage isolation");
        s.hit(Systems::Electrical,1);
        s.step(10,0,1,kg);
        check(s.voltage<.2 && s.powerLimit()<.9 && s.temperature==0,"electrical reserve depletion");
        s.hit(Systems::Cooling,1);
        auto fast=s;
        s.step(24,0,1,kg);
        for(int i=0;i<240;++i) fast.step(.1,200,1,kg);
        check(s.temperature>.6 && fast.temperature<s.temperature &&
              std::abs(fast.temperature-.75*s.temperature)<1e-9,"cooling airflow or time step");
        double hotLimit=s.powerLimit();
        s.step(24,0,0,kg);
        check(s.powerLimit()>hotLimit && kg==100,"cooling recovery");

        auto rig=std::make_unique<fleet::Rig>();
        rig->engines.resize(2);
        rig->engines[0].pounds=10;
        rig->engines[1].pounds=20;
        rig->damageSystems.hit(Systems::Fuel,1);
        rig->stepDamageSystems(1,0,0,kg);
        check(std::abs(kg-(30*.45359237-4.6))<1e-9 &&
              std::abs(rig->engines[0].pounds*3*.45359237-kg)<1e-9 &&
              rig->engines[1].pounds==2*rig->engines[0].pounds,"fuel leak mass or store split");
        rig->stepDamageSystems(10,0,0,kg);
        check(kg==0 && rig->damageSystems.leakRate==0 && rig->engines[0].pounds==0 &&
              rig->engines[1].pounds==0,"fuel exhaustion");
    }
