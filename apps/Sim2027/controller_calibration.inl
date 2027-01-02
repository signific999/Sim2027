// Included in launcher. The wizard samples DirectInput counts directly, so
// old range settings cannot influence identification or endpoint capture.
inline double calibratedReading(const input::Calibrations &data,const string &code,int action,LONG raw){
    double v=input::calibratedAxis(data,input::calibrationKey(code),raw);
    if(code.ends_with("reverse") || code.ends_with("-"))v=-v;
    if(input::centered(action)){
        if(action==input::Steering || input::calibratedCenter(data,code))return v;
        return input::axis(v)-input::axis(-v);
    }
    return (v+1)*.5;
}

struct GuidedAxis {
    enum Phase { Rest, Positive, Opposite, Review };
    Phase phase=Rest;
    int device, action;
    string prefix;
    const input::AxisPair *pair;
    input::AxisCalibration result;
    using Samples=array<int,8>;
    Samples origin{};
    int axis=-1, positive=0;
    string previousStatus;
    GuidedAxis(int index,int command,const string &id)
        :device(index),action(command),prefix(id),pair(input::centered(command)){
        result.centered=pair!=nullptr;
        result.deadZone=action==input::Steering?0:pair?5:1;
    }
    string key()const{return prefix+to_string(axis*4);}
    string binding()const{return key()+(positive<origin[axis]?"reverse":"full");}
    string name(int i)const{
        auto label=sourceName(prefix+to_string(i*4)+"+");
        if(label.ends_with(" +"))label.resize(label.size()-2);
        return label;
    }
    bool sample(Samples &s)const{
        if(unsigned(device)>=input::sticks.size())return false;
        auto &j=input::sticks[device];
        if(j.prefix!=prefix || !j.live || j.axes.empty())return false;
        for(auto off:j.axes){
            if(off%4 || off/4>=s.size())return false;
            LONG count;
            memcpy(&count,reinterpret_cast<const unsigned char*>(&j.state)+off,sizeof(count));
            s[off/4]=clamp(int(count),-10000,10000);
        }
        return true;
    }
    // Ignore minor coupled motion. Two levers moving together are ambiguous.
    int moved(const Samples &s)const{
        int best=-1, first=0, second=0;
        for(int i=0;i<int(s.size());++i){
            int delta=abs(s[i]-origin[i]);
            if(delta>first){second=first; first=delta; best=i;}
            else second=max(second,delta);
        }
        if(first<(pair?1800:3500))return -1;
        return second*4>=first*3?-2:best;
    }
    string capture(const Samples &s){
        if(phase==Rest){
            origin=s;
            phase=Positive;
            return {};
        }
        if(phase==Review)return {};
        int candidate=moved(s);
        if(candidate==-1)return "Too little movement. Hold the control at its full travel and try again.";
        if(candidate==-2)return "Several axes moved together. Move only the requested control or unlock the paired levers.";
        if(phase==Positive){
            axis=candidate;
            positive=s[axis];
            if(pair){phase=Opposite;return {};}
        }else{
            if(candidate!=axis)return "A different axis moved. Use the same control as the previous step.";
            if((s[axis]-origin[axis])*(positive-origin[axis])>=0)
                return "Move past the center to the opposite limit.";
        }
        auto negative=pair?s[axis]:origin[axis];
        result.low=min(negative,positive);
        result.high=max(negative,positive);
        result.neutral=pair?origin[axis]:(result.low+result.high)/2;
        if(!result.valid())return "The measured range is too narrow. Start over and use the entire travel.";
        phase=Review;
        return {};
    }
    void prompt(HWND w){
        string instruction;
        if(phase==Rest)
            instruction=pair?"Center the requested control. Leave all other axes still and capture the center.":
                             "Set this lever to minimum or release the pedal fully. Keep all other axes still.";
        if(phase==Positive)
            instruction=pair?string(pair->prompt)+" to the limit. Hold it there and capture.":
                             "Move only this lever to maximum or press the pedal fully. Hold it there and capture.";
        if(phase==Opposite)
            instruction="Move "+name(axis)+" to the opposite limit. Hold it there and capture.";
        if(phase==Review)
            instruction=pair?"Sweep through both limits and center. Confirm the direction you captured first reads +100%.":
                             "Sweep from idle or released (0%) to full (100%). Check both ends before accepting.";
        SetDlgItemTextA(w,1402,instruction.c_str());
        SetDlgItemTextA(w,1407,pair?"0 to 30% on each side of center":"0 to 30% at each end of travel");
        SetDlgItemTextA(w,IDOK,phase==Review?"Use this axis":"Capture");
        SetDlgItemTextA(w,1408,phase==Review?
            "Range and dead zone apply wherever this physical axis is used in this actor profile. Save Controls to keep changes.":
            "Capture one position at a time. If two controls move together, separate them and try again.");
        EnableWindow(GetDlgItem(w,1409),phase!=Rest);
    }
    bool refresh(HWND w,Samples &s){
        input::pollDevices(GetForegroundWindow()==w);
        bool live=sample(s);
        BOOL valid=FALSE;
        auto dead=GetDlgItemInt(w,1406,&valid,FALSE);
        bool allowed=valid && dead<=30;
        if(allowed)result.deadZone=int(dead);
        EnableWindow(GetDlgItem(w,IDOK),live && allowed);
        int percent=0;
        string status;
        if(!live)status="Waiting for controller input. Reconnect and reopen setup if needed.";
        else if(!allowed)status="Enter a dead zone from 0 to 30.";
        else if(phase==Rest)status="Ready to capture the starting position.";
        else{
            int i=phase==Positive?moved(s):axis;
            if(i<0)status=i==-1?"Waiting for movement":"Two or more axes moved. Isolate one control.";
            else{
                status=name(i)+"   /   Raw "+to_string(s[i]);
                if(phase==Review){
                    double v=result.normalized(s[i])*(positive<origin[i]?-1.:1.);
                    percent=int(lround((1+v)*50));
                    status+="   /   Output "+to_string(pair?int(lround(v*100)):percent)+"%";
                }else percent=(s[i]+10000)/200;
            }
        }
        if(status!=previousStatus){
            SetDlgItemTextA(w,1403,(previousStatus=status).c_str());
            SendDlgItemMessage(w,1404,PBM_SETPOS,percent,0);
            string limits=phase==Review?"Range "+to_string(result.low)+" to "+to_string(result.high)+
                (pair?"   Center "+to_string(result.neutral):"")+
                (positive<origin[axis]?"   Reversed":"   Normal"):"DirectInput range   -10000 to +10000";
            SetDlgItemTextA(w,1405,limits.c_str());
        }
        return live && allowed;
    }
    static INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto p=(GuidedAxis*)GetWindowLongPtr(w,DWLP_USER);
        if(msg==WM_INITDIALOG){
            p=(GuidedAxis*)lp;
            SetWindowLongPtr(w,DWLP_USER,lp);
            SetDlgItemTextA(w,1400,input::actions[p->action].name);
            SendDlgItemMessage(w,1406,EM_SETLIMITTEXT,2,0);
            SetDlgItemInt(w,1406,p->result.deadZone,FALSE);
            input::activate(w,true);
            p->prompt(w);
            SetTimer(w,1,40,nullptr);
            return TRUE;
        }
        if(!p)return FALSE;
        if(msg==WM_DESTROY){KillTimer(w,1);return FALSE;}
        Samples current{};
        if(msg==WM_TIMER){p->refresh(w,current);return TRUE;}
        if(msg!=WM_COMMAND)return FALSE;
        switch(LOWORD(wp)){
        case IDCANCEL: EndDialog(w,0);return TRUE;
        case 1409:
            p->phase=Rest;
            p->axis=-1;
            p->prompt(w);
            return TRUE;
        case IDOK:
            if(!p->refresh(w,current))return TRUE;
            if(p->phase==Review){EndDialog(w,1);return TRUE;}
            if(auto error=p->capture(current);!error.empty())
                SetDlgItemTextA(w,1408,error.c_str());
            else p->prompt(w);
            return TRUE;
        }
        return FALSE;
    }
};

inline bool guideAxis(HWND owner,int deviceIndex,int action,input::Calibrations &pending,string &code){
    if(unsigned(deviceIndex)>=input::sticks.size() || unsigned(action)>=input::Count ||
       input::sticks[deviceIndex].axes.empty())return false;
    GuidedAxis wizard(deviceIndex,action,input::sticks[deviceIndex].prefix);
    auto accepted=DialogBoxParamA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(110),owner,
                                  GuidedAxis::proc,(LPARAM)&wizard);
    input::activate(owner,true);
    if(accepted<0)throw runtime_error("Cannot open axis calibration");
    if(accepted!=1 || wizard.phase!=GuidedAxis::Review)return false;
    code=wizard.binding();
    pending[wizard.key()]=wizard.result;
    return true;
}

inline void calibrationTest(){
    auto require=[](bool ok,const char *failure){if(!ok)throw runtime_error(failure);};
    require(FindResourceA(GetModuleHandle(nullptr),MAKEINTRESOURCEA(110),MAKEINTRESOURCEA(5))!=nullptr,
            "Calibration dialog missing");
    GuidedAxis stick(0,input::PrimaryY,"joy{fixture}/");
    GuidedAxis::Samples rest{0,500},positive{0,-6500},negative{0,9500};
    require(stick.capture(rest).empty() && !stick.capture(rest).empty(),"Center detection failed");
    require(!stick.capture({8000,-6500}).empty(),"Ambiguous axis accepted");
    require(stick.capture(positive).empty() && !stick.capture(positive).empty() &&
            !stick.capture({8500,500}).empty(),"Axis direction validation failed");
    require(stick.capture(negative).empty() && stick.binding()=="joy{fixture}/4reverse",
            "Asymmetric inverted axis detection failed");
    input::Calibrations data{{stick.key(),stick.result}};
    auto roll=[&](LONG raw){return calibratedReading(data,stick.binding(),stick.action,raw);};
    require(roll(700)==0 && roll(-7000)==1 && roll(9500)==-1 &&
            abs(roll(-3000)-(.5-.05)/.95)<1e-6,"Centered dead zone or asymmetric range failed");
    GuidedAxis pedal(0,input::LeftToe,"joy{fixture}/");
    require(pedal.capture({9800}).empty() && pedal.capture({-8000}).empty() &&
            pedal.binding()=="joy{fixture}/0reverse","Pedal identification failed");
    data[pedal.key()]=pedal.result;
    auto brake=[&](LONG raw){return calibratedReading(data,pedal.binding(),pedal.action,raw);};
    require(brake(9700)==0 && brake(-7900)==1 && abs(brake(900)-.5)<1e-6,"Pedal range failed");
    // Compare the unsaved setup preview with the runtime consumer, without
    // polling hardware or touching the user's saved bindings.
    auto saved=input::calibrations;
    input::calibrations=data;
    auto &fixture=input::sticks.emplace_back();
    fixture.live=true;
    fixture.prefix=stick.prefix;
    fixture.state.lX=900;
    fixture.state.lY=-3000;
    bool parity=abs(input::actionReading(input::Pitch,stick.binding(),true)-roll(-3000))<1e-6 &&
                abs(input::actionReading(input::LeftToe,pedal.binding(),true)-brake(900))<1e-6 &&
                abs(input::read(stick.key()+"-",true)-roll(-3000))<1e-6;
    input::sticks.pop_back();
    input::calibrations=move(saved);
    require(parity,"Calibration preview differs from runtime action");
    stringstream stream;
    input::saveCalibrations(stream,data);
    input::Calibrations restored;
    string token;
    while(stream>>token){
        require(token=="@calibration","Unexpected calibration row");
        input::loadCalibration(stream,restored);
    }
    require(restored==data && input::calibratedCenter(data,stick.binding()) &&
            !input::calibratedCenter(data,pedal.binding()),"Calibration round trip failed");
    istringstream bad(" \"joy{fixture}/8\" 0 0 0 90 1");
    bool rejected=false;
    try{input::loadCalibration(bad,restored);}catch(const runtime_error &){rejected=true;}
    require(rejected && restored==data,"Invalid axis calibration accepted");
}
