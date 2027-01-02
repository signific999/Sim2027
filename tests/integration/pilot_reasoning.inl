inline void pilotReasoningTest(){
    using Mind=fleet::PilotMind;
    using Fields=map<string,string>;
    {
        // Same range with different observed closure. At high closure
        // reserve space to slow, even when there is still a visible gap.
        auto throttle=[](double own,double peer,double range){
            fleet::ExpertPilot p;
            fleet::FlightHold h;
            h.collective=.5;
            p.speed=205;
            auto &m=p.mind.emplace();
            m.skill=Mind::Pursue;
            m.offset={0,range,0};
            m.velocity={0,peer-own,0};
            p.subjectAirspeed=peer;
            p.subjectVelocity={0,peer,0};
            return p.fly({own,4500,0,0,0,0,{}},h,1,dyn::step).throttle;
        };
        require(throttle(250,260,450)>.8);
        require(throttle(260,205,1300)<.5);
        require(throttle(260,205,2200)>.8);
    }
    auto invalid=[](Fields fields){
        try{Mind{}.configure(fields);}
        catch(const exception &){return true;}
        return false;
    };
    require(invalid({{"objective","unknown"}}));
    require(invalid({{"objective","escort"}}));
    require(invalid({{"objective","escort"},{"subject","  "}}));
    require(invalid({{"objective","patrol"},{"subject","Lead"}}));
    require(invalid({{"caution","-0.1"}}) && invalid({{"commitment","1.1"}}));
    require(invalid({{"caution","nan"}}) && invalid({{"commitment","0.5x"}}));
    require(invalid({{"objective","route"},{"decisionSeed","17"}}));
    for(string seed:{"0","-1","1.25","2147483648"})
        require(invalid({{"objective","evade"},{"subject","Other"},{"decisionSeed",seed}}));
    for(string role:{"pursue","evade"}){
        Fields config{{"objective",role},{"subject","Other"},{"decisionSeed","17"}};
        Mind m;
        m.configure(config);
        require(config.empty() && m.preference()==0);
        auto restored=m;
        m.approach(540);
        auto first=m.preference();
        require(first!=0);
        m.approach(580);
        m.approach(490);
        require(first==m.preference());
        Archive saved;
        pilotDecision(saved,m);
        saved.reading=true;
        pilotDecision(saved,restored);
        require(restored.preference()==first);
        for(auto *pilot:{&m,&restored}){
            pilot->approach(690);
            require(pilot->preference()==0);
            pilot->approach(450);
        }
        require(m.preference()!=first && m.preference()==restored.preference());
    }

    Mind escort;
    Fields fields{{"objective","escort"},{"subject","Lead"},{"airspeed","115"}};
    escort.configure(fields);
    require(fields.size()==1 && fields.at("airspeed")=="115" && escort.subject=="Lead");
    Mind::Observation sample{true,{200,100,30},{-4,2,1}};
    escort.update(sample,.25);
    require(escort.skill==Mind::Escort && escort.confidence==1);
    sample.visible=false;
    sample.offset={9000,9000,9000};
    escort.update(sample,0);
    require(escort.age==0 && escort.dwell==0);
    escort.update(sample,2);
    require(escort.skill==Mind::Escort && escort.confidence==.75 &&
            (escort.offset-dyn::V{192,104,32}).length()<1e-8);
    escort.update(sample,6);
    require(escort.skill==Mind::Route && escort.confidence==0 &&
            escort.velocity.length()==0 && escort.offset.length()==0);

    Mind patrol;
    Fields circuit{{"objective","patrol"}};
    patrol.configure(circuit);
    sample.traffic=100;
    patrol.update(sample,1);
    require(patrol.skill==Mind::Patrol);
    sample.traffic=99;
    sample.power=.3;
    patrol.update(sample,.01);
    require(patrol.skill==Mind::Separate);
    sample.traffic=105;
    patrol.update(sample,.1);
    require(patrol.skill==Mind::Separate);
    sample.traffic=121;
    patrol.update(sample,.1);
    require(patrol.skill==Mind::Conserve);
    sample.power=1;
    patrol.update(sample,.1);
    require(patrol.skill==Mind::Patrol);

    Mind cautious, committed, flexible;
    Fields safety{{"caution","1"}}, duty{{"commitment","1"}}, optionalTask{{"commitment","0"}};
    cautious.configure(safety);
    committed.configure(duty);
    flexible.configure(optionalTask);
    sample.traffic=115;
    cautious.update(sample,1);
    committed.update(sample,1);
    require(cautious.skill==Mind::Separate && committed.skill==Mind::Route);
    sample.traffic=125;
    sample.power=.65;
    cautious.update(sample,1);
    committed.update(sample,1);
    flexible.update(sample,1);
    require(cautious.skill==Mind::Conserve && committed.skill==Mind::Route && flexible.skill==Mind::Conserve);
    sample.power=.76;
    flexible.update(sample,.1);
    require(flexible.skill==Mind::Conserve);
    sample.power=.90;
    flexible.update(sample,1);
    require(flexible.skill==Mind::Route);
    cout<<"Pilot objectives, memory, priority and persistence passed"<<endl;
}
