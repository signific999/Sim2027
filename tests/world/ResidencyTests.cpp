#include "src/world/streaming/Residency.h"
#include "src/world/airports/fixture_range.h"

int main()
{
    using scenery::residency;
    if (!residency(-112, 40, false, false).utah) return 1;
    if (residency(-117, 40, false, false).utah || !residency(-117, 40, true, false).utah) return 2;
    if (residency(-118, 40, true, false).utah) return 3;
    if (!residency(-158, 21, false, false).hawaii) return 4;
    if (!residency(179, 25, false, false).hawaii) return 5;
    if (residency(-150, 24, false, false).hawaii || !residency(-150, 24, false, true).hawaii) return 6;
    if (residency(-149, 24, false, true).hawaii || residency(-158, 35, false, true).hawaii) return 7;
    // First 3 boards, 5 approach aids, 12 runway lamps, 40 taxi lamps.
    auto check=[](float metres,bool day,bool split,bool lamps,unsigned start,unsigned count){
        auto s=airfield::fixtures(metres*metres,3,8,20,60,day,split,lamps);
        return s.offset==start && s.count==count;
    };
    if(!check(420,true,false,false,0,8) || !check(420,false,false,false,0,60))return 8;
    if(!check(420,false,true,false,0,3) || !check(420,true,true,true,3,57))return 9;
    if(!check(900,false,true,false,0,0) || !check(2800,false,false,false,3,57))return 10;
    if(!check(3000,true,true,true,3,17) || !check(3000,true,false,false,3,5))return 11;
    if(!check(10500,false,false,false,3,17) || !check(10600,false,false,false,3,17))return 12;
    struct Box{float x,y,z,w;} box{-112,41,-111.97f,41.03f};
    auto distance=[&](float lon,float lat,float alt){
        return airfield::rangeSquared(box,airfield::eastScale(box.y,box.w),1300,1400,lon,lat,alt);
    };
    if(distance(-111.99f,41,1350)!=0 || distance(-112,41,1900)!=500*500)return 13;
    if(!airfield::within(distance(-112.005f,41,1300),420) ||
        airfield::within(distance(-112.01f,41,1300),420))return 14;
    if(airfield::within(distance(-112,41.17f,1300),14500))return 15;
    // Runway-only sites have neither boards nor taxiway records.
    if(airfield::fixtures(4000.f*4000.f,0,0,12,12,true,true,true).count!=12)return 16;
    if(airfield::fixtures(0,0,0,0,0,false,true,true).count)return 17;
    if(!check(22000,false,false,false,3,17) || !check(22000,true,false,false,3,5))return 18;
    if(!check(32000,true,true,true,3,17) || !check(32100,false,true,true,0,0))return 19;
    if(!check(22000,true,true,false,0,0))return 20;
    Box seam{179.95f,41.f,179.99f,41.02f};
    if(!airfield::within(airfield::rangeSquared(seam,81000,0,2,-179.8f,41,1000),22000))return 21;
    return 0;
}
