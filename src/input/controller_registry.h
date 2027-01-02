#pragma once
#include "vehicle_actions.h"
#include "controller_catalog.h"
#include <set>

namespace input {
// Stored with the actor bindings so accepting or cancelling is a single transaction.
struct ControllerRegistry {
    struct Device {
        string product,layout,role;
        bool ignored=false;
    };
    map<string,Device> devices;
    map<int,string> automatic;
    set<int> edited;
    Calibrations calibrations;

    static string layout(const Joystick &j){
        string s;
        for(auto *list:{&j.axes,&j.buttons,&j.hats}){
            for(auto n:*list)s+=to_string(n)+",";
            s+="/";
        }
        return s;
    }
    static bool uses(const Profiles &p,const string &prefix){
        auto rowUses=[&](auto &row){
            return any_of(row.begin(),row.end(),[&](auto &key){return baseBinding(key).starts_with(prefix);});
        };
        for(auto &row:p.global)if(rowUses(row))return true;
        for(auto &[scope,rows]:p.layers)for(auto &[a,row]:rows)if(rowUses(row))return true;
        return false;
    }
    bool unseen(int i,const Profiles &p)const{
        auto &j=sticks.at(i);
        auto it=devices.find(j.prefix);
        // Early versions saved a device record even for Apply with zero checks.
        if(it!=devices.end() && it->second.ignored)return false;
        return !uses(p,j.prefix);
    }
    void remember(int i,bool ignored=false){
        auto &j=sticks.at(i);
        devices[j.prefix]={j.product,layout(j),controllerPlan(j).role,ignored};
    }
    void ignore(int i){remember(i,true);}
    void manual(int a){automatic.erase(a);edited.insert(a);}
    void captureExisting(const Profiles &p){
        for(int i=0;i<int(sticks.size());++i)
            if(!devices.contains(sticks[i].prefix) && uses(p,sticks[i].prefix))remember(i);
    }
    string prior(int i)const{
        auto &j=sticks.at(i);
        if(j.product.empty() || j.product=="0000:0000" || devices.contains(j.prefix))return {};
        auto shape=layout(j);
        auto same=[&](auto &k){return k.product==j.product && layout(k)==shape;};
        if(count_if(sticks.begin(),sticks.end(),same)!=1)return {};
        string key;
        for(auto &[prefix,d]:devices)if(j.product==d.product && shape==d.layout){
            if(!key.empty() || d.ignored)return {};
            key=prefix;
        }
        return key;
    }
    bool canReconnect(int i)const{return !prior(i).empty();}
    void reconnect(int i,Profiles &p){
        auto old=prior(i);
        auto &key=sticks.at(i).prefix;
        if(old.empty() || uses(p,key))throw runtime_error("Cannot uniquely identify the previous controller.");
        auto replace=[&](string &id){
            auto bare=baseBinding(id);
            if(bare.starts_with(old))id.replace(id.size()-bare.size(),old.size(),key);
        };
        for(auto &row:p.global)for(auto &id:row)replace(id);
        for(auto &[scope,rows]:p.layers)for(auto &[a,row]:rows)for(auto &id:row)replace(id);
        for(auto &[a,id]:automatic)replace(id);
        Calibrations next;
        for(auto &[id,c]:calibrations){
            string changed=id;
            replace(changed);
            next.emplace(changed,c);
        }
        calibrations=move(next);
        devices.erase(old);
        remember(i);
    }

    static bool hat(int a){return a>=NormalHatUp && a<=OrbitHatLeft;}
    static bool sameSource(const string &x,const string &y){
        return calibrationKey(baseBinding(x))==calibrationKey(baseBinding(y));
    }
    static bool dedicated(const string &role,int a){
        return (role=="Throttle" && (a==PowerLever || a==Throttle || a==PropLeftPower || a==PropRightPower)) ||
               (role=="RudderPedals" && (a==Rudder || a==LeftToe || a==RightToe)) ||
               (role=="FlightStick" && (a==PrimaryX || a==PrimaryY || hat(a))) ||
               (role=="RacingWheel" && (a==Steering || a==Accelerator || a==CarBrake || a==Clutch));
    }
    // Automatic plans never displace a manual source. A guided change
    // of direction on the same physical lever requires an explicit check.
    int slot(int i,const Profiles &p,const ControllerSuggestion &s)const{
        if(unsigned(s.action)>=Count || !s.code.starts_with(sticks.at(i).prefix))return -1;
        auto &row=p.global[s.action];
        int free=-1;
        for(int n=0;n<2;++n){
            auto &id=row[n];
            if(id.empty()){if(free<0)free=n;continue;}
            if(sameSource(id,s.code) && id==baseBinding(id))return n;
            if(hat(s.action) && id.starts_with("anyhatp"))return n;
            if(!baseBinding(id).starts_with("joy"))continue;
            auto it=automatic.find(s.action);
            if(it==automatic.end() || it->second!=id)return -1;
            return n;
        }
        return free;
    }
    bool canApply(int i,const Profiles &p,const ControllerSuggestion &s)const{return slot(i,p,s)>=0;}
    void review(int i,const Profiles &p,ControllerSuggestion &s)const{
        int n=slot(i,p,s);
        s.selected=false;
        s.conflict.clear();
        if(n<0){s.conflict="Manual binding or full slots. Edit in Controls.";return;}
        auto &old=p.global[s.action][n];
        if(old==s.code){s.conflict="Already assigned";return;}
        if(!old.empty() && !old.starts_with("anyhatp")){
            s.conflict=sameSource(old,s.code)?"Changes axis direction":"Replaces automatic assignment";
            return;
        }
        if(s.action==PrimaryTrigger){s.conflict="Optional trigger. Confirm manually.";return;}
        if(edited.contains(s.action)){s.conflict="Previously edited by you";return;}
        for(int a=0;a<Count;++a){
            if(a==s.action || (hat(a) && hat(s.action)))continue;
            for(auto &id:p.global[a]){
                if(!baseBinding(id).starts_with("joy"))continue;
                if(sameSource(s.code,id)){
                    s.conflict=string("Also used by ")+actions[a].name;
                    return;
                }
                if((s.action==PrimaryX && (a==Roll || a==Steering)) ||
                   (s.action==PrimaryY && a==Pitch) ||
                   (s.action==PowerLever && (a==Throttle || a==Collective || a==Accelerator))){
                    s.conflict=string("Explicit binding wins for ")+actions[a].name;
                    return;
                }
            }
        }
        s.selected=true;
    }
    ControllerPlan plan(int i,const Profiles &p)const{
        auto result=controllerPlan(sticks.at(i));
        set<int> stronger;
        for(int n=0;n<int(sticks.size());++n){
            if(n==i)continue;
            auto saved=devices.find(sticks[n].prefix);
            if(saved!=devices.end() && saved->second.ignored)continue;
            auto other=controllerPlan(sticks[n]);
            for(auto &s:other.suggestions)
                if(dedicated(other.role,s.action) && other.confidence!="Uncertain")stronger.insert(s.action);
        }
        for(auto &s:result.suggestions){
            review(i,p,s);
            if(!s.selected){
                // Prefer a dedicated unit over an earlier automatic fallback.
                // Keep the conflict visible and require confirmation on Apply.
                auto old=automatic.find(s.action);
                if(old!=automatic.end() && !sameSource(old->second,s.code) &&
                   canApply(i,p,s) && dedicated(result.role,s.action) &&
                   !stronger.contains(s.action) && result.confidence!="Uncertain"){
                    for(auto &[prefix,device]:devices)
                        if(old->second.starts_with(prefix) && !dedicated(device.role,s.action))s.selected=true;
                }
                continue;
            }
            if(result.confidence=="Uncertain"){
                s.selected=false;s.conflict="Confirm axis identity";
            }else if(stronger.contains(s.action)){
                s.selected=false;
                s.conflict=dedicated(result.role,s.action)?"Multiple equivalent devices":"Dedicated device detected";
            }
        }
        return result;
    }
    void apply(int i,Profiles &p,const vector<ControllerSuggestion> &rows){
        set<int> actionsSeen;
        for(auto &s:rows)if(s.selected){
            if(!canApply(i,p,s) || !actionsSeen.insert(s.action).second)
                throw runtime_error("Conflicting controller suggestions. Review the selected rows.");
        }
        for(auto &s:rows)if(s.selected){
            p.underlying.erase(s.action);
            auto &id=p.global[s.action][slot(i,p,s)];
            if(id==s.code)continue;
            bool wasManual=edited.contains(s.action) ||
                (!id.empty() && !id.starts_with("anyhatp") && !automatic.contains(s.action));
            id=s.code;
            if(wasManual)manual(s.action);
            else automatic[s.action]=s.code;
        }
        remember(i);
    }
    // Rebuild from the saved rows rather than accumulating device-specific
    // suggestions. Multiple equal candidates require an explicit preference.
    void detect(Profiles &p)const{
        p.clearDetected();
        map<int,vector<pair<int,ControllerSuggestion>>> choices;
        vector<string> roles(sticks.size());
        for(int i=0;i<int(sticks.size());++i){
            auto it=devices.find(sticks[i].prefix);
            auto candidate=plan(i,p);
            roles[i]=candidate.role;
            if((it!=devices.end() && it->second.ignored) || candidate.confidence=="Uncertain")continue;
            for(auto &s:candidate.suggestions){
                if(edited.contains(s.action) || s.action==PrimaryTrigger || s.action==SecondaryTrigger)continue;
                bool wheel=s.action==Steering && candidate.role=="RacingWheel";
                if(wheel || s.selected)choices[s.action].push_back({i,s});
            }
        }
        for(auto &[a,options]:choices){
            if(options.size()!=1)continue;
            auto &[i,s]=options.front();
            auto &row=p.global[a];
            if(a==Steering && roles[i]=="RacingWheel" && !row[0].empty()){
                if(!row[1].empty() || !row[0].starts_with("joy") ||
                   !(row[0].ends_with("full") || row[0].ends_with("reverse")))continue;
                if(row[0].starts_with(sticks[i].prefix))continue;
                p.underlying[a]=row;
                row[1]=row[0];
                row[0]=s.code;
                continue;
            }
            if(!s.selected)continue;
            int n=slot(i,p,s);
            if(n<0 || row[n]==s.code)continue;
            p.underlying[a]=row;
            row[n]=s.code;
        }
    }
    string serialize()const{
        ostringstream out;
        for(auto &[key,d]:devices)
            out<<"@device "<<quoted(key)<<' '<<quoted(d.product)<<' '<<quoted(d.layout)<<' '
               <<quoted(d.role)<<' '<<d.ignored<<'\n';
        for(auto &[a,id]:automatic)out<<"@auto "<<quoted(actions[a].name)<<' '<<quoted(id)<<'\n';
        for(int a:edited)out<<"@manual "<<quoted(actions[a].name)<<'\n';
        saveCalibrations(out,calibrations);
        return out.str();
    }
    void load(const filesystem::path &path,const Profiles &p){
        *this={};
        ifstream in(path);
        string line;
        while(getline(in,line) && line!="@controllers-v1"){}
        while(getline(in,line)){
            istringstream row(line);
            string tag,key,value;
            if(!(row>>tag))continue;
            if(tag=="@calibration"){loadCalibration(row,calibrations);continue;}
            if(!(row>>quoted(key)))throw runtime_error("Missing controller record key");
            if(tag=="@device"){
                Device d;
                if(!(row>>quoted(d.product)>>quoted(d.layout)>>quoted(d.role)>>d.ignored) ||
                   !key.starts_with("joy{") || !key.ends_with("}/") || devices.contains(key))
                    throw runtime_error("Invalid controller device record");
                devices.emplace(key,move(d));
            }else if(tag=="@auto" || tag=="@manual"){
                if(tag=="@auto" && !(row>>quoted(value)))throw runtime_error("Missing automatic binding");
                for(int a=0;a<Count;++a)if(key==actions[a].name){
                    if(tag=="@manual")manual(a);
                    else if(!edited.contains(a) && value.starts_with("joy") &&
                            find(p.global[a].begin(),p.global[a].end(),value)!=p.global[a].end())automatic[a]=value;
                    break;
                }
            }else throw runtime_error("Unknown controller metadata "+tag);
        }
    }
};
inline ControllerRegistry controllerRegistry;
inline void refreshControllers(){
    controllerRegistry.detect(profiles);
    bindings=profiles.global;
    selectConnectedAxes(bindings);
}
inline void loadControllerRegistry(){
    controllerRegistry.load(profile(),profiles);
    calibrations=controllerRegistry.calibrations;
}
} // namespace input
