#include "lab.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <algorithm>
#include <set>
#include <cmath>
#include <cstring>
#include <windows.h>
namespace lab
{
void csv(const Result &r, ostream &out)
{
    vector<string> keys = {r.x, r.y, "Valid"};
    set<string> seen(keys.begin(), keys.end());
    for (auto &row : r.rows)
        for (auto &[k, v] : row)
            if (seen.insert(k).second)
                keys.push_back(k);
    for (size_t i = 0; i < keys.size(); i++)
        out << (i ? "," : "") << keys[i];
    out << setprecision(11) << "\n";
    for (auto &row : r.rows)
    {
        for (size_t i = 0; i < keys.size(); i++)
        {
            if (i)
                out << ",";
            if (row.count(keys[i]))
                out << row.at(keys[i]);
        }
        out << "\n";
    }
    if (!out)
        throw runtime_error("Could not write CSV");
}
Result readCSV(const fs::path &file, string x, string y)
{
    Result r;
    r.x = x;
    r.y = y;
    ifstream f(file);
    string line, field;
    vector<string> keys;
    if (!getline(f, line))
        throw runtime_error("Cannot read CSV");
    istringstream header(line);
    while (getline(header, field, ','))
        keys.push_back(field);
    while (getline(f, line))
    {
        if (line.empty())
            continue;
        Row row;
        istringstream s(line);
        size_t i = 0;
        while (getline(s, field, ',') && i < keys.size())
        {
            if (!field.empty())
                row[keys[i]] = numeric(field);
            i++;
        }
        if (!row.count("Valid"))
            row["Valid"] = 1;
        if (!row.count(x) || (!row.count(y) && row["Valid"]))
            throw runtime_error("CSV needs columns " + x + " and " + y);
        r.rows.push_back(move(row));
    }
    if (r.rows.empty())
        throw runtime_error("Empty reference");
    return r;
}
void saveVariant(const Result &r, const fs::path &file)
{
    if (fs::last_write_time(r.source) != r.modified)
        throw runtime_error("Vehicle changed on disk. Reload before saving.");
    if (!fs::equivalent(fs::absolute(file).parent_path(), fs::path(r.source).parent_path()))
        throw runtime_error("Save next to the source .veh to retain relative asset paths");
    if (fs::exists(file))
        throw runtime_error("Choose a new file. Existing vehicles are protected.");
    if (file.extension() != ".veh")
        throw runtime_error("Choose a .veh filename");
    ifstream in(r.source, ios::binary);
    string xml((istreambuf_iterator<char>(in)), {});
    ostringstream block;
    string tagName=r.parameters.count("SasAuthority")?"<HelicopterDynamics":r.parameters.count("FrontGrip")?"<RoadDynamics":"<FlightDynamics";
    block << setprecision(16) << tagName;
    auto settings=r.parameters;
    settings.insert(r.startup.begin(),r.startup.end());
    for (auto &[k, v] : settings)
        block << " " << k << "=\"" << v << "\"";
    block << " />";
    auto flag = xml.find("DefaultVariant=\"true\"");
    if (flag != string::npos)
        xml.replace(flag, strlen("DefaultVariant=\"true\""), "DefaultVariant=\"false\"");
    auto tag = xml.find("<DefaultVariant>true</DefaultVariant>");
    if (tag != string::npos)
        xml.replace(tag + 16, 4, "false");
    auto at = xml.find(tagName);
    if (at != string::npos)
    {
        auto end = xml.find('>', at);
        if (end == string::npos || xml[end - 1] != '/')
            throw runtime_error("Expected a self-closing dynamics tag");
        xml.replace(at, end - at + 1, block.str());
    }
    else
    {
        at = xml.rfind("</XMLObject>");
        if (at == string::npos)
            throw runtime_error("Expected XMLObject");
        xml.insert(at, "  " + block.str() + "\r\n");
    }
    ofstream out(file, ios::binary);
    out << xml;
    out.close();
    if (!out)
        throw runtime_error("Cannot save variant");
}
static void runwayRegression()
{
    auto sample=[](string mode, Row settings, bool fixed=false)
    {
        Request req;
        req.vehicle="P51";
        req.test=mode;
        for (auto &[key,val]:runwayDefaults(mode)) req.values[key]=val;
        for (auto &[key,val]:settings) req.values.at(key)=val;
        req.untrimmed=fixed;
        return run(req).rows.at(0);
    };
    auto verify=[](bool ok,const char *name)
    {
        if (!ok) throw runtime_error(string("Runway regression failed: ")+name);
    };
    for (double pedal:{-.2,0.,.2})
    {
        auto taxi=sample("taxi",{{"yaw",pedal}});
        verify(taxi.at("Success") && taxi.at("PeakGround_kt")>5 && taxi.at("PeakGround_kt")<13 &&
               taxi.at("Ground_kt")<.2 && taxi.at("TailUp_s")<0 && taxi.at("MainBrake")>0,"taxi and stop");
        verify(pedal==0 ? taxi.at("PeakOffset_m")<.5 : taxi.at("Heading_deg")*pedal>.6,"pedal response");
    }
    auto feedback=sample("takeoff",{{"input",0}});
    verify(feedback.at("Success") && feedback.at("PeakBank_deg")<9,"feedback only");
    for (Row settings:vector<Row>{{},{{"fuel",.5}},{{"altitude",5000},{"isa",20},{"hold",10}},
                                  {{"throttle",.90}},{{"hold",3}}})
    {
        auto r=sample("takeoff",settings);
        cerr<<"Tail up "<<r.at("TailUp_KIAS")<<" KIAS, airborne "<<r.at("Liftoff_KIAS")
            <<" KIAS, run "<<r.at("Run_m")<<" m, peak bank "<<r.at("PeakBank_deg")<<" deg\n";
        verify(r.at("Success") && !r.at("Strike") && r.at("RunwayOffset_m")<12 &&
               r.at("PeakBank_deg")<4 && r.at("PeakAileron")<.46,"controlled departure");
        verify(r.at("TailUp_KIAS")>35 && r.at("TailUp_KIAS")<70 &&
               r.at("Liftoff_KIAS")>90 && r.at("Liftoff_KIAS")<120 &&
               r.at("TailUp_s")+3<r.at("Liftoff_s") && r.at("Height_m")>10,"tail and climb");
        if (settings.empty())
            verify(r.at("OneWheel_s")<.9 && r.at("PeakRoll_dps")<feedback.at("PeakRoll_dps") &&
                   r.at("PeakBank_deg")<feedback.at("PeakBank_deg"),"anticipatory roll");
    }
    auto fixed=sample("takeoff",{{"duration",12}},true);
    verify(fixed.at("PeakAileron")==0 && fixed.at("Elevator")==0 && fixed.at("Rudder")==0 &&
           fixed.at("PropRoll_Nm") < -5000 && fixed.at("Left_N")>fixed.at("Right_N") &&
           !fixed.at("Success"),"fixed controls and reaction torque");
}
int regression()
{
    runwayRegression();
    for (string id : {"P51", "F15D", "F14B"})
    {
        Request q;
        q.vehicle = id;
        q.test = "polar";
        auto polar = run(q);
        if (polar.rows.size() != 31 || polar.rows[9].at("CL") <= polar.rows[6].at("CL"))
            throw runtime_error("Polar failed " + id);
        q.test = "roll-rate";
        q.values["speed"] = id == "P51" ? 250 : 440;
        auto one = run(q);
        auto row = one.rows.at(0);
        cerr << id << " trim residual " << row.at("Residual") << ", peak roll " << row["Peak_dps"] << " deg/s\n";
        if (!row.at("Valid") || abs(row.at("Peak_dps")) < 1)
            throw runtime_error("Maneuver failed " + id);
        q.sweep = "speed";
        q.range = id == "P51" ? "220:280:10" : "410:470:10";
        q.jobs = 1;
        auto series = run(q);
        q.jobs = 4;
        auto parallel = run(q);
        if (series.rows != parallel.rows || series.rows.at(3) != row)
            throw runtime_error("Repeatability failed");
        q.overrides["RollAuthority"] = "0.05";
        auto changed = run(q);
        if (changed.rows.at(3).at("Peak_dps") == row.at("Peak_dps"))
            throw runtime_error("Parameter did not affect roll");
        q.overrides.clear();
        q.values["isa"] = 20;
        if (run(q).rows[3].at("Density_kgm3") >= row.at("Density_kgm3"))
            throw runtime_error("Atmosphere failed");
        Request steady;
        steady.vehicle = id;
        steady.values["speed"] = q.values["speed"];
        steady.test = "max-speed";
        auto limit = run(steady).rows.front();
        if (!limit.at("Valid") || limit.at("MaxSpeed") <= q.values["speed"])
            throw runtime_error("Maximum speed failed " + id);
        steady.test = "stall";
        auto stall = run(steady).rows.front();
        if (!(stall.at("StallSpeed") < q.values["speed"] && stall.at("StallSpeed") > 0))
            throw runtime_error("Stall failed " + id);
        steady.test = "trim";
        steady.unit = "kias";
        steady.values["speed"] = row.at("KIAS");
        auto trim = run(steady).rows.front();
        if (!trim.at("Valid") || abs(trim.at("TAS_mps") - row.at("TAS_mps")) > .001)
            throw runtime_error("Pitot round trip failed");
        steady.test = "pitch-rate";
        steady.trace = true;
        steady.values["input"] = 0;
        auto trace = run(steady);
        if (trace.rows.size() != 1441 || abs(trace.rows.back().at("Altitude_ft") - 10000) > 10)
            throw runtime_error("Trim hold failed " + id);
    }
    return 0;
}
} // namespace lab
int main(int argc, char **argv)
try
{
    using namespace lab;
    auto cwd = fs::current_path();
    if (!fs::exists("vehicles"))
    {
        wchar_t path[32768];
        GetModuleFileNameW(nullptr, path, 32768);
        fs::current_path(fs::path(path).parent_path().parent_path().parent_path());
    }
    if (argc == 1 || (argc >= 2 && string(argv[1]) == "--open"))
    {
        FreeConsole();
        return window(false, argc >= 3 ? argv[2] : "");
    }
    Request r;
    r.test = "tunnel";
    string output, variant, compare, metric;
    map<string,bool> supplied;
    bool pilotSetting=false;
    bool parameters = false, failed = false;
    double tolerance = -1;
    for (int i = 1; i < argc; i++)
    {
        string key = argv[i];
        auto arg = [&]() -> string {
            if (++i >= argc)
                throw runtime_error("Missing value for " + key);
            return argv[i];
        };
        if (key == "--help")
        {
            cout << "taxi/takeoff: --hold throttle ramp seconds, --input brake or roll lead, "
                    "--untrimmed fixed controls, --trace time history. See FlightLab.md.\n";
            cout << "FlightLab [--vehicle ID] --test ";
            for(auto &t:roadTests)cout<<t<<" ";
            for (auto &t : tests)
                cout << t << " ";
            cout << "\n--speed N --unit mph|kt|keas|mach|mps --planet earth|moon|mars --surface pavement|dirt|grass|ice|rock|regolith --altitude FT --isa DELTA_C\n--sweep FIELD START:END:STEP "
                    "--grid ALTSTART:END:STEP --trace --untrimmed --jobs N --output FILE.csv\n--parameters --set "
                    "KEY=VALUE --parameter KEY --variant NEW.veh --compare BASE.csv --metric COLUMN --tolerance "
                    "ABS_ERROR\n--regression --parity ID --drag-check ID --airbrake-check ID\nInputs:";
            for (auto &[k, v] : r.values)
                cout << " --" << k << " " << v;
            cout << "\n";
            return 0;
        }
        if(key=="--road-regression"){
            for(string car:{"Corvette","Bavaria","ArmoredCar"})for(auto &test:roadTests){
                Request q;q.vehicle=car;q.test=test;
                for(auto &[k,n]:roadDefaults(test,car))q.values[k]=n;
                auto result=run(q);
                if(result.rows.size()!=(test=="tire"?145:1))throw runtime_error(car+" "+test+" sample count");
                auto &end=result.rows.back();
                for(auto &row:result.rows)for(auto &[k,n]:row)if(!isfinite(n))throw runtime_error(car+" "+test+" "+k);
                if(test=="tire"&&!(result.rows.front().at("Fy_N")<0&&end.at("Fy_N")>0))throw runtime_error(car+" tire signs");
                if(test=="braking"&&end.at("Stop_ft")<=0)throw runtime_error(car+" stop incomplete");
                if(test=="acceleration"&&car!="Corvette"){
                    double time=end.at("T60_s");
                    if(car=="Bavaria"?(time<6||time>8):(time<20||time>30))throw runtime_error(car+" acceleration");
                }
                if(car=="Corvette"){
                    auto check=[&](string key,double lo,double hi){
                        double x=end.at(key);
                        if(x<lo||x>hi)throw runtime_error(test+" "+key+" "+to_string(x));
                    };
                    if(test=="skidpad")check("Sustained_g",.94,1.02);
                    if(test=="acceleration")check("T60_s",4,5.5);
                    if(test=="braking")check("Stop_ft",155,175);
                    if(test=="slalom"||test=="lane-change")check("PeakError_m",0,.65);
                }
            }
            for(auto surface:roadSurfaces){
                Request q;q.vehicle="ArmoredCar";q.test="braking";q.surface=surface;
                for(auto &[k,n]:roadDefaults(q.test,q.vehicle))q.values[k]=n;
                q.values["speed"]=30;q.values["duration"]=40;
                double tuned=run(q).rows.back().at("Stop_ft");
                q.overrides={{"DirtGrip","1"},{"GrassGrip","1"},{"RockGrip","1"}};
                double stock=run(q).rows.back().at("Stop_ft");
                bool unchanged=surface=="pavement"||surface=="ice"||surface=="regolith";
                if(tuned<=0||stock<=0||(unchanged?abs(tuned-stock)>.01:tuned>=stock))
                    throw runtime_error("Surface braking regression on "+surface);
            }
            double previous=0;
            for(string body:{"earth","mars","moon"}){
                Request q;q.vehicle="ArmoredCar/ArmoredCarEV.veh";q.surface="regolith";q.planet=body;
                for(string test:{"braking","acceleration","tire"}){
                    q.test=test;
                    for(auto &[k,n]:roadDefaults(test,q.vehicle,body))q.values[k]=n;
                    auto end=run(q).rows.back();
                    if(test=="braking"){
                        if(!(end.at("Stop_ft")>previous))throw runtime_error("Planet braking "+body);
                        previous=end.at("Stop_ft");
                    }
                    if(test=="acceleration"&&!(end.at("T10_s")>0&&end.at("Charge_pct")<100))
                        throw runtime_error("EV acceleration "+body);
                    if(test=="tire"&&!(end.at("Load_N")>0))throw runtime_error("EV tire load");
                }
            }
            {
                Request q;q.vehicle="ArmoredCar/ArmoredCarEV.veh";q.test="coast";q.surface="regolith";q.planet="moon";
                for(auto &[k,n]:roadDefaults(q.test,q.vehicle,q.planet))q.values[k]=n;
                q.values["fuel"]=.5;
                auto coast=run(q).rows.back();
                if(!(coast.at("Charge_pct")>50&&coast.at("Speed_mph")<15))throw runtime_error("EV regeneration");
                q.test="acceleration";q.values["speed"]=0;q.values["throttle"]=1;q.values["fuel"]=0;
                if(run(q).rows.back().at("Speed_mph")>.1)throw runtime_error("Empty battery");
            }
            cout<<"11 EV cases, 6 surface checks and 27 road cases passed\n";return 0;
        }
        if(key=="--forward-regression"){
            auto sample=[](string test,int speed,int tracking,double input=0.,map<string,string> settings={}){
                Request q;q.vehicle="AH64";q.test=test;q.unit="kt";
                for(auto &[k,v]:heliDefaults(test))q.values[k]=v;
                q.values["speed"]=speed;q.values["input"]=input;
                q.overrides=settings;
                q.overrides["MainTrackFlow"]=to_string(tracking);
                auto row=run(q).rows.back();
                if(!row.at("Valid"))throw runtime_error(test+" invalid");
                return row;
            };
            auto baseline=sample("transition-trim",120,1);
            auto stab=sample("transition-trim",120,1,0,{{"RigStabDeg","3"}});
            auto approach=sample("lift-ramp",120,1,0,{{"StabMode","2"},{"StabSlew","1"}});
            if(approach.at("StabCommand_deg")!=0||abs(approach.at("Stab_deg")-19.67)>.02)
                throw runtime_error("Approach trim initialization or actuator crossover");
            auto autoStab=sample("transition-trim",120,1,0,{{"StabMode","1"},{"StabHighDeg","3"},{"StabSlew","1"}});
            if(abs(stab.at("PitchInput")-autoStab.at("PitchInput"))>1e-5||autoStab.at("Stab_deg")!=3)
                throw runtime_error("Stabilator steady trim");
            for(int kt:{0,60,100,120})for(double pedal:{-.02,.02}){
                auto yaw=sample("forward-yaw-pulse",kt,1,pedal);
                if(yaw.at("PeakYaw_dps")<.25||yaw.at("PeakYaw_dps")>5||
                   abs(yaw.at("StartPedalInput"))>.8||yaw.at("TailRejects"))
                    throw runtime_error("Pedal pulse or trim reserve");
            }
            auto scaled=sample("transition-trim",120,1,0,{{"RigPitchScale","1.5"}});
            auto repeat=sample("transition-trim",120,1);
            for(auto r:{baseline,stab,scaled,repeat})
                if(abs(r.at("MainPitch_Nm")+r.at("TailRotorPitch_Nm")+r.at("StabPitch_Nm")+
                       r.at("FinPitch_Nm")-r.at("NetPitch_Nm"))>.01)
                    throw runtime_error("Pitch moment accounting");
            if(stab.at("PitchInput")<=baseline.at("PitchInput")||
               abs(scaled.at("MainLong_deg")-baseline.at("MainLong_deg"))>.001||
               abs(scaled.at("PitchInput")*1.5-baseline.at("PitchInput"))>.001||
               repeat.at("PitchInput")!=baseline.at("PitchInput"))
                throw runtime_error("Trim rig sensitivity or isolation");
            auto hover=sample("transition-trim",0,1),cruise=sample("transition-trim",100,1);
            if(abs(hover.at("CollectiveSaving_pp"))>.1||sample("lift-ramp",40,1).at("LiftGain_pct")<10||
               sample("transition-trim",40,1).at("CollectiveSaving_pp")<5||
               cruise.at("Induced_mps")>=hover.at("Induced_mps")||
               abs(cruise.at("PitchInput"))>.8)throw runtime_error("Forward inflow regression");
            for(int mode:{0,1}){
                auto free=sample("forward-roll-pulse",100,mode);
                auto roll=sample("forward-roll-pulse",100,mode,.02);
                if(free.at("PeakBankChange_deg")>.2||roll.at("PeakBankChange_deg")<1||
                   sample("forward-pitch-pulse",100,mode,.02).at("PeakPitch_dps")<.1)
                    throw runtime_error("Forward disturbance regression");
            }
            return 0;
        }
        if(key=="--pilot-regression"){checkPilot();return 0;}
        if(key=="--inflow-regression"){checkInflow();return 0;}
        if(key=="--head-regression"){checkHead();return 0;}
        if(key=="--blade-regression"){
            auto runMode=[](int mode,string test,double speed=0,int nr=16,int na=36){
                Request q;
                q.vehicle="AH64";q.test=test;q.unit="kt";
                for(auto &[k,v]:heliDefaults(test))q.values[k]=v;
                q.values["speed"]=speed;q.values["settle"]=1;
                q.overrides={{"MainSolver",to_string(mode)},{"RadialStations",to_string(nr)},{"AzimuthStations",to_string(na)}};
                return run(q);
            };
            for(int speed:{0,60,120}){
                auto reference=runMode(0,"level-power",speed).rows.at(0);
                auto numerical=runMode(1,"level-power",speed).rows.at(0);
                if(!reference.at("Valid")||!numerical.at("Valid")||
                   abs(numerical.at("Power_kW")/reference.at("Power_kW")-1)>.005||
                   abs(numerical.at("PitchInput")-reference.at("PitchInput"))>.01)
                    throw runtime_error("Blade integral mismatch at "+to_string(speed));
            }
            auto base=runMode(0,"roll-pulse").rows.at(0),matched=runMode(1,"roll-pulse").rows.at(0);
            if(!matched.at("Valid")||abs(matched.at("PeakRoll_dps")/base.at("PeakRoll_dps")-1)>.02)
                throw runtime_error("Blade roll response mismatch");
            auto forward=runMode(2,"level-power",120).rows.at(0);
            if(!forward.at("Valid")||forward.at("PolarClip_pct")<=0||forward.at("Reverse_pct")<=0)
                throw runtime_error("Forward trim or section envelope diagnostics failed");
            auto map=runMode(2,"rotor-disc",60);
            auto stand=runMode(2,"rotor-stand",60).rows.at(0);
            double ct=0;
            for(auto &row:map.rows)ct+=row.at("dCT");
            if(map.rows.size()!=576||!stand.at("Valid")||abs(ct-stand.at("CT"))>1e-5)
                throw runtime_error("Disc integration failed");
            auto hover=runMode(2,"hover").rows.at(0),fine=runMode(2,"hover",0,32,72).rows.at(0);
            if(!hover.at("Valid")||!fine.at("Valid")||abs(hover.at("Power_kW")/fine.at("Power_kW")-1)>.005||
               abs(hover.at("Collective")-base.at("TrimCollective"))<.02)
                throw runtime_error("Blade polar convergence failed");
            return 0;
        }
        if (key == "--heli-ui-test")return window(true,"AH64");
        if (key == "--road-ui-test")return window(true,"Corvette");
        if (key == "--ui-test")
            return window(true);
        if (key == "--regression")
            return regression();
        else if (key == "--airbrake-check")
        {
            checkAirbrake(arg());
            return 0;
        }
        else if (key == "--drag-check")
        {
            checkDrag(arg());
            return 0;
        }
        else if (key == "--parity")
        {
            checkParity(arg());
            return 0;
        }
        else if (key == "--vehicle" || key == "-v")
            r.vehicle = arg();
        else if (key == "--test")
            r.test = arg();
        else if (key == "--grid")
            r.altitudes = arg();
        else if(key=="--planet")r.planet=arg();
        else if(key=="--surface"){r.surface=arg();supplied["surface"]=true;}
        else if (key == "--unit")
            r.unit = arg();
        else if (key == "--trace")
            r.trace = true;
        else if (key == "--untrimmed")
            r.untrimmed = true;
        else if (key == "--parameters")
            parameters = true;
        else if (key == "--parameter")
            r.parameter = arg();
        else if (key == "--set")
        {
            auto value = arg();
            auto p = value.find('=');
            if (p == string::npos)
                throw runtime_error("Expected KEY=VALUE");
            r.overrides[value.substr(0, p)] = value.substr(p + 1);
        }
        else if (key == "--jobs")
            r.jobs = stoi(arg());
        else if (key == "--variant")
            variant = arg();
        else if (key == "--compare")
            compare = arg();
        else if (key == "--tolerance")
        {
            tolerance = numeric(arg());
            if (tolerance < 0)
                throw runtime_error("Negative tolerance");
        }
        else if (key == "--brake-at") r.brakeAt=numeric(arg());
        else if (key == "--left-toe") r.leftToe=numeric(arg());
        else if (key == "--right-toe") r.rightToe=numeric(arg());
        else if (key == "--metric")
            metric = arg();
        else if (key == "--output")
            output = arg();
        else if (key == "--sweep")
        {
            r.sweep = arg();
            r.range = arg();
        }
        else if(key.starts_with("--")&&r.hoverRig.count(key.substr(2))){
            auto name=key.substr(2),value=arg();
            pilotSetting=true;
            if(value.find(':')!=string::npos){r.sweep=name;r.range=value;}
            else r.hoverRig[name]=numeric(value);
        }
        else if(key=="--heading-gain"){pilotSetting=true;r.headingGain=numeric(arg());}
        else if(key.starts_with("--")&&pilotSlots.count(key.substr(2))){
            pilotSetting=true;
            auto slot=pilotSlots.at(key.substr(2));
            supplied[slot]=true;
            auto value=arg();
            if(value.find(':')!=string::npos){r.sweep=slot;r.range=value;}
            else r.values[slot]=numeric(value);
        }
        else if (key.starts_with("--") && r.values.count(key.substr(2)))
        {
            supplied[key.substr(2)]=true;
            auto value = arg();
            if (value.find(':') != string::npos)
            {
                r.sweep = key.substr(2);
                r.range = value;
            }
            else
                r.values[key.substr(2)] = numeric(value);
        }
        else
            throw runtime_error("Unknown option " + key);
    }
    if(pilotSetting&&!pilotTest(r.test))throw runtime_error("Select pilot-hover or pilot-steady");
    if (tolerance >= 0 && compare.empty())
        throw runtime_error("Tolerance requires --compare");
    if(r.planet!="earth"&&!supplied["surface"])r.surface="regolith";
    if(heliTest(r.test))for(auto &[k,v]:heliDefaults(r.test))if(!supplied[k])r.values[k]=v;
    if(roadTest(r.test))for(auto &[k,v]:roadDefaults(r.test,r.vehicle,r.planet))if(!supplied[k])r.values[k]=v;
    if (runwayTest(r.test)) for(auto &[k,v]:runwayDefaults(r.test)) if(!supplied[k]) r.values[k]=v;
    auto data = run(r);

    if (parameters)
    {
        for (auto &[k, v] : data.parameters)
            cout << k << "=" << v << "\n";
        return 0;
    }
    if (!metric.empty())
    {
        if (none_of(data.rows.begin(), data.rows.end(), [&](auto &row) { return row.count(metric); }) ||
            metric == data.x || metric == "Valid")
            throw runtime_error("Invalid metric");
        data.y = metric;
    }
    if (!compare.empty())
    {
        if (data.columns)
            throw runtime_error("Compare one altitude at a time");
        auto ref = readCSV(cwd / compare, data.x, data.y);
        map<double, double> values;
        for (auto &row : ref.rows)
            if (row.at("Valid"))
                values[row.at(data.x)] = row.at(data.y);
        int matches = 0;
        double sum = 0;
        for (auto &row : data.rows)
            if (row.at("Valid") && row.count(data.y))
            {
                auto x = row.at(data.x);
                double tol = 1e-9 * max(1., abs(x));
                auto it = values.lower_bound(x - tol);
                if (it != values.end() && abs(it->first - x) <= tol)
                {
                    double error = row.at(data.y) - it->second;
                    row["Reference"] = it->second;
                    row["Delta"] = error;
                    sum += error * error;
                    matches++;
                    if (tolerance >= 0 && abs(error) > tolerance)
                        failed = true;
                }
            }
        if (tolerance >= 0 && matches != values.size())
            failed = true;
        if (!matches)
            throw runtime_error("No matching reference points");
        cerr << matches << " matched, RMS error " << sqrt(sum / matches) << "\n";
    }
    if (!variant.empty())
        saveVariant(data, cwd / variant);
    int valid = 0;
    for (auto &row : data.rows)
        valid += row.at("Valid") != 0;
    cerr << valid << "/" << data.rows.size() << " valid, " << fixed << setprecision(2) << data.ms << " ms\n";
    if (output.empty())
        csv(data, cout);
    else
    {
        fs::path p = cwd / output;
        if (p.extension() != ".csv")
            throw runtime_error("Expected .csv output path");
        ofstream file(p);
        csv(data, file);
        file.close();
        if (!file)
            throw runtime_error("CSV write failed");
    }
    if (failed)
    {
        cerr << "Outside reference tolerance or missing reference conditions\n";
        return 3;
    }
    return valid ? 0 : 2;
}
catch (const std::exception &e)
{
    std::cerr << "FlightLab: " << e.what() << "\n";
    return 1;
}
