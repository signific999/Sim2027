// Managed ascent. Axes are radial up and horizontal along the current
// heading. All commands go through the ordinary body-frame allocator.
static constexpr double maxQPa=32000., dragArea=6.;
double climbTarget()const{
    if(origin.planet==Body::Earth)return 150000.;
    if(origin.planet==Body::Mars)return 200000.; // Clear residual drag before coasting.
    return nav::entryAltitude(origin.planet);
}
double climbCircular()const{
    double R=bodyRadius(origin.planet);
    return R*sqrt(surfaceGravity(origin.planet)/(R+climbTarget()));
}
double climbQ=0,climbPeakQ=0,climbLimit=0;
const char *climbPhase="LIFTOFF";
struct ClimbCommand {double forward,up;};
ClimbCommand climbGuidance(double along,double radial,double curve,double gravity,double rating,
                           double rho,double drag,double radius){
    const double toGo=climbTarget()-origin.alt;
    const double vc=climbCircular(),dv=vc-along;
    const double pad=clamp((clearanceM-12.)/90.,0.,1.);
    const double weight=gravity-curve;
    const double budget=min(rating,2.6*standardG);
    // Leave support force in reserve on high-gravity worlds. Dynamic
    // pressure is computed in the same still-air frame as hull drag.
    climbLimit=min(maxQPa,max(0.,budget-gravity-1.)*vehicle.body.mass/dragArea);
    climbQ=.5*rho*vehicle.body.velocity.dot(vehicle.body.velocity);
    climbPeakQ=max(climbPeakQ,climbQ);
    double airSpeed=sqrt(1.88*climbLimit/max(1e-12,rho));
    // Plan the pitch-over and the final braking arc together. Radial
    // deceleration includes gravity and a component of main thrust, with
    // less authority when only a small tangential impulse remains.
    double stop=min(8.,.72*surfaceGravity(origin.planet)+.32+
                         min(3.,vc*vc/(2.2*climbTarget())));
    double remain=max(0.,toGo);
    double climbSpeed=sqrt(2*stop*remain);
    double pitch=78*rad;
    double airVertical=airSpeed*sin(pitch);
    bool dense=airVertical<climbSpeed;
    double vz=min(climbSpeed,airVertical);
    double timeLeft=max(1.,sqrt(2*remain/stop));
    double ax=dv/timeLeft;
    // Follow the nominal deceleration with a five-second correction
    // horizon. Avoid commanding a large nose-down pulse before the
    // attitude loop has time to finish turning onto the braking arc.
    double az=clamp((vz-radial)*.19-stop,-stop-1.3,budget);
    if(dense){
        double hSpeed=min(vc*.55,airSpeed*cos(pitch));
        ax=clamp((hSpeed-along)*1.4, -retroMax,budget*cos(pitch));
        az=clamp((vz-radial)*1.6,-weight,budget);
    }
    if(toGo<80){
        // Soft capture. The remaining impulse is applied by orbit hold.
        az=clamp(.48*toGo-1.45*radial,-stop,5.);
        ax=clamp(dv*.55,-retroMax,.94*budget);
    }
    double up=weight+az+drag*radial;
    double forward=ax+along*(drag+radial/radius);
    // Preserve the radial component under saturation. Proportional scaling
    // of both components lets an unreachable tangential demand defeat
    // altitude arrest and pushes the controller into repeated recaptures.
    up=clamp(up,-.7*budget,.975*budget);
    forward=min(forward,sqrt(max(0.,budget*budget-up*up)));
    double launch=pad*pad*(3-2*pad);
    forward*=launch;
    if(toGo>80&&up>0)forward=max(forward,min(budget,up)*launch/tan(pitch));
    // Point the main nozzles along the required acceleration. Use belly
    // thrust during pad clearance and while the hull rotates onto the burn.
    ascentPitch=launch*clamp(atan2(up-.4,max(1.,forward)),-62*rad,pitch);
    if(toGo<80)ascentPitch*=clamp((toGo-10)/70.,0.,1.);
    climbPhase=launch<1?"LIFTOFF":dense?"Q LIMIT":toGo<80?"CAPTURE":
        radial>vz-10?"PITCH OVER":"POWER CLIMB";
    double scale=budget/max(budget,hypot(forward,up));
    return {forward*scale,up*scale};
}
