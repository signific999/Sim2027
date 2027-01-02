inline void pilotMissionsTest(){
    {
        pilot::CourseCard card;
        card.pursuer=1;
        card.chaseStep(179,1);
        card.chaseStep(180,2);
        card.chaseStep(500,3);
        card.chaseStep(501,4);
        require(card.seconds[0]==4 && card.seconds[1]==5 && !card.finished());
        card.chaseStep(501,150);
        require(card.finished() && card.seconds[0]==114 && card.seconds[1]==5);
        Launch cfg;
        cfg.selectScenario("PilotPursuit.xml");
        cfg.today();
        World world;
        pilot::Scene scene;
        scene.init(cfg,world,pilot::Actor{});
        Camera eye=scene.walker;
        auto &blue=*scene.units.front().sim;
        auto &gold=*scene.units.back().sim;
        double nearest=1e9;
        double farthest=0;
        for(int tick=0;tick<7200;++tick){
            scene.update({},1./60,world,eye,false,0,0);
            nearest=min(nearest,scene.chaseCard.range);
            farthest=max(farthest,scene.chaseCard.range);
            if(tick%600==599)
                cout<<"Chase "<<scene.courseTime<<" s "<<scene.chaseCard.range<<" m, TAS "
                    <<blue.expert->last.speed<<" / "<<gold.expert->last.speed<<" heading "
                    <<blue.expert->last.heading/rad<<" / "<<gold.expert->last.heading/rad
                    <<" altitude "<<blue.origin.alt<<" / "<<gold.origin.alt<<endl;
        }
        cout<<"Chase nearest "<<nearest<<scene.courseStatus()<<endl;
        require(scene.courseCard().finished() && nearest>=180 && blue.origin.alt>3200 && gold.origin.alt>3200 &&
                farthest<=500 && scene.chaseCard.seconds[0]>119 && gold.expert->breaking);
    }
    for(bool challenge:{true,false}){
        Launch launch;
        launch.selectScenario(challenge?"PilotChallenge.xml":"PilotPatrol.xml");
        launch.today();
        World world;
        pilot::Scene scene;
        scene.init(launch,world,pilot::Actor{});
        require(!scene.driver() && scene.precisionCourse==challenge);
        auto &lead=*scene.units[0].sim;
        auto &escort=*scene.units[1].sim;
        Camera eye=scene.walker;
        double closest=1e9;
        unsigned previous=0;
        bool loop=false;
        for(int frame=0;frame<(challenge?110:490)*30;++frame){
            scene.update({},1./30,world,eye,false,0,0);
            closest=min(closest,fleet::delta(lead.origin,escort.origin).length());
            if(lead.expert->next<previous)loop=true;
            previous=lead.expert->next;
        }
        if(challenge){
            auto result=scene.courseStatus();
            cout<<"Pilot challenge"<<result<<endl;
            for(auto &u:scene.units)require(u.sim->expert->score.gates==3 && u.sim->expert->score.points>250);
            require(closest>1000);
            // Repeat with parallel starts 75 m apart to test symmetric
            // separation before normal route tracking resumes.
            pilot::Scene closeFlight;
            closeFlight.init(launch,world,pilot::Actor{});
            auto &west=*closeFlight.units.front().sim;
            auto &east=*closeFlight.units.back().sim;
            east.origin=west.origin;
            east.origin.translate(75,0);
            for(int i=0;i<15;++i)closeFlight.update({},1./30,world,eye,false,0,0);
            require(west.expert->mind->skill==fleet::PilotMind::Separate &&
                    east.expert->mind->skill==fleet::PilotMind::Separate &&
                    west.expert->command.roll<0 && east.expert->command.roll>0);
            for(int i=0;i<180;++i)closeFlight.update({},1./30,world,eye,false,0,0);
            double spacing=fleet::delta(west.origin,east.origin).length();
            cout<<"Pilot separation from 75 m to "<<spacing<<" m"<<endl;
            require(spacing>120);
            closeFlight.courseTime=119.99;
            closeFlight.update({},1./30,world,eye,false,0,0);
            require(!west.expert->judged && closeFlight.courseStatus().find("Time")!=string::npos);
        }else{
            auto &m=*escort.expert->mind;
            cout<<"Pilot patrol loop "<<loop<<" gate "<<previous<<" nearest "<<closest
                <<" final "<<fleet::delta(lead.origin,escort.origin).length()<<" skill "<<m.label()<<endl;
            require(loop && closest>120 && m.skill==fleet::PilotMind::Escort && m.confidence==1);
            scene.units[0].parked=true;
            for(int i=0;i<270;++i)scene.update({},1./30,world,eye,false,0,0);
            require(!m.confidence && m.skill==fleet::PilotMind::Route);
        }
    }
}
