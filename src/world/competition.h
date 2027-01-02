#pragma once
namespace pilot {
// The referee receives observations only. It owns the score independently
// of the pilot's route cursor, equipment and control outputs.
struct Score {
    unsigned points=0,gates=0;
    double altitudeError=0,speedError=0;
    void cross(double altitude,double speed){
        altitudeError=altitude;
        speedError=speed;
        points+=unsigned(round(max(0.,100.-abs(altitude)-2*abs(speed))));
        ++gates;
    }
    auto rank() const {return pair{gates,points};}
};
struct CourseCard {
    static constexpr double duration=120;
    int pursuer=-1;
    double range=0;
    array<double,2> seconds{};
    int scoring()const{return range<180?-1:range<=500?pursuer:1-pursuer;}
    void chaseStep(double distance,double dt){
        range=distance;
        double step=clamp(dt,0.,duration-elapsed);
        if(scoring()>=0)seconds[scoring()]+=step;
        elapsed+=step;
        if(duration-elapsed<1e-8)elapsed=duration;
    }
    double elapsed=0;
    unsigned count=0;
    array<Score,2> score{};
    bool complete()const{return count && score[0].gates==count && score[1].gates==count;}
    bool finished()const{return complete() || elapsed>=duration;}
    string status(const string &first,const string &second)const{
        string result;
        if(pursuer>=0){
            char line[240];
            sprintf_s(line," | %.24s %.1f s  /  %.24s %.1f s   %.0f m",first.c_str(),seconds[0],second.c_str(),seconds[1],range);
            result=line;
            if(!finished())return result+(scoring()<0?" | Too close":scoring()==pursuer?" | In range":" | Clear");
            auto margin=round(seconds[0]*10)-round(seconds[1]*10);
            return result+(margin==0?" | Draw":" | Winner "+(margin>0?first:second));
        }
        for(size_t i=0;i<2;++i){
            auto &s=score[i];
            result+=" | "+(i?second:first)+" "+to_string(s.gates)+"/"+to_string(count)+
                    " gates "+to_string(s.points)+" pts";
        }
        if(finished()){
            if(!complete())result+=" | Time";
            auto a=score[0].rank(),b=score[1].rank();
            result+=a==b?" | Draw":" | Winner "+(a>b?first:second);
        }
        return result;
    }
};
}
