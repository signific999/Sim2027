#pragma once
#include "vehicles.h"
namespace fleet {
// One assigned contact and one anonymous nearest-traffic range. The scene
// decides what the observer can perceive before submitting each sample.
struct PilotMind {
    enum Skill : unsigned { Route, Escort, Patrol, Separate, Conserve, Pursue, Evade };
    bool chase() const {return mission==Pursue || mission==Evade;}
    struct Observation {
        bool visible=false;
        V offset{}, velocity{}; // Relative ENU position (m) and velocity (m/s).
        double traffic=1e9, power=1; // metres, available power fraction
    };
    string objective="route", subject;
    double caution=.5, commitment=.5;
    Skill mission=Route;

    // Checkpointed working memory. The mission comes from the scenario.
    unsigned skill=Route;
    V offset{}, velocity{};
    double age=60, dwell=0, confidence=0;
    unsigned decisionState=0;
    bool closeApproach=false;
    double preference() const {
        return closeApproach ? decisionState/2147483648.-1. : 0.;
    }
    // Draw once on entry and retain the choice until the pair separates.
    void approach(double distance){
        if(!decisionState)return;
        if(distance>680)closeApproach=false;
        if(distance<550 && !closeApproach){
            closeApproach=true;
            decisionState^=decisionState<<13;
            decisionState^=decisionState>>17;
            decisionState^=decisionState<<5;
        }
    }

    void configure(map<string,string> &fields){
        Attributes a{fields};
        objective=a.get("objective","route");
        if(objective=="route")mission=Route;
        else if(objective=="escort")mission=Escort;
        else if(objective=="patrol")mission=Patrol;
        else if(objective=="pursue")mission=Pursue;
        else if(objective=="evade")mission=Evade;
        else throw runtime_error("Unknown expert objective "+objective);
        if(mission==Escort || chase()){
            subject=a.get("subject");
            if(subject.find_first_not_of(" \t\r\n")==string::npos)
                throw runtime_error("Expected another vehicle ID as subject");
        }else if(fields.contains("subject"))throw runtime_error("Unexpected pilot subject");
        caution=a.num("caution","0.5");
        commitment=a.num("commitment","0.5");
        if(a.fields.contains("decisionSeed")){
            double seed=a.num("decisionSeed");
            if(!chase() || seed<1 || seed>2147483647 || floor(seed)!=seed)
                throw runtime_error("Expected pursuit or evasion decisionSeed integer in [1,2147483647]");
            decisionState=unsigned(seed);
        }
        if(caution<0 || caution>1 || commitment<0 || commitment>1)
            throw runtime_error("Expert caution and commitment must be in [0,1]");
        fields=std::move(a.fields);
    }

    const char *label() const {return labelFor(skill);}
    static const char *labelFor(unsigned skill){
        switch(skill){
        case Escort:return "Escort";
        case Patrol:return "Patrol";
        case Separate:return "Separate";
        case Conserve:return "Conserve";
        case Pursue:return "Pursue";
        case Evade:return "Evade";
        default:return "Route";
        }
    }

    void update(const Observation &o,double dt){
        if(!(dt>0) || !isfinite(dt))return;
        constexpr double horizon=8;
        if((mission==Escort || chase()) && o.visible && isfinite(o.offset.length()) && isfinite(o.velocity.length())){
            age=0;
            offset=o.offset;
            velocity=o.velocity;
            if(decisionState)approach(offset.length());
        }else{
            age=min(60.,age+dt);
            if(age<horizon)offset=offset+velocity*dt;
            else offset=velocity={};
        }
        confidence=max(0.,1-age/horizon);
        dwell=min(60.,dwell+dt);

        // Score the assigned task against fallback and power conservation.
        // A small commitment bonus suppresses switching near a tie.
        double task=.4+.2*commitment;
        double fallback=.2+.1*caution;
        double conserve=.5+(.65-clamp(o.power,0.,1.))+.2*(caution-.5);
        double stay=.025+.05*max(0.,1-dwell);
        auto score=[&](Skill candidate,double value){return value+(skill==candidate?stay:0.);};
        Skill best=Route;
        double utility=score(Route,mission==Route?task:fallback);
        auto consider=[&](Skill candidate,double value){
            double next=score(candidate,value);
            if(next>utility){best=candidate; utility=next;}
        };
        if(mission==Patrol)consider(Patrol,task);
        if((mission==Escort || chase()) && confidence>0)consider(mission,task*confidence);
        consider(Conserve,conserve);

        // Immediate separation overrides all task preferences. A 10 m
        // release margin prevents chatter near the engagement radius.
        double radius=min(120.,80+40*caution+(skill==Separate?10.:0.));
        if(o.traffic<radius)best=Separate;
        if(skill!=best){skill=best; dwell=0;}
    }
};
}
