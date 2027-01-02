#pragma once
#include "controls.h"
#include "src/core/xml_element.h"
#include <iostream>
#include <set>

namespace input {
struct ControllerSuggestion {
    int action;
    string code, reason;
    bool selected=false;
    string conflict;
};
struct ControllerPlan {
    string role="Unknown", confidence="Uncertain";
    vector<ControllerSuggestion> suggestions;
};
inline string controllerSummary(const Joystick &j){
    return (j.product.empty()?string("Unknown VID/PID"):j.product)+"   /   "+
        to_string(j.axes.size())+" axes, "+to_string(j.buttons.size())+" buttons, "+
        to_string(j.hats.size())+" POV   /   DirectInput "+to_string(GET_DIDEVICE_TYPE(j.type))+
        "."+to_string(GET_DIDEVICE_SUBTYPE(j.type));
}
inline string controllerAxisName(DWORD offset){
    static constexpr const char *names[]={"X","Y","Z","Rx","Ry","Rz","Slider0","Slider1"};
    return offset%4==0 && offset/4<size(names)?names[offset/4]:"Unknown";
}

namespace catalog {
inline constexpr pair<const char*,int> axisActions[]={
    {"PrimaryX",PrimaryX},{"PrimaryY",PrimaryY},{"PowerLever",PowerLever},{"Roll",Roll},{"Pitch",Pitch},
    {"Rudder",Rudder},{"Throttle",Throttle},{"EngineLever",EngineLever},{"Collective",Collective},
    {"LeftToe",LeftToe},{"RightToe",RightToe},{"Steering",Steering},{"Accelerator",Accelerator},
    {"CarBrake",CarBrake},{"Clutch",Clutch},{"Brake",Brake},{"WheelBrake",WheelBrake},
    {"PropLeftPower",PropLeftPower},{"PropRightPower",PropRightPower},
    {"PropLeftRPM",PropLeftRPM},{"PropRightRPM",PropRightRPM},{"PropLeftMix",PropLeftMix},
    {"PropRightMix",PropRightMix},{"LookHorizontal",LookHorizontal},{"LookVertical",LookVertical}
};
inline bool has(const vector<DWORD>& offsets,DWORD id){
    return find(offsets.begin(),offsets.end(),id)!=offsets.end();
}
inline string roleOf(const Joystick &j){
    string name=j.name+" "+j.productName;
    for(auto &c:name)c=char(tolower((unsigned char)c));
    auto mentions=[&](const char *s){return name.find(s)!=string::npos;};
    auto type=GET_DIDEVICE_TYPE(j.type),sub=GET_DIDEVICE_SUBTYPE(j.type);
    if(mentions("rudder") || (type==DI8DEVTYPE_SUPPLEMENTAL && sub==DI8DEVTYPESUPPLEMENTAL_RUDDERPEDALS))
        return "RudderPedals";
    if(mentions("wheel") || type==DI8DEVTYPE_DRIVING)return "RacingWheel";
    if(mentions("gamepad") || mentions("xbox") || type==DI8DEVTYPE_GAMEPAD)return "Gamepad";
    bool stick=mentions("joystick")||mentions("flight stick")||mentions("flightstick")||mentions("yoke");
    if(!stick && (mentions("throttle")||mentions("quadrant")||
        (type==DI8DEVTYPE_SUPPLEMENTAL && (sub==DI8DEVTYPESUPPLEMENTAL_THROTTLE ||
                                            sub==DI8DEVTYPESUPPLEMENTAL_SPLITTHROTTLE))))
        return "Throttle";
    if(stick || type==DI8DEVTYPE_FLIGHT)return "FlightStick";
    return "Unknown";
}
// Prefer explicit hardware terminology over DirectInput slot conventions.
// Unlabelled combined pedal and split throttle layouts need user guidance.
inline int labelledAction(string name,const string &role){
    for(auto &c:name)c=char(tolower((unsigned char)c));
    auto hasWord=[&](const char *word){return name.find(word)!=string::npos;};
    if(role=="RacingWheel"){
        if(hasWord("accelerator") || hasWord("gas pedal") || hasWord("throttle"))return Accelerator;
        if(hasWord("brake") && !hasWord("hand"))return CarBrake;
        if(hasWord("clutch"))return Clutch;
        if(hasWord("steer") || hasWord("wheel"))return Steering;
    }
    if(role=="RudderPedals"){
        if(hasWord("left") && (hasWord("toe") || hasWord("brake")))return LeftToe;
        if(hasWord("right") && (hasWord("toe") || hasWord("brake")))return RightToe;
        if(hasWord("rudder"))return Rudder;
    }
    if(role=="Throttle" && hasWord("throttle")){
        if(hasWord("left"))return PropLeftPower;
        if(hasWord("right"))return PropRightPower;
        return PowerLever;
    }
    return -1;
}
inline int number(const string &s,int minValue,int maxValue){
    if(s.empty() || s.size()>3 || s.find_first_not_of("0123456789")!=string::npos)
        throw runtime_error("Expected a small positive number or zero");
    int value=stoi(s);
    if(value<minValue || value>maxValue)throw runtime_error("Index outside DirectInput layout");
    return value;
}
inline DWORD axisId(const string &s){
    for(DWORD off=0;off<32;off+=4)if(controllerAxisName(off)==s)return off;
    throw runtime_error("Invalid axis "+s);
}
struct Layout {
    string role, product;
    vector<DWORD> axes;
    int buttons=0,hats=0;
    struct Binding {
        int action;
        DWORD offset;
        string suffix;
    };
    vector<Binding> bindings;
    bool matches(const Joystick &j)const{
        return product==j.product && axes==j.axes && buttons==int(j.buttons.size()) && hats==int(j.hats.size());
    }
};
inline Layout parse(const pilot::Element &root){
    Layout l;
    for(auto &[attr,value]:root.attrs)
        if(attr!="Role" && attr!="Product" && attr!="Axes" && attr!="Buttons" && attr!="Hats")
            throw runtime_error("Unknown controller attribute "+attr);
    l.role=root.attr("Role");
    l.product=root.attr("Product");
    static const set<string> roles={"FlightStick","Throttle","RudderPedals","RacingWheel","Gamepad","Unknown"};
    if(root.tag!="Controller" || !roles.contains(l.role) || root.children.empty() || root.children.size()>128)
        throw runtime_error("Bad controller role or empty/oversized layout");
    if(!l.product.empty()){
        if(l.product.size()!=9 || l.product[4]!=':' || l.product.substr(0,4).find_first_not_of("0123456789ABCDEF")!=string::npos ||
           l.product.substr(5).find_first_not_of("0123456789ABCDEF")!=string::npos)
            throw runtime_error("Expected uppercase VID:PID");
        if(!root.attrs.contains("Axes"))throw runtime_error("Missing Axes");
        istringstream ids(root.attr("Axes"));
        for(string s;ids>>s;){
            DWORD off=axisId(s);
            if(has(l.axes,off))throw runtime_error("Repeated axis "+s);
            l.axes.push_back(off);
        }
        sort(l.axes.begin(),l.axes.end());
        l.buttons=number(root.attr("Buttons"),0,128);
        l.hats=number(root.attr("Hats"),0,4);
    }else if(root.attrs.contains("Axes") || root.attrs.contains("Buttons") || root.attrs.contains("Hats") ||
             root.attrs.contains("Product") || l.role=="Unknown")throw runtime_error("Missing Product");
    set<int> seen;
    auto bind=[&](int action,DWORD off,string suffix){
        if(!seen.insert(action).second)throw runtime_error("Duplicate action");
        l.bindings.push_back({action,off,suffix});
    };
    for(auto &b:root.children){
        for(auto &[attr,value]:b.attrs)
            if(attr!="Id" && attr!="Action" && !(b.tag=="Axis" && attr=="Mode"))
                throw runtime_error("Unknown binding attribute "+attr);
        if(!b.children.empty())throw runtime_error("Unexpected nested controller definition");
        auto action=b.attr("Action"),id=b.attr("Id");
        if(b.tag=="Axis"){
            DWORD off=axisId(id);
            auto mode=b.attr("Mode","full");
            if(mode!="full" && mode!="reverse")throw runtime_error("Bad axis direction");
            if(!l.product.empty() && !has(l.axes,off))throw runtime_error("Axis missing from layout");
            int dest=-1;
            for(auto &[name,a]:axisActions)if(action==name)dest=a;
            if(dest<0)throw runtime_error("Unsupported axis action "+action);
            bind(dest,off,mode);
        }else if(b.tag=="Hat" && (action=="NormalPOV" || action=="OrbitPOV")){
            int n=number(id,0,l.product.empty()?3:l.hats-1);
            for(int d=0;d<4;++d)bind((action=="NormalPOV"?NormalHatUp:OrbitHatUp)+d,DIJOFS_POV(n),"p"+to_string(d));
        }else if(b.tag=="Button" && action=="PrimaryTrigger" && !l.product.empty()){
            int n=number(id,1,l.buttons);
            bind(PrimaryTrigger,DIJOFS_BUTTON(n-1),"");
        }else throw runtime_error("Unsupported controller binding "+action);
    }
    return l;
}
struct Library {
    vector<Layout> layouts;
    void load(const filesystem::path &dir,bool strict=false){
        error_code ec;
        if(!filesystem::is_directory(dir,ec)){
            if(strict)throw runtime_error("Controller directory unavailable");
            return;
        }
        vector<filesystem::path> files;
        for(filesystem::directory_iterator it(dir,ec),end;!ec && it!=end;it.increment(ec))
            if(!_wcsicmp(it->path().extension().c_str(),L".xml"))files.push_back(it->path());
        sort(files.begin(),files.end());
        for(auto &p:files){
            try{
                if(filesystem::file_size(p)>65536)throw runtime_error("Oversized controller XML");
                layouts.push_back(parse(pilot::Element::read(p)));
            }catch(const exception &e){
                if(strict)throw;
                cerr<<"Skipping controller template "<<p.string()<<": "<<e.what()<<endl;
            }
        }
    }
    ControllerPlan plan(const Joystick &j)const{
        ControllerPlan p;
        p.role=roleOf(j);
        const Layout *exact=nullptr,*generic=nullptr;
        bool productMismatch=false;
        for(auto &l:layouts){
            if(l.product.empty()){
                if(l.role==p.role)generic=&l;
            }else if(l.product==j.product){
                if(l.matches(j))exact=&l;
                else productMismatch=true;
            }
        }
        if(productMismatch && !exact)return p;
        auto layout=exact?exact:generic;
        if(!layout)return p;
        p.role=layout->role;
        map<int,vector<DWORD>> labelled;
        if(!exact)for(auto &[off,name]:j.axisNames){
            int a=labelledAction(name,p.role);
            if(a>=0 && has(j.axes,off))labelled[a].push_back(off);
        }
        bool twin=labelled.contains(PropLeftPower) && labelled.contains(PropRightPower) &&
                  labelled.at(PropLeftPower).size()==1 && labelled.at(PropRightPower).size()==1;
        for(auto &[a,offsets]:labelled){
            if(offsets.size()!=1 || (!twin && (a==PropLeftPower || a==PropRightPower)))continue;
            if(twin && a==PowerLever)continue;
            auto off=offsets.front();
            p.suggestions.push_back({a,j.prefix+to_string(off)+(p.role=="Throttle"?"reverse":"full"),
                                     "Axis label / "+j.axisNames.at(off)});
        }
        for(auto &b:layout->bindings){
            auto off=b.offset;
            string reason=exact?"Product + layout":"Role + axis convention";
            if(off<32){
                if(!exact){
                    if(labelled.contains(b.action))continue;
                    if(b.action==PowerLever && (labelled.contains(PropLeftPower) ||
                        labelled.contains(PropRightPower)))continue;
                    if(p.role=="Throttle" && j.axes.size()==1 && b.action==PowerLever)off=j.axes.front();
                    if(p.role=="RudderPedals"){
                        if(b.action==Rudder && j.axes.size()==1)off=j.axes.front();
                        if(b.action!=Rudder && j.axes.size()<3)continue;
                    }
                    if(auto it=j.axisNames.find(off);it!=j.axisNames.end() &&
                       labelledAction(it->second,p.role)>=0)continue;
                }
                if(!has(j.axes,off))continue;
                reason+=" / "+controllerAxisName(off);
            }else if(off<48){
                if(!has(j.hats,off))continue;
                reason+=" / POV";
            }else{
                if(!has(j.buttons,off))continue;
                reason="Optional trigger, confirm manually";
            }
            p.suggestions.push_back({b.action,j.prefix+to_string(off)+b.suffix,reason});
        }
        if(!p.suggestions.empty())p.confidence=exact?"Verified":"Probable";
        return p;
    }
};
} // namespace catalog

inline ControllerPlan controllerPlan(const Joystick &j){
    static const catalog::Library definitions=[](){
        catalog::Library files;
        files.load("controllers");
        files.load(profile().parent_path()/"controllers");
        return files;
    }();
    return definitions.plan(j);
}

inline void exportControllerTemplate(const Joystick &j,const Mapping &m,const filesystem::path &file){
    if(j.product.empty())throw runtime_error("This controller has no stable product identifier.");
    if(_wcsicmp(file.extension().c_str(),L".xml"))throw runtime_error("Choose an XML filename.");
    auto role=controllerPlan(j).role;
    ostringstream out;
    out<<"<Controller Role=\""<<role<<"\" Product=\""<<j.product<<"\" Axes=\"";
    for(size_t i=0;i<j.axes.size();++i)out<<(i?" ":"")<<controllerAxisName(j.axes[i]);
    out<<"\" Buttons=\""<<j.buttons.size()<<"\" Hats=\""<<j.hats.size()<<"\">\n";
    int count=0;
    auto bound=[&](int action,string code){
        return find(m[action].begin(),m[action].end(),j.prefix+code)!=m[action].end();
    };
    for(auto &[key,a]:catalog::axisActions){
        for(auto off:j.axes){
            bool reverse=bound(a,to_string(off)+"reverse");
            if(!reverse && !bound(a,to_string(off)+"full"))continue;
            out<<"  <Axis Id=\""<<controllerAxisName(off)<<"\" Action=\""<<key<<"\" Mode=\""<<(reverse?"reverse":"full")<<"\" />\n";
            ++count;
            break;
        }
    }
    for(int a:{NormalHatUp,OrbitHatUp}){
        for(auto off:j.hats){
            int d=0;
            while(d<4 && bound(a+d,to_string(off)+"p"+to_string(d)))++d;
            if(d!=4)continue;
            out<<"  <Hat Id=\""<<(off-DIJOFS_POV(0))/4<<"\" Action=\""<<(a==NormalHatUp?"NormalPOV":"OrbitPOV")<<"\" />\n";
            ++count;
            break;
        }
    }
    for(auto off:j.buttons)if(bound(PrimaryTrigger,to_string(off))){
        out<<"  <Button Id=\""<<off-DIJOFS_BUTTON(0)+1<<"\" Action=\"PrimaryTrigger\" />\n";
        ++count;
        break;
    }
    if(!count)throw runtime_error("No portable axis, complete POV or primary trigger assignments for this device.");
    out<<"</Controller>\n";
    if(file.has_parent_path())filesystem::create_directories(file.parent_path());
    auto staging=file;
    staging+=L".tmp";
    ofstream f(staging);
    f<<out.str();
    f.close();
    if(!f)throw runtime_error("Cannot save controller template.");
    catalog::parse(pilot::Element::read(staging));
    filesystem::rename(staging,file);
}

inline void controllerInventory(ostream &out){
    out<<sticks.size()<<" connected DirectInput controllers"<<endl;
    for(auto &j:sticks){
        auto plan=controllerPlan(j);
        out<<j.name<<" / "<<controllerSummary(j)<<" / "<<plan.role<<" / "<<plan.confidence<<endl;
        for(auto off:j.axes){
            auto [page,id]=j.axisUsage.at(off);
            out<<"  "<<controllerAxisName(off)<<" / "<<j.axisNames.at(off)<<" / HID "<<page<<":"<<id<<endl;
        }
        for(auto &s:plan.suggestions)
            out<<"  "<<actions[s.action].name<<" <- "<<s.code.substr(j.prefix.size())<<" ("<<s.reason<<")"<<endl;
    }
}
inline void testControllerCatalog(){
    auto check=[](bool ok,const char *msg){if(!ok)throw runtime_error(msg);};
    catalog::Library shipped;
    shipped.load("controllers",true);
    Joystick joy;
    joy.prefix="joy{fixture}/";
    joy.name="Universal game controller";
    joy.axes={0,4,20,24};
    joy.buttons.resize(16);
    for(int i=0;i<16;++i)joy.buttons[i]=DIJOFS_BUTTON(i);
    joy.hats={DIJOFS_POV(0)};
    check(shipped.plan(joy).suggestions.empty(),"Generic name guessed as joystick");
    joy.name="Sample JOYSTICK";
    auto plan=shipped.plan(joy);
    auto match=[](const ControllerPlan &p,int a,const string &code){
        return any_of(p.suggestions.begin(),p.suggestions.end(),[&](const auto &s){
            return s.action==a && s.code=="joy{fixture}/"+code;
        });
    };
    check(plan.confidence=="Probable" && match(plan,PrimaryY,"4full") &&
          match(plan,NormalHatRight,"32p1"),"Generic flight stick defaults");
    joy.name="Renamed controller";
    joy.product="044F:B10A";
    plan=shipped.plan(joy);
    check(plan.confidence=="Verified" && match(plan,PrimaryX,"0full") &&
          match(plan,Rudder,"20full") && match(plan,PrimaryTrigger,"48"),"Measured flight stick");
    joy.buttons.pop_back();
    check(shipped.plan(joy).suggestions.empty(),"Mismatched product layout");
    joy.product.clear();
    joy.name="Throttle";
    joy.axes={24};
    check(match(shipped.plan(joy),PowerLever,"24reverse"),"Single-axis lever");
    joy.axes={0,8};
    joy.axisNames={{0,"Right throttle"},{8,"Left throttle"}};
    auto pairPlan=shipped.plan(joy);
    check(pairPlan.suggestions.size()==2 && match(pairPlan,PropLeftPower,"8reverse") &&
          match(pairPlan,PropRightPower,"0reverse"),"Named twin throttle axes");
    joy.axisNames.clear();
    joy.name="Gaming wheel";
    joy.axes={0};
    check(match(shipped.plan(joy),Steering,"0full"),"Wheel steering");
    joy.axes={0,8};
    joy.axisNames[8]="Brake pedal";
    check(match(shipped.plan(joy),CarBrake,"8full"),"Named brake axis");
    joy.name="Rudder pedals";
    joy.axes={0};
    auto single=shipped.plan(joy);
    check(single.suggestions.size()==1 && match(single,Rudder,"0full"),"Single rudder axis");
    joy.axisNames.clear();
    joy.name="Controller";
    joy.product="068E:00F1";
    joy.buttons.resize(19);
    joy.axes={0,4,8};
    check(match(shipped.plan(joy),PowerLever,"8reverse"),"Dedicated throttle");
    joy.product="4098:BEF0";
    joy.axes={12,16,20};
    joy.hats.clear();
    joy.buttons.resize(15);
    plan=shipped.plan(joy);
    check(match(plan,LeftToe,"16full") && match(plan,RightToe,"12full"),"Measured toe axes");
    pilot::Element bad;
    bad.tag="Controller";
    bad.attrs["Role"]="FlightStick";
    auto &axis=bad.children.emplace_back();
    axis.tag="Axis";
    axis.attrs={{"Id","Z"},{"Action","PrimaryX"},{"Mode","sideways"}};
    bool rejected=false;
    try{catalog::parse(bad);}catch(const runtime_error&){rejected=true;}
    check(rejected,"Invalid direction accepted");
    Mapping m{};
    m[Rudder][0]=joy.prefix+"20reverse";
    auto file=filesystem::temp_directory_path()/("sim-controller-"+to_string(GetCurrentProcessId())+"-"+to_string(GetTickCount64())+".xml");
    exportControllerTemplate(joy,m,file);
    catalog::Library copy;
    copy.layouts.push_back(catalog::parse(pilot::Element::read(file)));
    filesystem::remove(file);
    joy.prefix="joy{new}/";
    plan=copy.plan(joy);
    check(plan.suggestions.size()==1 && plan.suggestions[0].code=="joy{new}/20reverse","Template portability");
}
} // namespace input
