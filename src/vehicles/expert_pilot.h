#pragma once
#include "pilot_reasoning.h"
#include "src/world/competition.h"
namespace fleet {
// FlightHold supplies the normal startup trim,
// engagement switch and checkpointed targets/integrators.
struct ExpertPilot {
    struct Observation {
        double speed, altitude, climb, heading, nose, bank;
        V rates;
    };
    struct Command { double roll, pitch, yaw, throttle; };
    double speed=0;
    Observation last{};
    Command command{};
    struct Waypoint {
        Camera position;
        double radius;
    };
    vector<Waypoint> route;
    unsigned next=0;
    double rotateSpeed=0, clearance=0;
    bool departing=false, land=false, rollout=false, gearRequested=false;
    bool touched=false;
    optional<PilotMind> mind;
    int subjectIndex=-1;
    double sampleTime=0;
    V subjectVelocity{};
    double subjectAirspeed=0;
    bool judged=false;
    pilot::Score score;
    double breakDirection=1;
    double dodge=1;
    bool breaking=false;

    void plan(const pilot::Element &node,Kind kind,bool ground,const Camera &start,FlightHold &h){
        auto fields=node.attrs;
        bool car=kind==Kind::Car, wing=kind==Kind::Wing;
        if(fields.contains("objective") || fields.contains("subject") ||
           fields.contains("caution") || fields.contains("commitment")){
            if(!wing || ground)throw runtime_error("Pilot objectives require an airborne fixed wing");
            mind.emplace().configure(fields);
        }
        departing=ground && !car;
        Attributes a{fields};
        if(wing && departing){
            rotateSpeed=a.num("rotateSpeed");
            fields.erase("rotateSpeed");
            if(rotateSpeed<=0 || !fields.contains("altitude"))throw runtime_error("Expected rotation speed and climb altitude");
        }
        if(!wing){
            speed=a.num("groundSpeed");
            fields.erase("groundSpeed");
            if(speed<0 || speed>100 || (car && fields.contains("altitude")))
                throw runtime_error("Invalid expert ground course");
            for(auto &[name,value]:fields)
                if(name!="heading" && name!="altitude")throw runtime_error("Unexpected expert field "+name);
            h.read(fields);
        }else configure(fields,h);
        if(departing && (!h.altitude || *h.altitude<=start.alt || rotateSpeed>speed))
            throw runtime_error("Invalid expert departure");
        if(node.children.size()>64)throw runtime_error("Too many expert waypoints");
        for(auto &p:node.children){
            if(land || !p.children.empty() || (p.tag!="waypoint" && p.tag!="land") || (car && p.tag=="land"))
                throw runtime_error("Expected waypoints and optional final landing");
            land=p.tag=="land";
            Attributes f{p.attrs};
            double east=f.num("east"), north=f.num("north");
            if(hypot(east,north)>200000)throw runtime_error("Expert waypoint beyond 200 km");
            Waypoint point{start,f.num("radius",wing?"150":"3")};
            point.position.translate(east,north);
            if(!car && !land)point.position.alt=f.num("altitude");
            if(!f.fields.empty() || point.radius<=0 || point.radius>5000 ||
               point.position.alt < -1000 || point.position.alt>100000)
                throw runtime_error("Invalid expert waypoint");
            route.push_back(point);
        }
        if(mind && mind->mission==PilotMind::Patrol && route.size()<2)
            throw runtime_error("Patrol requires at least two waypoints");
        if(mind && mind->mission!=PilotMind::Route && land)
            throw runtime_error("Landing requires a route objective");
    }

    void configure(map<string,string> fields, FlightHold &hold){
        Attributes a{fields};
        double target=a.num("airspeed");
        if(!(target>0 && target<=1500))throw runtime_error("Invalid expert pilot airspeed");
        fields.erase("airspeed");
        for(auto &[name,value]:fields)
            if(name!="heading" && name!="altitude")throw runtime_error("Unknown expert pilot field "+name);
        hold.read(fields);
        speed=target;
    }

    Command fly(Observation o, FlightHold &h, double pitchGain, double dt, bool directJet=false){
        last=o;
        double heading=h.targetHeading, altitude=h.targetAltitude, target=speed,bankLimit=.35;
        double turnGain=1.6, bankLead=0;
        if(mind && !land){
            auto &m=*mind;
            if(m.skill==PilotMind::Pursue || m.skill==PilotMind::Evade){
                // Sport transponder samples are held between observation ticks.
                V relative=m.offset+m.velocity*sampleTime;
                double distance=relative.length();
                double bearing=atan2(relative.x,relative.y);
                bankLimit=.70;
                if(m.skill==PilotMind::Pursue){
                    // Anticipate a moving bearing instead of waiting for a
                    // large heading error. Fade extra bank at low airspeed.
                    double rate=(relative.y*m.velocity.x-relative.x*m.velocity.y)/
                                max(10000.,relative.x*relative.x+relative.y*relative.y);
                    bankLead=clamp(8.*rate,-.72,.72);
                    turnGain=3.;
                    bankLimit=.70+.15*clamp((o.speed/speed-.85)/.15,0.,1.);
                    double closing=-relative.dot(m.velocity)/max(1.,distance);
                    // If coasting would crowd the other aircraft, follow
                    // behind its turn and take the longer outside path.
                    // A crossing approach also has high radial closure, but
                    // needs no extra detour at matched speeds.
                    double lag=clamp((275.-distance+9.*closing)/80.,0.,1.)*
                               clamp((o.speed-subjectAirspeed)/10.,0.,1.);
                    double trail=min(2.5,.85*distance/max(1.,subjectVelocity.length()));
                    V aim=relative+subjectVelocity*(1.2-lag*(1.2+trail));
                    heading=atan2(aim.x,aim.y);
                    bankLead*=1.-lag;
                    double slot=375.-50.*m.commitment+20.*m.preference();
                    // At the same bank, turn radius grows with TAS squared.
                    // Ease off while misaligned, then match observed pace
                    // before requesting extra speed to regain the slot.
                    double alignment=clamp(1.-abs(remainder(heading-o.heading,2*pi)),0.,1.);
                    double straight=clamp(1.-abs(o.bank),0.,1.)*alignment;
                    double ceiling=speed*(1.18+.17*straight);
                    // Preserve power during banked turns when pitch trim
                    // must be managed directly without an inner loop.
                    double turnCost=clamp((o.speed/150.-1.)*.4,0.,.25);
                    if(directJet)turnCost*=.5*(1.-alignment);
                    ceiling-=speed*turnCost*(1.-straight);
                    // Budget coasting distance for excess closure, which
                    // increases quadratically at a fixed deceleration.
                    double excess=max(0.,min(closing,o.speed-subjectAirspeed));
                    double coast=excess*excess/(2.*(directJet?4.5:2.5));
                    target=clamp(subjectAirspeed+.12*(distance-5.*closing-coast-slot)-lag*20.,speed*.78,ceiling);
                    altitude=o.altitude+relative.z;
                }else{
                    // Pick the shorter way out on entry. Alternate on a tie.
                    double away=remainder(bearing+pi-o.heading,2*pi);
                    if(!breaking && distance<550){
                        breaking=true;
                        if(abs(away)>.15)dodge=away>0?-1.:1.;
                        else if(m.closeApproach)dodge=m.preference()<0?-1.:1.;
                    }
                    if(breaking && distance>680){breaking=false;dodge=-dodge;}
                    // A sustained turn lets the other pilot follow a shorter
                    // arc. Straighten as the gap opens and recover beyond 680 m.
                    double closing=-relative.dot(m.velocity)/max(distance,1.);
                    double pressure=breaking?clamp((430.-distance+3.*closing)/220.,0.,1.):0.;
                    heading=bearing+pi+dodge*pressure*(.65+.10*m.preference());
                    target=breaking?speed*(1.18+.14*m.commitment+.025*m.preference()):speed;
                    altitude+=dodge*pressure*35;
                }
            }else if(m.skill==PilotMind::Escort){
                // Look ahead along the observed velocity and maintain a trailing slot.
                V relative=m.offset+m.velocity*sampleTime;
                V lead=subjectVelocity;
                double along=hypot(lead.x,lead.y);
                if(along>1){
                    V direction{lead.x/along,lead.y/along,0};
                    V slot=relative-direction*(200+100*m.caution);
                    V aim=slot+direction*max(300.,along*5);
                    heading=atan2(aim.x,aim.y);
                    target=clamp(subjectAirspeed+.08*slot.dot(direction),speed*.90,speed*1.10);
                }
                altitude=o.altitude+relative.z;
            }else if(m.skill==PilotMind::Separate){
                heading=o.heading+.35*breakDirection;
                altitude=o.altitude+20;
            }else if(m.skill==PilotMind::Conserve){
                altitude=min(altitude,o.altitude);
                target=clamp(o.speed,speed*.92,speed);
            }else if(m.mission==PilotMind::Pursue && m.skill==PilotMind::Route && m.dwell>1.){
                // No contact. Cover more ground on the assigned heading
                // without using the referee's range or the unseen peer.
                target=speed*(1.+.25*m.commitment);
            }
        }
        double turn=remainder(heading-o.heading,2*pi);
        double bank=clamp(turnGain*turn+bankLead,-bankLimit,bankLimit);
        double error=target-o.speed;
        // Reduce climb demand when falling behind on speed. The trim lever
        // is the initial power estimate, then integrate within lever travel.
        double climb=clamp(.25*(altitude-o.altitude),-4.,4.);
        // An infeasible acceleration request may postpone a climb, but it
        // must not command descent below the requested altitude.
        climb=min(climb,clamp(6.-error,0.,4.));
        double power=h.collective+.035*error+.025*climb;
        if((power<1 || error<0) && (power>0 || error>0))
            h.collective=clamp(h.collective+.006*dt*error,0.,1.);
        double pitch=h.trimPitch+clamp(.02*(climb-o.climb),-.12,.12)-o.nose;
        h.pitchBias=clamp(h.pitchBias+dt*pitch,-.45,.45);
        // Allow steady trim to offset thrust changes without amplifying
        // the faster pitch and rate feedback on direct surfaces.
        double bias=h.pitchBias;
        if(directJet && mind && mind->skill==PilotMind::Pursue)bias*=2.;
        command={clamp(3*(bank-o.bank)-o.rates.x,-1.,1.),
                 pitchGain*clamp(3*pitch+.45*o.rates.y+bias,-1.,1.),
                 0.,clamp(power,0.,1.)};
        return command;
    }
};
}
