// Zone classification always uses the original pressure center. A moving
// center must not cause another damage zone to take over on the next step.
double zoneArea(const Panel &p)const{
    if(p.arm.x<aft)return p.area*(1-.65*(1-components[Tail].integrity));
    if(abs(p.arm.y)<=root)return p.area;
    return p.area*(1-.62*(1-components[p.arm.y>0?Port:Starboard].integrity));
}

// Average unit lift directions across the straight tip and the narrow
// buckled strips, assuming uniform chord within the outer section. In the
// unbent frame the vertical component is the surviving lift projection.
static V wingProjection(const Rig &rig,const SurfaceState &wing){
    if(wing.detached)return {};
    if(!wing.damage)return Z;
    auto &a=wing.binding;
    auto direction=[&](int node){return (Z-Y*rig.nodes[node].flex.slope).unit();};
    if(a.folds<0)return direction(a.node);
    double fraction=min(Rig::foldWidth/a.span,1./Rig::foldCount);
    V result=direction(a.node)*(1-fraction*Rig::foldCount);
    for(int k=0;k<Rig::foldCount;k++)result=result+direction(a.folds+k)*fraction;
    return result;
}

void updateWingLift(const Rig &rig,Vehicle &v,const Spec &base)const{
    double missing=0,moment=0,spanLoss=0;
    bool aggregate=false;
    for(auto &wing:surfaces){
        auto &a=wing.binding;
        if(a.role!=Rig::DamageProfile::Surface::Wing)continue;
        V projection=wingProjection(rig,wing);
        double lost=a.fraction*(1-projection.z);
        if(a.panel<0){
            // The aggregate solver uses one fixed reference area. Account
            // for each half's existing component loss before taking moments.
            aggregate=true;
            double health=components[a.center.y>0?Port:Starboard].integrity;
            double share=.5*(1-.44*(1-health))*lost;
            missing+=share;
            moment+=share*a.center.y;
            spanLoss+=a.span*(1-projection.z);
            continue;
        }
        auto &p=v.spec.panels[a.panel];
        auto &rest=base.panels[a.panel];
        // Sum the intact and deformed area vectors. The panel solver then
        // evaluates its usual polar and controls in this new section plane.
        p.area=zoneArea(rest);
        p.normal=rest.normal;
        p.span=rest.span;
        p.arm=rest.arm;
        if(wing.damage){
            V resultant=rest.normal*(1-lost)+rest.span*(projection.y*a.fraction);
            p.area*=resultant.length();
            p.normal=resultant.unit();
            p.span=p.normal.cross(X);
            // Subtract the lost outboard first moment in unswept coordinates.
            // A nearly independent outer panel may leave only a short stub.
            // Keep its pressure center on the surviving side of the cut.
            double y=abs(rest.arm.y),cut=abs(rig.nodes[a.node].pivot.y);
            double stub=clamp((y-a.fraction*abs(a.center.y))/(1-a.fraction),
                              rest.pivot,max(rest.pivot,min(cut,y)));
            double shift=(stub-y)*lost*(1-a.fraction)/(a.fraction*(1-lost));
            p.arm.y=copysign(y+shift,rest.arm.y);
            if(!wing.detached)p.arm.z+=wing.centerRise(rig)*a.fraction;
        }
        if(a.spoiler>=0)v.spec.panels[a.spoiler].area=wing.detached?0:zoneArea(base.panels[a.spoiler]);
    }
    if(!aggregate)return;
    auto &a=v.spec.aero;
    auto &rest=base.aero;
    double left=1-components[Port].integrity,right=1-components[Starboard].integrity;
    double intact=1-.22*(left+right),effective=intact-missing;
    a.zeroLift=rest.zeroLift*effective;
    a.liftSlope=rest.liftSlope*effective;
    a.maxLift=rest.maxLift*effective;
    a.flapMaxLift=rest.flapMaxLift*(effective/intact);
    a.liftArmY=(.055*base.span*(right-left)*intact-moment)/effective;
    // At fixed reference area the induced-drag factor varies as 1/span^2.
    double span=min(base.span,max(base.span-spanLoss,2*root));
    a.induced=rest.induced*(base.span/span)*(base.span/span);
}
