// Optional, independently seekable trailer on competition frames only.
struct CourseReview {
    pilot::CourseCard card;
    struct Pilot {
        unsigned skill=0;
        double caution=0,commitment=0,speed=0,power=0;
    };
    array<Pilot,2> pilots{};
    array<double,2> bank{};
    bool breaking=false;
    void capture(const pilot::Scene &scene){
        card=scene.courseCard();
        for(size_t i=0;i<2;++i){
            auto &s=*scene.units[i].sim;
            auto &p=*s.expert;
            auto &m=*p.mind;
            pilots[i]={m.skill,m.caution,m.commitment,p.speed,s.lever};
            if(card.pursuer>=0){
                auto q=s.vehicle.body.attitude;
                bank[i]=atan2(q.rotate(dyn::Y).z,q.rotate(dyn::Z).z);
                if(i!=size_t(card.pursuer))breaking=p.breaking;
            }
        }
    }
    void encode(Archive &a){
        unsigned tag=card.pursuer>=0?0x32494150:0x31494150;
        a(tag);
        check(tag==0x31494150 || tag==0x32494150);
        a(card.elapsed,card.count);
        check(card.elapsed>=0 && card.elapsed<=card.duration);
        if(tag==0x32494150){
            a(card.pursuer,card.range,card.seconds[0],card.seconds[1],bank[0],bank[1],breaking);
            check(card.count==0 && unsigned(card.pursuer)<2 && card.range>=0 && card.seconds[0]>=0 &&
                card.seconds[1]>=0 && card.seconds[0]+card.seconds[1]<=card.elapsed+.0001);
        }else check(card.count>0 && card.count<=64);
        for(size_t i=0;i<2;++i){
            auto &s=card.score[i];
            auto &p=pilots[i];
            a(s.gates,s.points,s.altitudeError,s.speedError,p.skill,p.caution,p.commitment,p.speed,p.power);
            check(s.gates<=card.count && s.points<=100*s.gates && p.skill<=(card.pursuer>=0?fleet::PilotMind::Evade:fleet::PilotMind::Conserve) &&
                  p.caution>=0 && p.caution<=1 && p.commitment>=0 && p.commitment<=1 &&
                  p.speed>0 && p.speed<=1500 && p.power>=0 && p.power<=1);
        }
    }
    unsigned changes(const CourseReview &last)const{
        unsigned flags=card.finished() && !last.card.finished()?32:0;
        if(card.pursuer>=0 && card.scoring()!=last.card.scoring())flags|=8;
        if(breaking!=last.breaking)flags|=16;
        for(size_t i=0;i<2;++i){
            if(card.score[i].gates!=last.card.score[i].gates)flags|=8;
            if(pilots[i].skill!=last.pilots[i].skill)flags|=16;
        }
        return flags;
    }
    string detail(size_t selected)const{
        auto &p=pilots.at(selected);
        auto &s=card.score.at(selected);
        char text[256];
        if(card.pursuer>=0){
            auto action=p.skill==fleet::PilotMind::Evade?(breaking?"Break":"Extend"):fleet::PilotMind::labelFor(p.skill);
            sprintf_s(text,"%s   %s   %.1f s   Bank %+.1f deg   Power %.0f%%",selected==unsigned(card.pursuer)?"Pursuer":"Evader",
                action,card.seconds[selected],bank[selected]*180/dyn::pi,p.power*100);
            return text;
        }
        sprintf_s(text,"%s   %u/%u gates   %u pts   Last gate  %+.2f m  %+.2f m/s   Power %.0f%%",
            fleet::PilotMind::labelFor(p.skill),s.gates,card.count,s.points,s.altitudeError,s.speedError,p.power*100);
        return text;
    }
};
