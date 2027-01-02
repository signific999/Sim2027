#pragma once
namespace recording {
// Unattended runs use the same scene, capture and playback paths as live flights.
inline int runCompetition(const string &scenario,bool extended=false){
    Launch cfg;
    cfg.selectScenario(scenario);
    cfg.today();
    cfg.scenarioClouds();
    World world;
    pilot::Scene scene;
    scene.init(cfg,world,pilot::Actor{});
    if(!scene.competitionActive())throw runtime_error("Expected a competition scenario");
    Camera eye=scene.walker;
    scene.setView("Follow",eye,0);
    if(extended && scene.chaseCard.pursuer<0)throw runtime_error("Extended runs require pursuit");
    // Retain physical and pilot state across standard WorldEditor chapters.
    for(int chapter=0;chapter<(extended?3:1);++chapter){
        if(chapter){
            scene.courseTime=scene.chaseCard.elapsed=0;
            scene.chaseCard.seconds={};
            for(auto &unit:scene.units)unit.sim->expert->judged=true;
        }
        Tape tape;
        CompetitionCapture capture;
        check(capture.begin(tape,"recordings/Competitions",scene,scene.hours,world.waterTime));
        cout<<"Recording "<<capture.file<<endl;
        constexpr double dt=1./60;
        double nearest=1e30, neutral=0;
        double seen=-1, first=-1, low=1e9, high=0, floorAlt=1e9, ceiling=-1e9;
        int losses=0;
        struct FlightStats {
            double slow=1e9, fast=0, bottom=1e9, top=-1e9, full=0, peakBank=0;
        };
        array<FlightStats,2> stats{};
        bool inside=scene.chaseCard.pursuer>=0 && scene.chaseCard.scoring()==scene.chaseCard.pursuer;
        for(int step=0;step<=7200;++step){
            world.waterTime+=dt;
            scene.update({},dt,world,eye,false,0,0);
            const auto &card=scene.courseCard();
            if(card.pursuer>=0){
                for(size_t i=0;i<stats.size();++i){
                    auto &unit=*scene.units[i].sim;
                    auto &f=stats[i];
                    auto &o=unit.expert->last;
                    f.slow=min(f.slow,o.speed);
                    f.fast=max(f.fast,o.speed);
                    f.bottom=min(f.bottom,unit.origin.alt);
                    f.top=max(f.top,unit.origin.alt);
                    if(unit.expert->command.throttle>=.99)f.full+=dt;
                    auto q=unit.vehicle.body.attitude;
                    f.peakBank=max(f.peakBank,abs(atan2(q.rotate(dyn::Y).z,q.rotate(dyn::Z).z))*180/dyn::pi);
                }
                auto &s=*scene.units[card.pursuer].sim;
                if(seen<0 && s.expert->mind->confidence>0)seen=card.elapsed;
                bool scoring=card.scoring()==card.pursuer;
                if(scoring && first<0)first=card.elapsed;
                if(inside && !scoring)++losses;
                inside=scoring;
                double tas=s.expert->last.speed;
                low=min(low,tas); high=max(high,tas);
                floorAlt=min(floorAlt,s.origin.alt); ceiling=max(ceiling,s.origin.alt);
                nearest=min(nearest,card.range);
                if(card.scoring()<0)neutral+=dt;
            }
            if(capture.sample(tape,scene,scene.hours+world.waterTime/3600,world.waterTime))break;
        }
        tape.close();
        check(!tape.writer.failed && scene.courseCard().finished());
        tape.open(capture.file.c_str());
        auto preview=tape.frame.display();
        check(tape.frame.competition && !tape.frame.competition->card.finished());
        for(auto k:tape.events){
            tape.seek(tape.index[k].time);
            tape.frame.apply(*preview);
            cout<<"Event "<<tape.cursor<<" s"<<preview->recordedStandings<<endl;
        }
        tape.seek(tape.index.back().time);
        tape.frame.apply(*preview);
        check(tape.frame.competition->card.finished() && preview->recordedStandings==scene.courseStatus());
        check(tape.index.back().events&32);
        tape.seek(0);
        tape.frame.apply(*preview);
        check(!tape.frame.competition->card.finished() && !tape.frame.competition->card.score[0].gates);
        cout<<"Verified "<<tape.index.size()<<" frames, "<<tape.events.size()<<" events"<<scene.courseStatus()<<endl;
        if(nearest<1e30)for(auto &f:stats)
            cout<<"Flight "<<f.slow<<" "<<f.fast<<" "<<f.bottom<<" "<<f.top<<" "<<f.full<<" "<<f.peakBank<<endl;
        if(nearest<1e30)cout<<"Nearest "<<nearest<<" m, neutral "<<neutral<<" s"<<endl;
        if(nearest<1e30)cout<<"Trial "<<seen<<" "<<first<<" "<<losses<<" "<<low<<" "<<high<<" "
            <<floorAlt<<" "<<ceiling<<" "<<scene.chaseCard.seconds[scene.chaseCard.pursuer]<<" "<<scene.chaseCard.range<<endl;
    }
    return 0;
}
}
