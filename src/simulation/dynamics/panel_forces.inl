static PolarPoint lookup(const Polar &table, double degrees)
{
    auto hi = std::lower_bound(table.begin(),table.end(),degrees,
        [](const PolarPoint &p,double x){return p.alpha<x;});
    if (hi==table.begin()) return *hi;
    if (hi==table.end()) return table.back();
    auto &lo=*(hi-1);
    double t=(degrees-lo.alpha)/(hi->alpha-lo.alpha);
    return {degrees,std::lerp(lo.cl,hi->cl,t),std::lerp(lo.cd,hi->cd,t),std::lerp(lo.cm,hi->cm,t)};
}

static void panelForces(Vehicle &v, const Controls &u, V velocity, V rate, double density)
{
    auto &a=v.spec.aero;
    auto &body=v.body;
    auto q=body.attitude;
    // Approximate the opposing image of the trailing vortex pair under
    // the runway. The horizontal tail sees less downwash close to ground.
    double downwash=1, induced=a.induced;
    if (a.groundSpan>0 && v.groundClearance<2*a.groundSpan)
    {
        double h=v.groundClearance/a.groundSpan;
        double fade=clamp(2-h,0.,1.);
        downwash-=fade/(1+25*h*h);
        induced*=1-fade/(1+256*h*h);
    }
    constexpr double rad=pi/180;
    double deficit=0,weight=0;
    for (auto &p:v.spec.panels)
    {
        if (!p.area) continue;
        V arm=p.arm;
        double sweepFactor=1;
        if (p.pivot>0)
        {
            double angle=p.baseSweep+v.sweepDegrees*rad;
            double length=(std::abs(arm.y)-p.pivot)/cos(p.baseSweep);
            arm.x-=length*(sin(angle)-sin(p.baseSweep));
            arm.y=std::copysign(p.pivot+length*cos(angle),arm.y);
            sweepFactor=cos(angle)/cos(p.baseSweep);
        }
        V flow=velocity+rate.cross(arm);
        double axialGain=0;
        for (auto &wake:v.wakes)
        {
            V offset=wake.hub-arm;
            double downstream=offset.dot(wake.axis);
            if (downstream<=0 || density<=0) continue;
            double distance=(offset-wake.axis*downstream).length();
            double coverage=clamp((wake.radius-distance)/(.25*wake.radius)+.5,0.,1.);
            double axial=max(0.,flow.dot(wake.axis));
            V gain=wake.axis*(coverage*(sqrt(axial*axial+2*wake.pressure/density)-axial));
            flow=flow+gain;
            axialGain+=gain.x;
        }
        // Sectional airflow excludes the component parallel to the span.
        flow=flow-p.span*flow.dot(p.span);
        double qs=.5*density*flow.dot(flow)*p.area;
        if (qs<1e-9) continue;
        double alpha=atan2(-flow.dot(p.normal),flow.x)+p.incidence;
        double delta=p.angle;
        if (p.control==Panel::Roll) delta*=a.authority.x;
        if (p.control==Panel::Pitch) delta=(delta-p.differential)*a.authority.y+p.differential*a.authority.x;
        if (p.control==Panel::Yaw) delta*=a.authority.z;
        double flap=p.control==Panel::Flap ? clamp(u.flaps+p.angle,0.,1.) : 0;
        if (p.control==Panel::Flap) delta=p.flaperon*a.authority.x;
        // First-order wing downwash at an aft horizontal stabilizer.
        if (p.control==Panel::Pitch)
            alpha-=downwash*a.downwash*atan2(-velocity.z,max(.1,velocity.x+axialGain));
        double effective=std::remainder(alpha+delta*rad,2*pi);
        double cl,cd,cm=0;
        if (p.spoiler || p.brake)
        {
            // Closed panels already contribute through the parent airframe.
            double deployment=sin(delta*rad);
            cl=p.spoiler ? 2*deployment*sweepFactor : 0;
            cd=1.8*deployment*deployment;
        }
        else if (p.parent>=0)
        {
            // Increment polar is indexed by deflection. Fade control as the
            // parent separates, using its lift relative to attached flow.
            auto &parent=v.spec.panels[p.parent];
            auto inc=lookup(*p.polar,delta);
            double base=0, attached=1;
            if (parent.polar)
            {
                auto &curve=*parent.polar;
                double angle=alpha/rad;
                base=lookup(curve,angle).cl;
                double linear=lookup(curve,0).cl+angle*(lookup(curve,2).cl-lookup(curve,-2).cl)/4;
                if (std::abs(linear)>.25) attached=clamp(std::abs(base/linear),0.,1.);
            }
            cl=inc.cl*attached;
            cd=inc.cd+induced*(2*base*a.liftScale*cl+cl*cl*p.area/parent.area);
            cm=inc.cm;
        }
        else if (p.polar)
        {
            double angle=effective/rad;
            // Shift separation progressively, without changing zero incidence.
            double slat=clamp(u.flaps+p.slatOffset,0.,1.);
            angle-=p.slatShift*slat*clamp(angle/(14+p.slatShift*slat),0.,1.);
            auto point=lookup(*p.polar,p.mirror?-angle:angle);
            if(p.attachedSlope>0){
                double expected=p.attachedOffset+p.attachedSlope*point.alpha;
                if(std::abs(expected)>.25)
                    deficit+=qs*clamp(1-point.cl/expected,0.,1.);
                weight+=qs;
            }
            if (p.mirror) { point.cl=-point.cl; point.cm=-point.cm; }
            double increment=p.flapGain*sin(p.trimScale*rad*flap);
            cl=(point.cl*a.liftScale+increment+p.slatLift*slat)*sweepFactor;
            cd=point.cd+induced*cl*cl+p.flapDrag*flap*flap+p.slatDrag*slat;
            cm=point.cm-p.flapMoment*increment;
        }
        else
        {
            // Symmetric finite-span surface with broadside separation.
            double slope=2*pi*p.aspect/(p.aspect+2);
            cl=clamp(slope*sin(effective),-1.15,1.15)*cos(effective);
            cd=.008+cl*cl/(pi*.82*p.aspect)+1.5*pow(sin(effective),4);
        }
        V direction=flow.unit();
        if (p.arm.y!=0 && p.normal.z>.7 && p.control!=Panel::Pitch && p.control!=Panel::Yaw && !p.brake)
        {
            auto &side=v.wingLoad[p.arm.y>0];
            side.liftN+=qs*cl*p.normal.z;
            side.flap=max(side.flap,flap);
        }
        V force=(direction.cross(p.span)*cl-direction*cd)*qs;
        body.apply(q.rotate(force),q.rotate(arm));
        body.torque=body.torque-q.rotate(p.span)*(cm*qs*p.chord);
    }
    v.liftDeficit=weight>0?deficit/weight:0;
}
