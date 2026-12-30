// One rigid crankshaft with one or more geared disks. SI except RPM, degrees and inHg.
struct PropDrive {
    // Negative values follow the common lever when no split axis is bound.
    double powerAxis=-1, governorAxis=-1, mixture=1;
    int startKey=0;
    bool starter=false;
    double starterTorque=0,cutout=0;
    struct Disk {
        int foil, governor, bladeCount=0;
        V hub, axis;
        double radius,totalChord,inertia,ratio,low,high,minRPM,pFactor;
        double lever=1, pitch=0, turn=0, inflow=0;
        vector<int> blades;

        // Blade elements with constant geometric pitch (specified at 75% radius).
        // Dynamic inflow approaches the axial momentum solution, including static thrust.
        pair<double,double> loads(double omega,double speed,double rho,double sound,double dt){
            double thrust=0, torque=0, axial=speed+inflow;
            constexpr int count=16;
            double dr=.8*radius/count;
            for(int i=0;i<count;i++){
                double r=.2*radius+(i+.5)*dr, u=omega*r;
                double phi=atan2(axial,u), alpha=atan(.75*radius*tan(pitch*rad)/r)-phi;
                double v2=u*u+axial*axial;
                double lift=clamp(5.7*alpha,-1.35,1.35)*cos(alpha);
                double stall=max(0.,abs(alpha)-.22);
                double drag=.012+.018*lift*lift+1.65*pow(sin(stall),2)
                            +2*pow(max(0.,sqrt(v2)/sound-.85),2);
                double scale=.5*rho*v2*totalChord*dr;
                thrust+=scale*(lift*cos(phi)-drag*sin(phi));
                torque+=scale*r*(lift*sin(phi)+drag*cos(phi));
            }
            double diskMass=max(.001,rho*pi*radius*radius);
            double induced=.5*(sqrt(speed*speed+2*abs(thrust)/diskMass)-abs(speed));
            inflow+=(copysign(induced,thrust)-inflow)*(1-exp(-dt/.08));
            return {thrust,torque};
        }
    };
    vector<Disk> disks;
    vector<double> curve;
    // Full-throttle shaft output at rated RPM, bracketed by two ram pressures.
    struct Rating { double ft, lowHP, highHP, lowMP, highMP; };
    vector<Rating> ratings;
    double lowQ=0, highQ=0, referenceTorque=0;
    double inertia=0,friction=0,cap=0,idleTorque=0,critical=0,rated=0,idleMP=0,mp=0;
};
bool hasProps=false;
double propCommand=1;
float instrumentLight=.42f;
