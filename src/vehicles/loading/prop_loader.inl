inline void readProps(const E &root,Rig &r,Spec &s,const Assets &assets,const vector<size_t> &indices){
    auto &aero=root.child("Aerodynamics");
    auto &foils=aero.child("Airfoils").children;
    bool governor=false;
    for(auto &a:root.child("Avionics").child("Actions").children)
        if(a.child("Name").text=="PropGovernor"&&a.child("Active").text=="true")governor=true;
    set<int> linked;
    for(auto i:indices){
        auto &m=root.child("Motors").child("Motors").children[i];
        auto &t=m.child("Transmission");
        auto &e=r.engines[i];
        auto &p=e.prop;
        for(auto &cmd:root.child("Commands").child("Cmds").children){
            if(cmd.attr("Onpress")!="SetEngineStarterOn"||cmd.attr("Id").size()!=1)continue;
            auto &args=cmd.child("Arguments").children;
            if(!args.empty() && index(number(args.front().text,"starter motor"))!=i)continue;
            p.startKey=toupper((unsigned char)cmd.attr("Id")[0]);
            p.starterTorque=num(m,"StarterTorque");
            p.cutout=num(m,"StarterCutoutRPM");
        }
        e.jet=false;
        e.maxRPM=num(m,"MaxRPM");
        e.idle=e.rpm=num(m,"IdleRPM");
        e.rate=num(m,"NormalFuelRate");
        e.capacity=num(m,"MaxFuelLbs");
        e.pounds=num(m,"FuelLbs");
        for(auto &tank:root.child("FuelTanks").child("Tanks").children){
            e.capacity+=num(tank,"MaxFuelLbs")/indices.size();
            e.pounds+=num(tank,"FuelLbs")/indices.size();
        }
        e.metered=e.capacity>0;
        p.inertia=num(m,"MomentOfInertia");
        p.friction=num(m,"EngineFriction");
        p.cap=num(m,"MaxFrictionTorque");
        p.idleTorque=num(m,"IdleTorque");
        p.critical=air(Planet::Earth,num(m,"CriticalAltitudeFt")*.3048).pressure;
        p.rated=num(m,"RatedManifoldInHg");
        p.idleMP=num(m,"IdleManifoldInHg");
        for(auto &v:m.child("Torque").child("TorqueCurve").children)p.curve.push_back(number(v.text,"Torque"));
        if(t.attr("Type")!="PropTransmission"||t.child("AirfoilLinks").children.empty()||
           p.curve.size()<2||min({p.inertia,e.idle,e.maxRPM-e.idle,p.rated-p.idleMP,p.critical})<=0||
           min({p.friction,p.cap,e.rate,e.pounds,e.capacity-e.pounds})<0)
            throw runtime_error("Invalid turbo piston drive");
        auto &map=m.child("PowerSchedule");
        if(!map.tag.empty()){
            p.lowQ=attr(map,"LowDynamicPa");
            p.highQ=attr(map,"HighDynamicPa");
            double x=e.maxRPM*.0001*(p.curve.size()-1);
            if(x>=p.curve.size()-1||p.lowQ<0||p.highQ<=p.lowQ||map.children.size()<2)
                throw runtime_error("Invalid piston power schedule");
            p.referenceTorque=lerp(p.curve[size_t(x)],p.curve[size_t(x)+1],x-floor(x));
            if(p.referenceTorque<=0)throw runtime_error("Missing torque at rated RPM");
            for(auto &row:map.children){
                Rig::PropDrive::Rating point{attr(row,"AltitudeFt"),attr(row,"LowHP"),attr(row,"HighHP"),
                                             attr(row,"LowInHg"),attr(row,"HighInHg")};
                if((!p.ratings.empty()&&point.ft<=p.ratings.back().ft)||
                   min({point.lowHP,point.highHP,point.lowMP,point.highMP})<=0)
                    throw runtime_error("Invalid piston rating");
                p.ratings.push_back(point);
            }
        }
        s.rating+=num(m,"PeakTorque")*e.maxRPM*pi/30;
        size_t j=0;
        for(auto &link:t.child("AirfoilLinks").children){
            auto &d=p.disks.emplace_back();
            d.foil=index(num(link,"AirfoilIndex"));
            auto &f=foils.at(d.foil);
            auto &xml=f.child("Propeller");
            if(!linked.insert(d.foil).second||f.attr("IsProp")!="true"||xml.child("Map").text!="Piston")
                throw runtime_error("Expected unique Piston propeller airfoil");
            d.ratio=num(link,"GearRatio");
            d.hub=position(f.child("Position"));
            d.axis=position(f.child("RotationAxis")).unit();
            d.radius=num(xml,"Diameter")*.1524;
            d.bladeCount=index(num(xml,"Blades"));
            d.totalChord=num(xml,"MeanChord")*.3048*d.bladeCount;
            d.inertia=num(xml,"Inertia")*1.35581795;
            d.pitch=d.low=num(xml,"PitchMin");
            d.high=num(xml,"PitchMax");
            d.pFactor=num(xml,"PFactor");
            d.minRPM=num(xml,"MinGoverningRpm");
            if(!governor||xml.child("PitchSource").text!="Governed")
                throw runtime_error("Governed propeller requires active PropGovernor");
            d.governor=index(num(f,"GovMotorIndex"));
            if(min({abs(d.ratio),d.axis.length(),d.radius,d.totalChord,d.high-d.low,d.minRPM})<=0||
               d.inertia<0||d.high>=90||d.minRPM>e.maxRPM||d.governor<0||d.governor>=int(r.engines.size()))
                throw runtime_error("Invalid propeller geometry or governor");
            p.inertia+=d.inertia*d.ratio*d.ratio;
            auto &groups=t.child("Groups").children;
            if(j<groups.size())r.propGroups[groups[j].text]={i,j};
            if(!j)for(auto &n:t.child("VisualNodes").children){
                auto it=assets.ids.find({index(num(t,"VisualMeshIndex")),n.text});
                if(it!=assets.ids.end())d.blades.push_back(it->second);
            }
            ++j;
        }
    }
    r.hasProps=true;
}
