// Nondimensional velocities use Omega*R. Azimuth zero is aft, 90 degrees advancing.
// Solve the mean, sine and cosine flap balance by integrating section hinge moments.
// Keep the production inflow and hub reaction model for controlled A/B comparisons.
bool integrateBlade(double mu,double z,double omega,double p,double q,double pitch,
                    double ts,double tc,double inflow,double skew,double gamma,
                    double k2,double freq2,double solidity,V &beta,V &loads,
                    V previous,double rateSlope,V rateBias,V accelBias)
{
    const int nr=int(blade.radial),na=int(blade.azimuth);
    const double dx=(B-R0)/nr,weight=dx/na;
    const bool linear=blade.mode==1,table=blade.mode==2||blade.mode>=4;
    struct Ring {double x,chord,twist,t; const BladePolar *lo,*hi;};
    Ring rings[96];
    size_t next=1;
    const auto &st=blade.stations;
    for(int i=0;i<nr;i++){
        double x=R0+(i+.5)*dx;
        while(next+1<st.size()&&st[next].radius<x)++next;
        auto &lo=st[next-1],&hi=st[next];
        double t=clamp((x-lo.radius)/(hi.radius-lo.radius),0.,1.);
        rings[i]={x,std::lerp(lo.chord,hi.chord,t)/c,std::lerp(lo.twist,hi.twist,t),t,
                  lo.polar.get(),hi.polar.get()};
    }
    for(int it=0;it<10;it++){
        auto &stats=blade.stats;
        stats={180,-180,0,0,0,double(it+1)};
        if(blade.capture)blade.samples.clear();
        double mean=2*freq2/gamma,harmonic=2*(freq2-1)/gamma;
        V residual{mean*beta.x,harmonic*beta.y+4*k2*q/gamma,harmonic*beta.z-4*k2*p/gamma};
        V j0{mean,0,0},js{0,harmonic,0},jc{0,0,harmonic};
        // Average-acceleration Newmark step in shaft-angle time. Harmonics are in
        // nonrotating coordinates, so the rotating second derivative couples sine/cosine.
        V envelopeRate{};
        if(rateSlope>0){
            double d=rateSlope,g=2/gamma;
            envelopeRate=(beta-previous)*d+rateBias;
            V accel=(beta-previous)*(d*d)+accelBias;
            residual=residual+(accel+V{0,-2*envelopeRate.z,2*envelopeRate.y})*g;
            j0.x+=g*d*d;js.y+=g*d*d;jc.z+=g*d*d;
            js.z-=2*d*g;jc.y+=2*d*g;
        }
        double thrust=0;
        loads={};
        for(int j=0;j<na;j++){
            double az=2*pi*j/na,s=sin(az),co=cos(az);
            double flap=beta.x+beta.y*s+beta.z*co,deriv=beta.y*co-beta.z*s;
            deriv+=envelopeRate.x+envelopeRate.y*s+envelopeRate.z*co;
            double theta=pitch+ts*s+tc*co+theta_beta*flap;
            for(int i=0;i<nr;i++){
                const auto &r=rings[i];
                double x=r.x,arm=x-e,u=x+mu*s;
                double w=z+inflow*(1+skew*x*co)+x*(p*s+q*co)-arm*deriv-mu*co*flap;
                double speed=hypot(u,w),angle=theta+r.twist;
                double alpha=angle+atan2(w,u),normal,tangent,dw,dt;
                bool clipped=false;
                V coeff{cl0+a*alpha,cd0,a};
                if(linear){
                    // Small-angle polynomial evaluated without dividing by u at reverse flow.
                    double section=cl0+a*angle;
                    normal=u*(u*section+a*w);
                    tangent=cd0*u*u-w*(u*section+a*w);
                    dw=a*u;dt=a*u*u;
                    alpha=angle+(abs(u)>1e-8?w/u:0);
                    coeff.x=cl0+a*alpha;
                }else{
                    if(alpha>pi)alpha-=2*pi;
                    if(alpha< -pi)alpha+=2*pi;
                    if(table){
                        V left=r.lo->sample(alpha,clipped),right=r.hi->sample(alpha,clipped);
                        coeff=left+(right-left)*r.t;
                        if(blade.mode==4)coeff.y=cd0;
                        if(blade.mode==5){coeff.x=cl0+a*alpha;coeff.z=a;}
                    }
                    normal=speed*(u*coeff.x+w*coeff.y);
                    tangent=speed*(u*coeff.y-w*coeff.x);
                    // Quasi-Newton slope freezes drag during a correction, then resamples both curves.
                    dt=speed*u*coeff.z;
                    dw=speed>1e-9?(normal*w+dt*u)/(speed*speed)+speed*coeff.y:0;
                }
                double f=weight*r.chord,scale=.5*solidity*f;
                thrust+=scale*normal;
                loads.x+=scale*x*tangent;
                // Normal load is tilted by the disc frame in Rotor::update.
                // Only resolve the tangential load into wind axes here.
                loads.y+=scale*s*tangent;
                loads.z-=scale*co*tangent;
                double h=f*arm/a;
                residual=residual-V{1,2*s,2*co}*(normal*h);
                V gradient=V{1,s,co}*(dt*theta_beta-dw*(mu*co+arm*rateSlope))+V{0,-co,s}*(dw*arm);
                j0=j0-gradient*h;
                js=js-gradient*(2*s*h);
                jc=jc-gradient*(2*co*h);
                double deg=alpha*180/pi;
                stats.minAlpha=min(stats.minAlpha,deg);
                stats.maxAlpha=max(stats.maxAlpha,deg);
                stats.reverse+=u<0;stats.clipped+=clipped;
                if(blade.capture)blade.samples.push_back({x,az*180/pi,deg,coeff.x,coeff.y,speed*omega*R,
                    scale*normal,scale*x*tangent,double(u<0),double(clipped)});
            }
        }
        stats.reverse/=nr*na;stats.clipped/=nr*na;
        stats.flapError=cyclic?residual.length():abs(residual.x);
        if(!std::isfinite(stats.flapError+thrust+loads.length()))return false;
        if(stats.flapError<1e-7){
            CT=thrust;
            return true;
        }
        V delta{};
        if(cyclic){
            double det=j0.dot(js.cross(jc));
            if(abs(det)<1e-14)return false;
            delta=(js.cross(jc)*residual.x+jc.cross(j0)*residual.y+j0.cross(js)*residual.z)*(1/det);
        }else{
            if(abs(j0.x)<1e-12)return false;
            delta.x=residual.x/j0.x;
        }
        beta=beta-delta*min(1.,.15/max(1e-12,delta.length()));
    }
    return false;
}
