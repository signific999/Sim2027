#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// A sparse body-fixed shell supplies the same physical obstacles to scenery,
// wheel contact and recovery searches. No dependency on the graphics quality,
// observer grid, streamed page or render frame. Angles in degrees unless noted.
namespace planet {
// Sweep the walker against the same rounded shoulder used for wheel
// contacts. The actor can step over small fragments. An overlapping start
// (a restored save for example) must always allow motion out of the rock.
template<class Query>
void slideBoulders(double radius,double feet,double &east,double &north,Query query)
{
    const double distance=std::hypot(east,north);
    if(distance<1e-9 || distance>9)return; // physical steps only, never teleports
    double x=0,y=0;
    for(int pass=0;pass<2;++pass){
        const double length2=east*east+north*north;
        if(length2<1e-18)break;
        double first=1,nx=0,ny=0;
        query(distance+2.,[&](double e,double n,double ground,double r,double,double aspect){
            if(r*aspect<.32 || ground+.93*r*aspect<feet+.25 || ground>feet+1.6)return;
            double dx=e*(1+ground/radius)-x,dy=n*(1+ground/radius)-y;
            double approach=dx*east+dy*north;
            if(approach<=0)return;
            double width=.78*r+.22;
            double disc=approach*approach-length2*(dx*dx+dy*dy-width*width);
            if(disc<=0)return;
            double t=std::max(0.,(approach-std::sqrt(disc))/length2);
            if(t>=first)return;
            dx-=t*east;dy-=t*north;
            double d=std::hypot(dx,dy);
            if(d<1e-9)return;
            first=t;nx=dx/d;ny=dy/d;
        });
        if(first==1){x+=east;y+=north;break;}
        double t=std::max(0.,first-.001/std::sqrt(length2));
        x+=t*east;y+=t*north;
        double inward=nx*east+ny*north;
        east=(1-t)*(east-inward*nx);
        north=(1-t)*(north-inward*ny);
    }
    east=x;north=y;
}

template<class Visit>
void boulderField(double radius, std::uint32_t salt, double lon, double lat, double range, Visit visit)
{
    constexpr double degree = 3.141592653589793 / 180.;
    constexpr double pitch = 38.; // metres
    const double sl = std::sin(lon*degree), cl = std::cos(lon*degree);
    const double sp = std::sin(lat*degree), cp = std::cos(lat*degree);
    const double x0 = radius*cp*cl, y0 = radius*cp*sl, z0 = radius*sp;
    // Query only cells whose jittered point can project into the range.
    // Half a cell allows for radial projection. The extra metre covers the
    // tangent-to-chord difference even in the 225 m visual query.
    const double margin = range + .5*pitch + 1;
    auto cell = [](double p){return int(std::floor(p/pitch));};
    for(int k=cell(z0-margin);k<=cell(z0+margin);++k)
    for(int j=cell(y0-margin);j<=cell(y0+margin);++j)
    for(int i=cell(x0-margin);i<=cell(x0+margin);++i){
        std::uint32_t seed = salt ^ unsigned(i)*73856093u ^ unsigned(j)*19349663u ^ unsigned(k)*83492791u;
        auto random=[&](){
            seed+=0x9e3779b9u;
            auto h=seed;
            h=(h^(h>>16))*0x7feb352du;
            h=(h^(h>>15))*0x846ca68bu;
            return double(h^(h>>16))/4294967296.;
        };
        if(random()>.16)continue;
        const double x=(i+random())*pitch,y=(j+random())*pitch,z=(k+random())*pitch;
        const double d=std::sqrt(x*x+y*y+z*z);
        if(std::abs(d-radius)>.5*pitch)continue;
        const double east=(cl*y-sl*x)*(radius/d);
        const double north=(cp*z-sp*(cl*x+sl*y))*(radius/d);
        if(east*east+north*north>range*range)continue;
        const double a=std::atan2(y,x)/degree,b=std::atan2(z,std::hypot(x,y))/degree;
        const double size=random();
        // Rotate from the rock's local east into the observer's tangent
        // frame. atan2 keeps the basis continuous over the longitude seam.
        const double angle=random()*360*degree+std::atan2(sp*std::sin((a-lon)*degree),std::cos((a-lon)*degree));
        const double aspect=.58+.6*random();
        visit(a,b,east,north,.38+1.34*size*size,angle,aspect);
    }
}
}
