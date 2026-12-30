inline void readPanels(const fs::path &file, const E &aero, const Rig &rig, Spec &spec)
{
    if (aero.attr("SurfaceModel") != "Tables") return;
    if (!aero.attr("GroundEffectSpanFt").empty())
    {
        spec.aero.groundSpan=attr(aero,"GroundEffectSpanFt")*.3048;
        if (spec.aero.groundSpan<=0) throw runtime_error("Invalid ground effect span");
    }
    if (aero.attr("WaveDrag")=="true")
    {
        auto &a=spec.aero;
        a.waveStart=num(aero,"WaveDragOnsetMach");
        a.wavePeak=num(aero,"WaveDragPeakMach");
        a.waveEnd=num(aero,"WaveDragSupersonicEndMach");
        a.peakDrag=num(aero,"WaveDragPeakMultiplier");
        a.endDrag=num(aero,"WaveDragSupersonicEndMultiplier");
        if (!(a.waveStart<a.wavePeak && a.wavePeak<a.waveEnd && min(a.peakDrag,a.endDrag)>0))
            throw runtime_error("Invalid wave drag schedule");
    }
    auto &foils = aero.child("Airfoils").children;
    auto &panels = spec.panels;
    panels.resize(foils.size());
    map<string, shared_ptr<Polar>> tables;
    for (size_t i = 0; i < foils.size(); ++i)
    {
        auto &f = foils[i];
        if (f.attr("IsProp") == "true" || f.attr("Ignore") == "true") continue;
        auto &p = panels[i];
        p.arm = position(f.child("Position"));
        p.mirror=f.attr("MirrorPolar")=="true";
        p.spoiler=f.attr("Role")=="Spoiler";
        p.brake=f.attr("Role")=="Airbrake";
        if (!f.attr("SweepPivotFt").empty())
        {
            p.pivot=attr(f,"SweepPivotFt")*.3048;
            p.baseSweep=abs(attr(f,"Sweep"))*pi/180;
            if (p.pivot<=0 || p.pivot>=abs(p.arm.y) || p.baseSweep>=pi/2)
                throw runtime_error("Invalid sweep geometry");
        }
        p.area = attr(f,"Area") * .3048 * .3048;
        p.chord = attr(f,"Chord") * .3048;
        p.aspect = attr(f,"AR");
        if (min({p.area,p.chord,p.aspect}) <= 0) throw runtime_error("Invalid panel geometry");
        double d = attr(f,"Dihedral") * pi / 180;
        p.normal = {0,-sin(d),cos(d)};
        p.span = p.normal.cross(X);
        p.incidence = attr(f,"AOI") * pi / 180;
        string name = f.child("LiftTable").text;
        if (name.empty()) name = aero.child("LiftTableFileName").text;
        if (!name.empty())
        {
            auto &table = tables[name];
            if (!table)
            {
                table = make_shared<Polar>();
                auto path = file.parent_path() / name;
                ifstream in(path);
                // Version 900 has a four-line preamble and geometry after +180.
                bool legacy900 = in.peek()=='I' || in.peek()=='A';
                if (legacy900)
                {
                    string line;
                    getline(in,line);
                    if (!getline(in,line) || !line.starts_with("900 version") ||
                        !getline(in,line) || !getline(in,line))
                        throw runtime_error("Unsupported airfoil version in "+name);
                }
                bool header = false;
                for (string line; getline(in,line);)
                {
                    istringstream row(line.substr(0,line.find('#')));
                    row >> ws;
                    if (row.eof()) continue;
                    if (!header)
                    {
                        string a,b,c,m;
                        if (!(row >> a >> b >> c >> m) || a!="alpha" || b!="cl" || c!="cd" || m!="cm:")
                            throw runtime_error("Expected alpha cl cd cm in " + name);
                        header = true;
                        continue;
                    }
                    PolarPoint r;
                    string extra;
                    if (!(row >> r.alpha >> r.cl >> r.cd >> r.cm) || row >> extra ||
                        !isfinite(r.alpha+r.cl+r.cd+r.cm) || r.cd < 0 ||
                        (!table->empty() && r.alpha <= table->back().alpha))
                        throw runtime_error("Invalid polar row in " + name + " " + line);
                    table->push_back(r);
                    if (legacy900 && r.alpha==180) break;
                }
                if (table->size()<2 || (legacy900 && (table->front().alpha!=-180 || table->back().alpha!=180))) throw runtime_error("Missing or incomplete polar " + path.string());
                spec.polarFiles.emplace_back(path,fs::last_write_time(path));
            }
            p.polar = table;
        }
        if (!f.attr("Parent").empty())
        {
            auto it = find(rig.foilNames.begin(),rig.foilNames.end(),f.attr("Parent"));
            if (it == rig.foilNames.end()) throw runtime_error("Unknown parent panel");
            p.parent = int(it-rig.foilNames.begin());
        }
        for (auto &s : rig.sections) if (s.target=="Airfoil" && s.index==int(i))
        {
            if (s.item=="LeadingAppendage")
            {
                auto &slat=f.child("LeadingAppendage");
                p.slatShift=num(slat,"AlphaStallShift");
                p.slatLift=num(slat,"ClIncrement");
                p.slatDrag=num(slat,"CdIncrement");
                continue;
            }
            using R = Rig::Section::SurfaceRole;
            if (s.surface==R::Aileron) p.control=Panel::Roll;
            if (s.surface==R::Elevator) p.control=Panel::Pitch;
            if (s.surface==R::Rudder) p.control=Panel::Yaw;
            if (s.surface==R::Flap)
            {
                p.control=Panel::Flap;
                auto &flap=f.child("TrailingAppendage");
                p.flapGain=num(flap,"KFactor");
                p.flapDrag=num(flap,"CdFactor");
                p.flapMoment=num(flap,"CmFactor");
            }
            if (s.surface==R::Other) continue;
            p.trimScale=abs(s.gain*s.mult)*(s.surface==R::Aileron?s.side:1);
        }
    }
    // Resolve the attached-flow reference once, before live panel evaluation.
    if(aero.child("WindSound").attr("Response")=="Dynamic")
        for(auto &p:panels){
            if(!p.polar || p.parent>=0 || p.spoiler || p.brake || p.normal.z<.85 ||
               (p.control!=Panel::Fixed && p.control!=Panel::Flap))continue;
            auto &table=*p.polar;
            auto hi=upper_bound(table.begin(),table.end(),0.,[](double a,const auto &row){return a<row.alpha;});
            if(hi==table.begin() || hi==table.end())continue;
            auto lo=hi-1;
            if(lo->alpha==0 && lo!=table.begin())--lo;
            p.attachedSlope=(hi->cl-lo->cl)/(hi->alpha-lo->alpha);
            p.attachedOffset=lo->cl-lo->alpha*p.attachedSlope;
        }
    for (auto &p:panels)
        if (p.parent>=0 && (!panels[p.parent].area || panels[p.parent].parent>=0 || !p.polar))
            throw runtime_error("Invalid incremental surface or parent");
}
