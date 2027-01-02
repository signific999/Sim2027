// Standalone C++20 test. Run from the repository root after the climate cook.
#include "../../src/environment/temperature_atlas.h"
#include <iostream>
#include <stdexcept>
#include <limits>

int main(){
    auto check=[](bool ok,const char *message){if(!ok)throw std::runtime_error(message);};
    TemperatureAtlas atlas;
    check(!atlas.load("build/no-such-atlas.bin") && !atlas.sample(0,0,0).valid,"Missing atlas");
    check(!atlas.load("src/environment/temperature_atlas.h"),"Invalid header");
    check(atlas.load() && atlas.ready(),"Temperature atlas unavailable");
    check(!atlas.sample(90,91,12).valid && !atlas.sample(0,0,std::numeric_limits<double>::infinity()).valid,
          "Invalid coordinate or time");
    constexpr double jan=(15.5-171)*24, july=(181+15.5-171)*24;
    auto north=atlas.sample(0,88.542,jan);
    check(std::abs(north.low+34.94)<.01 && std::abs(north.high+27.22)<.01 && std::abs(north.elevation-31)<.01,
          "Reference row at January midpoint");
    auto west=atlas.sample(-180,75,jan),east=atlas.sample(180,75,jan);
    check(west.low==east.low && west.high==east.high && west.elevation==east.elevation,"Antimeridian");
    check(std::abs(atlas.sample(-.0001,40,0).high-atlas.sample(359.9999,40,0).high)<1e-9,
          "Greenwich wrap");
    auto peak=atlas.sample(86,31,july);
    check(peak.elevation>3000,"Incorrect model elevation");
    auto slc=atlas.sample(-111.975,40.788,jan),summer=atlas.sample(-111.975,40.788,july);
    auto sydney=atlas.sample(151,-34,jan);
    check(summer.high>slc.high+10 && sydney.high>atlas.sample(151,-34,july).high,"Opposite seasons");
    check(atlas.sample(-149,61,jan).low<atlas.sample(-157,21,jan).low-15,"Regional temperature separation");
    check(atlas.sample(20,-90,0).valid && atlas.sample(20,90,0).valid,"Polar sample");
    double yearEnd=(365.-171.)*24.;
    check(std::abs(atlas.sample(10,40,yearEnd-.001).high-atlas.sample(10,40,yearEnd+.001).high)<.001,
          "Calendar boundary jump");
    std::cout<<"Temperature atlas passed. KSLC grid MSL "<<slc.elevation<<" m, January "
             <<slc.low<<" to "<<slc.high<<" C, July "<<summer.low<<" to "<<summer.high<<" C.\n";
}
