// Session water forces. A hull is a grid of vertical displacement columns,
// so asymmetric entry and passing crests produce pitch and roll moments.
static double densityOf(WaterColumn c)
{
    return !c.inland ? 1025. : c.level==1278.625 ? 1160. : 1000.;
}
void applyWater(World &world,double gravity,double time)
{
    immersion=0;
    if (origin.planet!=Body::Earth) return;
    auto &b=vehicle.body;
    auto &s=vehicle.spec;
    auto hull=s.hull;
    if (!hull.volume)
    {
        double length=clamp(1.65*s.bodyRadius,2.,32.);
        double beam=clamp(.39*length,1.2,5.);
        double height=clamp(.5*beam,.65,2.5);
        hull={length,beam,height,-.44*height,(s.dry+s.fuel)*.00118,8};
    }
    auto center=world.water(origin.lon,origin.lat);
    if (origin.alt>center.level+max(hull.length,hull.beam)+4) return;
    // A long hull samples more wave phases than a car-sized object.
    bool seakeeping=hull.gm>0;
    int nx=seakeeping ? 24 : hull.length>40 ? 12 : 4;
    int ny=hull.beam>12 ? 5 : 3;
    double share=1./(nx*ny);
    V omega=b.omega(b.attitude,b.L);
    V forward=b.attitude.rotate(X),port=b.attitude.rotate(Y);
    double rollRate=omega.dot(forward);
    V columnOmega=seakeeping?omega-forward*rollRate:omega;
    double restoring=b.mass*gravity*hull.gm;
    double slopeMoment=0,secondMoment=0;
    double weightSum=0;
    // Taper the waterplane at bow and stern while preserving displacement.
    auto weight=[&](int i){double t=2*(i+.5)/nx-1;return 1-t*t*t*t;};
    if(seakeeping)for(int i=0;i<nx;i++)weightSum+=weight(i);
    sea::Spectrum waves{};
    bool initialized=false;
    for (int i=0;i<nx;++i)
        for (int j=0;j<ny;++j)
        {
            if(seakeeping)share=weight(i)/(ny*weightSum);
            double across=hull.beam*((j+.5)/ny-.5);
            V arm=b.attitude.rotate({hull.length*((i+.5)/nx-.5),across,
                                     hull.bottom+.5*hull.height});
            double lat=origin.lat+arm.y/(6371000*rad);
            double lon=origin.lon+arm.x/(6371000*rad*max(.001,cos(rad*origin.lat)));
            auto column=world.water(wrap(lon),clamp(lat,-90.,90.));
            if (!column.wet()) continue;
            if (!initialized)
            {
                waves=sea::spectrum(origin.lon,origin.lat,time,1,sea::swellCount);
                initialized=true;
            }
            float gain=world.swellGain(wrap(lon),lat,column.id,waves);
            double wave=gain*sea::displacement(waves,arm.x,arm.y,column.inland);
            double level=column.level+wave;
            if(seakeeping){
                slopeMoment+=share*across*wave;
                secondMoment+=share*across*across;
            }
            double wet=clamp(.5+(level-origin.alt-arm.z)/hull.height,0.,1.);
            if (!wet) continue;
            immersion+=wet*share;
            double rho=densityOf(column);
            double volume=hull.volume*(1-.78*flooding)*wet*share;
            arm=arm-Z*(.5*hull.height*(1-wet));
            // Keep the column heave and pitch. Replace only their roll moment
            // with the GM model below, including its own radiation damping.
            auto verticalForce=[&](double force){
                V f=Z*force;
                b.apply(f,arm);
                if(seakeeping)b.torque=b.torque-forward*arm.cross(f).dot(forward);
            };
            verticalForce(gravity*rho*volume);
            // Linear radiation damping supplements quadratic drag near equilibrium.
            double frequency=sqrt(gravity*rho*hull.volume/(hull.height*b.mass));
            double vertical=(b.velocity+columnOmega.cross(arm)).z;
            verticalForce(-b.mass*share*min(.3/step,1.4*frequency)*vertical*min(1.,wet*3));
            // Quadratic drag at the centre of each wet column. Bound the
            // impulse by the local effective mass during high-speed entry.
            V local=b.attitude.inverse().rotate(b.velocity+omega.cross(arm));
            auto resist=[&](double u,double area){
                double k=.5*rho*area*abs(u)*wet;
                return -u*min(k,.35*b.mass/step)*share;
            };
            V drag{resist(local.x,hull.axialDrag*hull.beam*hull.height),
                   resist(local.y,hull.length*hull.height),
                   resist(local.z,.8*hull.length*hull.beam)};
            V resistance=b.attitude.rotate(drag);
            b.apply(resistance,arm);
            if(seakeeping)b.torque=b.torque-forward*arm.cross(resistance).dot(forward);
        }
    if(seakeeping && secondMoment>0 && immersion>0){
        // Fit the mean transverse sea slope over the immersed footprint.
        // The advected wave phases supply encounter frequency without a
        // heading multiplier. Short, incoherent crests largely cancel.
        double waveSlope=slopeMoment/secondMoment;
        double speed=abs(b.velocity.dot(forward));
        double zeta=hull.rollDamping+.05*min(1.,speed/15.);
        double damping=2*zeta*sqrt(restoring*b.inertia.x);
        double moment=restoring*(waveSlope-port.z)-damping*rollRate
                     -b.inertia.x*1.6*abs(rollRate)*rollRate;
        b.torque=b.torque+forward*(moment*min(1.,immersion*3));
    }
    if (hull.floodSeconds>0)
        flooding=min(1.,flooding+immersion*step/hull.floodSeconds);
}
