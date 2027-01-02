// Normalize legacy action names here. A radar may be installed without screens.
for(auto &action:av.child("Actions").children){
    if(action.child("Active").text!="true")continue;
    auto &name=action.child("Name").text;
    if(name!="AWG9" && name!="F14AWG9" && name!="AirSearchRadar")continue;
    if(r.radar)throw runtime_error("Duplicate AWG9 action");
    auto &sensor=r.radar.emplace();
    sensor.airSearch=name=="AirSearchRadar";
    sensor.tracks.reserve(24);
    set<string> seen;
    for(auto &item:action.child("Data").children){
        auto pos=item.text.find('=');
        auto key=item.text.substr(0,pos);
        if(pos==string::npos || !seen.insert(key).second)throw runtime_error("Invalid AWG9 setting "+key);
        double value=number(item.text.substr(pos+1),key);
        if(key=="ReferenceRangeNm" && value>0 && value<=400)sensor.reference=value;
        else if(key=="ScanRateDps" && value>=1 && value<=360)sensor.rate=value;
        else if(key=="NotchKts" && value>=0 && value<=1000)sensor.notch=value;
        else throw runtime_error("Invalid AWG9 setting "+key);
    }
}
for(auto &action:av.child("Actions").children){
    if(action.child("Active").text!="true")continue;
    auto &name=action.child("Name").text;
    bool detail=name=="DDD" || name=="F14DDD";
    if(!detail && name!="TID" && name!="F14TID")continue;
    if(!r.radar){
        cerr<<"Inactive radar display without sensor: "<<name<<endl;
        continue;
    }
    auto &screen=detail?r.radar->ddd:r.radar->tid;
    auto &args=action.child("Arguments").children;
    if(screen.period)throw runtime_error("Duplicate radar display "+name);
    screen.period=args.empty()?.1:number(args[0].text,name)*.001;
    if(args.size()>1)screen.turns=index(number(args[1].text,name));
    if(args.size()>2)screen.aspect=number(args[2].text,name);
    if(args.size()>3)screen.trim=number(args[3].text,name);
    if(screen.period<=0 || screen.period>10 || screen.turns<0 || screen.turns>3 ||
       screen.aspect<.25 || screen.aspect>4 || abs(screen.trim)>360)
        throw runtime_error("Invalid radar display arguments "+name);
    auto &materials=action.child("Materials").children;
    if(materials.empty())throw runtime_error("Missing display material for "+name);
    for(auto &m:materials){
        if(m.text.empty() || !assets.cruiserPanels.emplace(m.text,detail?12:13).second)
            throw runtime_error("Invalid radar display material "+m.text);
    }
}
if(r.radar)for(auto &cmd:root.child("Commands").child("Cmds").children){
    if(cmd.attr("Onpress")!="CallCustomStateIntAction")continue;
    auto &binding=cmd.child("Arguments").child("string").text;
    bool hsd=binding=="F14HSD:0:Mode" || binding=="HSD:0:Mode";
    if(!hsd && binding!="F14Radar:Cmd" && binding!="Radar:Cmd")continue;
    int code=index(attr(cmd,"Data"));
    auto id=cmd.attr("Id");
    // Polled VK_RETURN also fires the actor's VR recenter command.
    if(id=="NumPadEnter")cerr<<"Radar input fallback: NumPadEnter uses NumPad5 (Enter reserved for recenter)"<<endl;
    int vk=id=="RightBracket"?VK_OEM_6:id=="SemiColon"?VK_OEM_1:id=="NumPadEnter"?VK_NUMPAD5:
           id=="Decimal"?VK_DECIMAL:pilot::keyCode(id);
    auto &mod=cmd.child("Modifiers").text;
    int mask=mod.empty()?0:mod=="Shift"?1:mod=="Control"?2:-1;
    if(code<1 || code>(hsd?5:14) || vk<1 || vk>255 || mask<0)
        throw runtime_error("Invalid radar command "+id);
    r.radar->keys.push_back({vk,mask,code+(hsd?100:0)});
}
