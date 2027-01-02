// Also exercised by --weather-test. These checks require only the wind header
// and a checkWind(bool, message) callback.
{
    constexpr double kt=1852./3600.;
    WeatherTemperature summer{28,5};
    checkWind(summer.celsius(2000)==18 && summer.offsetK(2000)==16 &&
              summer.offsetK(15000)==summer.offsetK(11000),"Temperature profile altitude");
    EarthWind surfaceWind{12*kt,0};
    WindProfile profile;
    profile.count=2;
    profile.layers[0]={500,20,350};
    profile.layers[1]={1500,20,10};
    std::stringstream stream;
    profile.write(stream);
    WindProfile copy;
    copy.read(stream);
    checkWind(copy.count==2 && copy.layers[1].from==10,"Wind profile archive");
    for(auto bad:{"-1 1 1 1 1 4", "-1 1 1 1 1 2 1000 10 10 1000 20 20",
                  "-1 1 1 1 1 1 500 40", "250 1 1 1 1 0", "-1 1 1 -1 1 0"}){
        std::istringstream input(bad);
        bool invalid=false;
        try{copy.read(input);}catch(const std::runtime_error &){invalid=true;}
        checkWind(invalid && copy.count==2 && copy.layers[1].from==10,"Invalid wind profile accepted or partially applied");
    }
    auto field=WindField(WindField::Steady,42,copy);
    auto layered=field.sample(surfaceWind,-112,41,2000,1);
    auto mid=layered.atHeight(1000);
    checkWind(std::abs(mid.east)<1e-6 && mid.north<-10,"Wind bearing wrap");
    checkWind(layered.atHeight(0).east==0 && std::abs(layered.atHeight(10).east-12*kt)<1e-6 &&
              layered.atHeight(4000).east==layered.atHeight(1500).east,"Wind profile endpoints");
    for(double h:{10.,500.,1500.}){
        auto lo=layered.atHeight(h-.001),hi=layered.atHeight(h+.001);
        checkWind(std::hypot(hi.east-lo.east,hi.north-lo.north)<.001,"Wind layer discontinuity");
    }
    checkWind(field.sample({},0,0,0,0).atHeight(1500).north<-10,"Calm surface suppressed upper winds");
    checkWind(WindField(WindField::Uniform,42,copy).sample(surfaceWind,0,0,0,0).atHeight(1500).east==surfaceWind.east,
              "Uniform wind applied a layer");
    profile.count=0;
    profile.gustKts=24;
    profile.turbulence=profile.vertical=profile.variability=0;
    field=WindField(WindField::Dynamic,42,profile);
    double peak=0;
    for(int i=0;i<3000;i++){
        auto at=field.sample(surfaceWind,-112,41,2000,i*.1).atHeight(10);
        checkWind(at.east<=24*kt && at.east>=12*kt && at.up==0 && at.north==0,"Manual wind gust bounds");
        peak=std::max(peak,at.east);
    }
    checkWind(peak>23*kt,"Missing manual gust");
    profile.gustRate=2;
    auto fast=WindField(WindField::Dynamic,42,profile);
    checkWind(fast.sample(surfaceWind,0,0,0,3).atHeight(10).east==field.sample(surfaceWind,0,0,0,6).atHeight(10).east,
              "Gust rate");
    profile.gustKts=0;
    profile.vertical=2;
    auto up=WindField(WindField::Dynamic,42,profile).sample(surfaceWind,0,0,0,3).atHeight(10);
    checkWind(std::abs(up.up)>.001 && up.east==surfaceWind.east && up.north==0,"Independent vertical turbulence");
}
