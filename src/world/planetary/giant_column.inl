// Advisory only. The simulator uses an equatorial-radius sphere and a
// nonrotating atmosphere for this approximation. No giant contact surface.
// NASA/NSSDC planetary factsheets (jupiterfact, saturnfact, uranusfact,
// neptunefact): density at one bar and scale height, SI. Neptune uses the
// upper end of the listed scale-height interval. These constant-scale
// extrapolations omit winds, variable temperature, ablation and heating.
struct GiantColumn {
    double rhoBar=0,scale=0;
    double factor(double height)const{
        return scale>0?std::exp(-std::max(0.,height)/scale):0;
    }
    double density(double height)const{return rhoBar*factor(height);}
    double pressure(double height)const{return 100000.*factor(height);}
    // Two-body energy of the current trajectory, evaluated on the way
    // to periapsis. Never extrapolate into the planet.
    double q(double height,double radius,double mu,double energy)const{
        return density(height)*std::max(0.,energy+mu/(radius+std::max(0.,height)));
    }
    // Dynamic pressure decreases monotonically at fixed energy. This
    // crossing is a load indicator, never a minimum safe altitude.
    double crossing(double radius,double mu,double energy,double limit)const{
        if(scale<=0||limit<=0||q(0,radius,mu,energy)<=limit)return 0;
        double lo=0,hi=scale*64;
        for(int j=0;j<23;j++){
            double h=(lo+hi)*.5;
            if(q(h,radius,mu,energy)>limit)lo=h;
            else hi=h;
        }
        return hi;
    }
};
inline GiantColumn giantColumn(Body body){
    switch(body){
    case Body::Jupiter:return {.16,27000.};
    case Body::Saturn:return {.19,59500.};
    case Body::Uranus:return {.42,27700.};
    case Body::Neptune:return {.45,20300.};
    default:return {};
    }
}
