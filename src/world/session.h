#pragma once
#include "src/environment/weather.h"
#include "src/input/actor.h"
#include "src/vehicles/vehicle_start.h"
#include "deps/astronomy.h"
#include <array>
#include <sstream>

// Stable serialized order. Name, primary (self for planets), radius in metres,
// gravity (0 uses the surface site), Astronomy Engine ID, satellite track.
#define SIM_WORLDS(X)  \
    X(Earth,Earth,6371000.,9.80665,BODY_EARTH,-1) \
    X(Moon,Earth,1737400.,1.62,BODY_MOON,-1) \
    X(Mars,Mars,3396190.,3.71,BODY_MARS,-1) \
    X(Mercury,Mercury,2439700,0,BODY_MERCURY,-1) \
    X(Venus,Venus,6051800,0,BODY_VENUS,-1) \
    X(Jupiter,Jupiter,71492000,24.79,BODY_JUPITER,-1) \
    X(Io,Jupiter,1821600,0,BODY_INVALID,0) \
    X(Europa,Jupiter,1560800,0,BODY_INVALID,1) \
    X(Ganymede,Jupiter,2634100,0,BODY_INVALID,2) \
    X(Callisto,Jupiter,2410300,0,BODY_INVALID,3) \
    X(Saturn,Saturn,60268000,10.44,BODY_SATURN,-1) \
    X(Mimas,Saturn,198200,0,BODY_INVALID,0) \
    X(Enceladus,Saturn,252100,0,BODY_INVALID,1) \
    X(Tethys,Saturn,531100,0,BODY_INVALID,2) \
    X(Dione,Saturn,561400,0,BODY_INVALID,3) \
    X(Rhea,Saturn,763800,0,BODY_INVALID,4) \
    X(Titan,Saturn,2574730,0,BODY_INVALID,5) \
    X(Uranus,Uranus,25559000,8.69,BODY_URANUS,-1) \
    X(Neptune,Neptune,24764000,11.15,BODY_NEPTUNE,-1)
#define SIM_ID(n,p,r,g,a,k) n,
enum class Body { SIM_WORLDS(SIM_ID) };
#undef SIM_ID
#define SIM_NAME(n,p,r,g,a,k) #n,
inline constexpr const char *bodyNames[] = { SIM_WORLDS(SIM_NAME) };
#undef SIM_NAME
struct OrbitRecord {Body primary;double radius,gravity;astro_body_t astro;int track;};
#define SIM_RECORD(n,p,r,g,a,k) {Body::p,r,g,a,k},
inline constexpr OrbitRecord orbitRecords[]={ SIM_WORLDS(SIM_RECORD) };
#undef SIM_RECORD
#undef SIM_WORLDS
inline constexpr int worldCount=int(sizeof(bodyNames)/sizeof(*bodyNames));
inline constexpr bool outerWorld(Body b){return int(b)>=3;}
// Surface catalogue. File stems, projection, signed height decode and
// shader material must agree across preview, driving, VR and inspection.
struct SurfaceSite {
    Body body;
    int slot;
    const char *stem;
    double latitude,longitude,gravity;
    int material; // Mercury -1..-3, ice 0, Titan 1..3, Venus 4, Io 5, survey-free moon 6
    float heightScale=250;
    bool hasDatum=false, regionalDEM=false;
};
// Hydrographic overlooks use the rolling DEM, with dry ground starts
// for vehicles and elevated rotor views in the surface explorer.
struct TitanLookout {
    const char *id,*label,*stem;
    double lat,lon,heading,pitch;
    float hover;
};
inline constexpr TitanLookout titanLookouts[]={
    {"vidfork","Titan - Vid tributary junction","TitanFork",73.92125,116.113,100,-25,125},
    {"vidmouth","Titan - Vid canyon mouth","TitanMouth",74.26044,114.54,286,-21,235},
    {"ligeiacape","Titan - Ligeia headland","TitanCape",75.12,112.51,134,-18,315}
};
inline constexpr SurfaceSite titanLookoutSite(int i){
    auto &v=titanLookouts[i];
    return {Body::Titan,5+i,v.stem,v.lat,v.lon,1.352,3};
}
inline constexpr SurfaceSite surfaceSites[]={
    {Body::Mercury,0,"Mercury0",32.57,162.7,3.70,-1,1024,true,true},
    {Body::Mercury,1,"Mercury1",85.15,62.92,3.70,-2,1024,true,true},
    {Body::Mercury,2,"Mercury2",-56.30,-38.02,3.70,-3,1024,true,true},
    {Body::Venus,0,"Venus",-7.5,-56.5,8.87,4,250,true},
    {Body::Io,0,"Io",-18.43,104.72,1.796,5},
    {Body::Europa,0,"Europa",-68,0,1.315,0},
    {Body::Enceladus,0,"Enceladus",-75,0,.113,0},
    {Body::Ganymede,0,"Ganymede",14,-36,1.42507130,6},
    {Body::Callisto,0,"Callisto",-23,52,1.23577355,6},
    {Body::Mimas,0,"Mimas",9,-31,0.06372921,6},
    {Body::Tethys,0,"Tethys",-14,26,0.14611245,6},
    {Body::Dione,0,"Dione",21,44,0.23198934,6},
    {Body::Rhea,0,"Rhea",-17,-41,0.26387431,6},
    {Body::Titan,0,"Titan0",-10.6,167.7,1.352,1},
    {Body::Titan,1,"Titan1",8,-75,1.352,2},
    {Body::Titan,2,"Titan2",77,-110,1.352,3},
    {Body::Titan,3,"TitanVid",73.503,117.204,1.352,3},
    {Body::Titan,4,"TitanLigeia",74.750,112.750,1.352,3},
    titanLookoutSite(0),titanLookoutSite(1),titanLookoutSite(2)
};
inline constexpr const SurfaceSite* findSite(Body b,int slot=0){
    for(auto &s:surfaceSites)if(s.body==b&&s.slot==slot)return &s;
    return nullptr;
}
inline constexpr bool localWorld(Body b){return findSite(b)!=nullptr;}
inline constexpr bool vacuumSurface(Body b){
    return b==Body::Moon||(localWorld(b)&&b!=Body::Venus&&b!=Body::Titan);
}
inline constexpr double surfaceGravity(Body b){
    if(auto s=findSite(b))return s->gravity;
    return orbitRecords[int(b)].gravity;
}
inline constexpr double bodyRadius(Body b){return orbitRecords[int(b)].radius;}
#include "planetary/landmarks.h"
// Free camera only. The target elevation is resolved again every frame
// because more detailed samples may become available on the approach.
inline float landingProgress(float elapsed,float start){
    return clamp(elapsed/clamp(4*log1pf(start/8),4.f,60.f),0.f,1.f);
}
inline float descentClearance(float t,float start){
    return 8*expm1f((1-t*t*(3-2*t))*log1pf(start/8));
}
inline float landingAngle(float t,float start){
    float look=clamp((t-.24f)/.76f,0.f,1.f);
    return start+(-.13f-start)*look*look*(3-2*look);
}
struct Destination
{
    const char *id, *name;
    Body body;
    double lat, lon, clearance, heading, pitch;
    const char *zoneId;
    bool roadDeck=false;
};
inline constexpr Destination titanLookoutEntry(int i){
    auto &v=titanLookouts[i];
    return {v.id,v.label,Body::Titan,v.lat,v.lon,2.1,v.heading,v.pitch,"UTC"};
}
inline constexpr Destination defaultPlaces[] = {
    {"slc", "Salt Lake City International", Body::Earth, 40.788, -111.977, 1863, 87, -14, "Mountain Standard Time"},
    {"runway", "Salt Lake City runway", Body::Earth, 40.788, -111.97468, 2.1, 354, -5, "Mountain Standard Time"},
    {"alps", "Swiss Alps", Body::Earth, 46.53, 7.96, 4200, 140, -25, "W. Europe Standard Time"},
    {"fuji", "Mount Fuji", Body::Earth, 35.26, 138.70, 5300, 0, -20, "Tokyo Standard Time"},
    {"downtown", "Salt Lake downtown", Body::Earth, 40.752, -111.901, 260, 32, -18, "Mountain Standard Time"},
    {"wasatch", "Wasatch forest", Body::Earth, 40.65, -111.63, 100, 40, -27, "Mountain Standard Time"},
    {"desert", "Utah scrubland", Body::Earth, 40.55, -112.33, 3, 40, -10, "Mountain Standard Time"},
    {"tranquility", "Sea of Tranquility", Body::Moon, .674, 23.473, 110000, 110, -44, "UTC"},
    {"tycho", "Tycho crater", Body::Moon, -44.8, -11.36, 85000, 0, -76, "UTC"},
    {"olympus", "Olympus Mons", Body::Mars, 16.0, -133.8, 210000, 0, -58, "UTC"},
    {"gale", "Gale crater", Body::Mars, -5.4, 137.8, 115000, 0, -72, "UTC"},
    {"copernicus", "Copernicus Base", Body::Moon, 9.7282, -20.1037, 165, -35, -22, "UTC"},
    {"jezero", "Jezero Base", Body::Mars, 19.0573, 79.5637, 138, -33, -22, "UTC"},
    {"saltwater","Great Salt Lake",Body::Earth,40.86,-112.32,6,265,-11,"Mountain Standard Time"},
    {"utahlake","Utah Lake",Body::Earth,40.20,-111.78,5,85,-10,"Mountain Standard Time"},
    {"pacific","Pacific Ocean",Body::Earth,32.5,-119.5,7,260,-12,"Pacific Standard Time"},
    {"maui","Maui - Kahului",Body::Earth,20.8986,-156.4305,360,202,-22,"Hawaiian Standard Time"},
    {"oahu","Oahu - Honolulu",Body::Earth,21.316,-157.922,360,100,-20,"Hawaiian Standard Time"},
    {"kauai","Kauai - Lihue",Body::Earth,21.976,-159.339,360,295,-21,"Hawaiian Standard Time"},
    {"kona","Hawaii - Kona",Body::Earth,19.739,-156.046,360,181,-21,"Hawaiian Standard Time"},
    {"hilo","Hawaii - Hilo",Body::Earth,19.721,-155.049,360,260,-21,"Hawaiian Standard Time"},
    {"haleakala","Maui - Haleakala",Body::Earth,20.7097,-156.253,700,64,-25,"Hawaiian Standard Time"},
    {"maunakea","Hawaii - Mauna Kea",Body::Earth,19.821,-155.468,720,145,-23,"Hawaiian Standard Time"},
    {"napali","Kauai - Na Pali Coast",Body::Earth,22.17,-159.665,720,57,-21,"Hawaiian Standard Time"},
    {"molokai","Molokai",Body::Earth,21.153,-157.096,360,82,-20,"Hawaiian Standard Time"},
    {"lanai","Lanai",Body::Earth,20.785,-156.951,360,45,-20,"Hawaiian Standard Time"},
    {"niihau","Niihau",Body::Earth,21.90,-160.15,650,155,-26,"Hawaiian Standard Time"},
    {"kahoolawe","Kahoolawe",Body::Earth,20.55,-156.60,650,90,-24,"Hawaiian Standard Time"},
    {"nihoa","Nihoa",Body::Earth,23.06,-161.92,340,270,-43,"Hawaiian Standard Time"},
    {"necker","Mokumanamana",Body::Earth,23.57481,-164.70074,300,270,-42,"Hawaiian Standard Time"},
    {"frigate","French Frigate Shoals",Body::Earth,23.86889,-166.28556,640,115,-35,"Hawaiian Standard Time"},
    {"gardner","Gardner Pinnacles",Body::Earth,24.99833,-167.99898,125,335,-55,"Hawaiian Standard Time"},
    {"maro","Maro Reef",Body::Earth,25.42,-170.59,1500,180,-52,"Hawaiian Standard Time"},
    {"laysan","Laysan",Body::Earth,25.77972,-171.73009,620,195,-34,"Hawaiian Standard Time"},
    {"lisianski","Lisianski",Body::Earth,26.06898,-173.96676,560,155,-40,"Hawaiian Standard Time"},
    {"pearlhermes","Pearl and Hermes Atoll",Body::Earth,27.78861,-175.81806,920,32,-34,"Hawaiian Standard Time"},
    {"midway","Midway Atoll",Body::Earth,28.208,-177.37,560,70,-28,"UTC-11"},
    {"kure","Kure Atoll",Body::Earth,28.3937,-178.29528,700,315,-39,"Hawaiian Standard Time"},
    {"kslc16l","KSLC - 16L runway",Body::Earth,40.806241568,-111.976791659,2.1,174.962,-5,"Mountain Standard Time"},
    {"kslc34l","KSLC - 34L runway",Body::Earth,40.776187861,-111.995610663,2.1,354.947,-5,"Mountain Standard Time"},
    {"kslc35","KSLC - 35 runway",Body::Earth,40.774547286,-111.962069449,2.1,359.997,-5,"Mountain Standard Time"},
    {"kslc34r","KSLC - 34R final",Body::Earth,40.760289675,-111.971461950,100,354.962,-5,"Mountain Standard Time"},
    {"kslch11","KSLC - H11 to 16L",Body::Earth,40.8016648329,-111.9775213975,2.1,84.96,-10,"Mountain Standard Time"},
    {"kslcapron","KSLC - Terminal apron",Body::Earth,40.7874903390,-111.9892931144,2.1,84.96,-6,"Mountain Standard Time"},
    {"kpvu","KPVU - Provo 13",Body::Earth,40.2293560594,-111.7316849819,2.1,145.795,-5,"Mountain Standard Time"},
    {"kpvu31","KPVU - Provo 31",Body::Earth,40.2115427739,-111.7158901847,2.1,325.795,-5,"Mountain Standard Time"},
    {"kpvu18","KPVU - Provo 18",Body::Earth,40.2254183211,-111.7206608604,2.1,191.768,-5,"Mountain Standard Time"},
    {"kpvu36","KPVU - Provo 36",Body::Earth,40.2096376456,-111.7249492730,2.1,11.768,-5,"Mountain Standard Time"},
    {"phmkroad","PHMK - Molokai Airport",Body::Earth,21.155949645,-157.092997724,2.1,60.524,-4,"Hawaiian Standard Time"},
    {"molokairoad","Molokai - Kamehameha V Highway",Body::Earth,21.078085660,-156.990940704,2.1,109.388,-4,"Hawaiian Standard Time"},
    {"halawaroad","Molokai - Halawa approach",Body::Earth,21.120270738,-156.733391669,2.1,33.460,-4,"Hawaiian Standard Time"},
    {"maunaloaroad","Molokai - Maunaloa",Body::Earth,21.146340619,-157.195407762,2.1,294.415,-4,"Hawaiian Standard Time"},
    {"phnyroad","PHNY - Lanai Airport",Body::Earth,20.793509035,-156.952008750,2.1,330.167,-4,"Hawaiian Standard Time"},
    {"lanairoad","Lanai City",Body::Earth,20.821179935,-156.916471180,2.1,337.208,-4,"Hawaiian Standard Time"},
    {"maneleroad","Lanai - Manele Road",Body::Earth,20.753767981,-156.895362593,2.1,211.031,-4,"Hawaiian Standard Time"},
    {"phliroad","PHLI - Mokulele Loop",Body::Earth,21.980877866,-159.347846993,2.1,314.596,-4,"Hawaiian Standard Time"},
    {"hanaleiroad","Kauai - Hanalei approach",Body::Earth,22.205003739,-159.486617147,2.1,238.921,-4,"Hawaiian Standard Time"},
    {"poipuroad","Kauai - Poipu Road",Body::Earth,21.882877668,-159.467639207,2.1,139.080,-4,"Hawaiian Standard Time"},
    {"waimearoad","Kauai - Waimea Canyon",Body::Earth,22.069493523,-159.663276208,2.1,316.419,-4,"Hawaiian Standard Time"},
    {"kokeeroad","Kauai - Kokee Road",Body::Earth,22.129347628,-159.657893020,2.1,95.524,-4,"Hawaiian Standard Time"},
    {"phkoroad","PHKO - Kona Airport",Body::Earth,19.736966330,-156.039647810,2.1,4.828,-4,"Hawaiian Standard Time"},
    {"saddleroad","Hawaii - Saddle Road",Body::Earth,19.737161949,-155.509544559,2.1,135.453,-4,"Hawaiian Standard Time"},
    {"phtoroad","PHTO - Hilo Airport",Body::Earth,19.715385479,-155.046514965,2.1,89.338,-4,"Hawaiian Standard Time"},
    {"keabase","Mauna Kea - Access Road",Body::Earth,19.697615689,-155.463463978,2.1,20.677,-4,"Hawaiian Standard Time"},
    {"keagravel","Mauna Kea - Compacted switchbacks",Body::Earth,19.771547908,-155.450744572,2.1,67.752,-4,"Hawaiian Standard Time"},
    {"keasummit","Mauna Kea - Upper road",Body::Earth,19.811156702,-155.468242420,2.1,339.514,-4,"Hawaiian Standard Time"},
    {"phnlroad","PHNL - Rodgers Boulevard",Body::Earth,21.336102346,-157.918515670,2.1,7.388,-4,"Hawaiian Standard Time"},
    {"h1road","Honolulu - H-1 East",Body::Earth,21.334977794,-157.875809115,2.1,116.004,-4,"Hawaiian Standard Time"},
    {"paliroad","Oahu - Pali Highway",Body::Earth,21.349816377,-157.825016523,2.1,52.970,-4,"Hawaiian Standard Time"},
    {"nimitzroad","Honolulu - Nimitz Highway",Body::Earth,21.313168813,-157.865294493,2.1,165.927,-4,"Hawaiian Standard Time"},
    {"waikikiroad","Waikiki - Kalakaua Avenue",Body::Earth,21.278131218,-157.827865445,2.1,133.578,-4,"Hawaiian Standard Time"},
    {"phogroad","PHOG - Lanui Circle",Body::Earth,20.89515499,-156.43691965,2.1,330.12,-4,"Hawaiian Standard Time"},
    {"hanaroad","Maui - Road to Hana",Body::Earth,20.89345281,-156.21720008,2.1,151.72,-4,"Hawaiian Standard Time"},
    {"summitroad","Maui - Haleakala Crater Road",Body::Earth,20.75960432,-156.23116921,2.1,188.87,-4,"Hawaiian Standard Time"},
    {"kiheiroad","Maui - Kihei",Body::Earth,20.7613633,-156.44982948,2.1,164.93,-4,"Hawaiian Standard Time"},
    {"kslcroad","KSLC - Terminal Drive",Body::Earth,40.78412116,-111.98220122,2.1,265.42,-4,"Mountain Standard Time"},
    {"parleys","Parleys Canyon - I-80 east",Body::Earth,40.71737212,-111.78366811,2.1,15.62,-4,"Mountain Standard Time"},
    {"bigwood","Big Cottonwood Canyon - SR 190",Body::Earth,40.62314652,-111.76882449,2.1,37.34,-4,"Mountain Standard Time"},
    {"littlewood","Little Cottonwood Canyon - SR 210",Body::Earth,40.57168353,-111.76760236,2.1,99.13,-4,"Mountain Standard Time"},
    {"kpvuroad","KPVU - Mike Jense Parkway",Body::Earth,40.2197348,-111.71781878,2.1,72.53,-4,"Mountain Standard Time"},
    {"canyon","Provo Canyon - US 189 east",Body::Earth,40.31529646,-111.65341601,2.1,61.38,-4,"Mountain Standard Time"},
    {"deercreek","Deer Creek - US 189",Body::Earth,40.40504749,-111.53169293,2.1,33.86,-4,"Mountain Standard Time"},
    {"heberroad","Heber Valley - US 189",Body::Earth,40.46913381,-111.45083213,2.1,52.44,-4,"Mountain Standard Time"},
    {"provo","Provo - Downtown",Body::Earth,40.224,-111.67,410,20,-23,"Mountain Standard Time"},
    {"kslcfoxtrot","KSLC - Taxiway F",Body::Earth,40.7920083999,-111.9891750085,2.1,84.96,-6,"Mountain Standard Time"},
    {"phko","PHKO - Runway 17",Body::Earth,19.7526853122,-156.0443927144,2.1,184.814,-5,"Hawaiian Standard Time"},
    {"phli","PHLI - Runway 03",Body::Earth,21.9737345777,-159.3479277863,2.1,45.011,-5,"Hawaiian Standard Time"},
    {"phmk","PHMK - Runway 05",Body::Earth,21.1502139519,-157.0999852099,2.1,60.424,-5,"Hawaiian Standard Time"},
    {"phnl","PHNL - Runway 08R",Body::Earth,21.3068037634,-157.9445974761,2.1,90.003,-5,"Hawaiian Standard Time"},
    {"phny","PHNY - Runway 03",Body::Earth,20.7815072719,-156.9556379433,2.1,44.044,-5,"Hawaiian Standard Time"},
    {"phog","PHOG - Runway 02",Body::Earth,20.8901025393,-156.4356032440,2.1,34.975,-5,"Hawaiian Standard Time"},
    {"phto","PHTO - Runway 08",Body::Earth,19.7213699238,-155.0565376811,2.1,90.008,-5,"Hawaiian Standard Time"},
    {"deerwater","Deer Creek Reservoir",Body::Earth,40.45737,-111.48270,4,205,-10,"Mountain Standard Time"},
    {"centerstreet","Drive - Provo - Center Street east",Body::Earth,40.233825793,-111.706768910,2.1,90.000,-4,"Mountain Standard Time"},
    {"university","Drive - Provo - University Avenue north",Body::Earth,40.283199484,-111.658511280,2.1,353.355,-4,"Mountain Standard Time"},
    {"slceast","Drive - Salt Lake City - I-80 east",Body::Earth,40.719575399,-111.856075145,2.1,89.601,-4,"Mountain Standard Time"},
    {"riverbend","Drive - Provo Canyon - US 189 east",Body::Earth,40.348186588,-111.593040758,2.1,75.910,-4,"Mountain Standard Time"},
    {"cottonwood","Drive - Big Cottonwood - SR 190 east",Body::Earth,40.642405680,-111.681578060,2.1,93.871,-4,"Mountain Standard Time"},
    {"kalakaua","Drive - Honolulu - Kalakaua Avenue",Body::Earth,21.289182672,-157.834982769,2.1,153.331,-4,"Hawaiian Standard Time"},
    {"mauisouth","Drive - Maui - Veterans Highway south",Body::Earth,20.830944076,-156.466090885,2.1,186.186,-4,"Hawaiian Standard Time"},
    {"kuhio","Drive - Kauai - Kuhio Highway west",Body::Earth,22.203466264,-159.373069378,2.1,254.421,-4,"Hawaiian Standard Time"},
    {"molokaicoast","Drive - Molokai - South coast east",Body::Earth,21.056061490,-156.901818315,2.1,100.388,-4,"Hawaiian Standard Time"},
    {"i15orem","Drive - I-15 north from Orem",Body::Earth,40.298314973,-111.725577003,2.1,359.555,-4,"Mountain Standard Time"},
    {"i15draper","Drive - I-15 north from Draper",Body::Earth,40.546258840,-111.895008109,2.1,349.633,-4,"Mountain Standard Time"},
    {"i15south","Drive - I-15 south from North Salt Lake",Body::Earth,40.844779868,-111.915272226,2.1,189.474,-4,"Mountain Standard Time"},
    {"i15provo","Drive - I-15 south toward Provo",Body::Earth,40.570305106,-111.900210054,2.1,176.877,-4,"Mountain Standard Time"},
    {"beltwest","Drive - I-215 west side - southbound",Body::Earth,40.817553175,-111.949508967,2.1,178.449,-4,"Mountain Standard Time"},
    {"belteast","Drive - I-215 south leg - eastbound",Body::Earth,40.631716375,-111.838986724,2.1,72.329,-4,"Mountain Standard Time"},
    {"beltreturn","Drive - I-215 toward KSLC",Body::Earth,40.639843385,-111.808349432,2.1,178.949,-4,"Mountain Standard Time"},
    {"sr92","Drive - SR 92 - Lehi east of I-15",Body::Earth,40.432381778,-111.872645710,2.1,82.078,-4,"Mountain Standard Time"},
    {"afcanyon","Drive - American Fork Canyon - SR 92",Body::Earth,40.439401053,-111.720007246,2.1,38.705,-4,"Mountain Standard Time"},
    {"alpineloop","Drive - Alpine Loop toward Sundance",Body::Earth,40.435266612,-111.615936613,2.1,143.153,-4,"Mountain Standard Time"},
    {"stacknorth","Drive - I-15 north over I-215",Body::Earth,40.631577864,-111.904221495,2.1,342.147,-4,"Mountain Standard Time"},
    {"stacksouth","Drive - I-15 south over I-215",Body::Earth,40.639350970,-111.903833009,2.1,196.841,-4,"Mountain Standard Time"},
    {"stackeast","Drive - I-215 east under I-15",Body::Earth,40.635914187,-111.909982261,2.1,99.157,-4,"Mountain Standard Time"},
    {"stackwest","Drive - I-215 west under I-15",Body::Earth,40.635260217,-111.899893908,2.1,283.287,-4,"Mountain Standard Time"},
    {"airportover","Drive - I-215 south over I-80",Body::Earth,40.769400323,-111.949679787,2.1,187.813,-4,"Mountain Standard Time"},
    {"airportunder","Drive - I-80 east under I-215",Body::Earth,40.765083350,-111.955744986,2.1,85.173,-4,"Mountain Standard Time"},
    {"sandynorth","Drive - Sandy I-15 north over 9000 South",Body::Earth,40.58417221,-111.89994016,2.1,.210,-4,"Mountain Standard Time"},
    {"sandysouth","Drive - Sandy I-15 south over 9000 South",Body::Earth,40.59169495,-111.90196293,2.1,159.491,-4,"Mountain Standard Time"},
    {"cophangar", "Copernicus - Hangar approach", Body::Moon, 9.742230121, -20.117338978, 2.1, 90, -4, "UTC"},
    {"cophabs", "Copernicus - Habitat approach", Body::Moon, 9.739097222, -20.105694862, 2.1, 270, -4, "UTC"},
    {"copnorth", "Copernicus - North perimeter", Body::Moon, 9.748495920, -20.111450000, 2.1, 180, -4, "UTC"},
    {"copsouth", "Copernicus - South traverse", Body::Moon, 9.730127237, -20.117071298, 2.1, 190, -4, "UTC"},
    {"cophub", "Copernicus - South airlock", Body::Moon, 9.7381738, -20.11145, 2.1, 0, 0, "UTC"},
    {"coprim", "Copernicus - Impact field", Body::Moon, 9.78922419, -20.18807451, 2.1, 90, -6, "UTC"},
    {"coprille", "Copernicus - Rille approach", Body::Moon, 9.76251, -20.11145, 2.1, 0, -5, "UTC"},
    {"jezmesa", "Jezero - Terrace approach", Body::Mars, 19.06196, 79.57246, 2.1, 90, -5, "UTC"},
    {"jezbed", "Jezero - Channel bank", Body::Mars, 19.06196, 79.54280, 2.1, 270, -5, "UTC"},
    {"meridian", "Jezero - Meridian House", Body::Mars, 19.06207937, 79.55991469, 2.1, 90, 0, "UTC"},
    {"jezdrive", "Jezero Base - Dune traverse", Body::Mars, 19.045, 79.56052, 2.1, 160, -5, "UTC"},
    {"jezdelta", "Jezero - Western delta", Body::Mars, 18.44, 77.45, 2.1, 290, -5, "UTC"},
    {"tranquilityground", "Sea of Tranquility - Plains", Body::Moon, .674, 23.473, 2.1, 110, -4, "UTC"},
    {"caloris","Mercury - Caloris Basin",Body::Mercury,32.57,162.7,2.1,15,-6,"UTC"},
    {"prokofiev","Mercury - Prokofiev shadow floor",Body::Mercury,85.15,62.92,2.1,176,-4,"UTC"},
    {"discoveryrupes","Mercury - Discovery Rupes",Body::Mercury,-56.30,-38.02,2.1,284,2,"UTC"},
    {"europaice","Europa - Fracture plain",Body::Europa,-67.9993759429,0.0005879646,2.1,0,0,"UTC"},
    {"enceladusjets","Enceladus - South polar vents",Body::Enceladus,-75.0040909323,-0.1080086823,2.1,0,0,"UTC"},
    {"huygens","Titan - Huygens channel",Body::Titan,-10.5997329625,167.7003169524,2.1,0,0,"UTC"},
    {"titandunes","Titan - Equatorial dunes",Body::Titan,8.0007566061,-75.0001797745,2.1,58,0,"UTC"},
    {"titanshore","Titan - Northern shore",Body::Titan,76.9965285130,-110.0024731070,2.1,0,0,"UTC"},
    {"pele","Io - Pele volcanic field",Body::Io,-18.43,104.72,2.1,30,-5,"UTC"},
    {"venera13","Venus - Venera 13 plains",Body::Venus,-7.5,-56.5,2.1,10,-6,"UTC"},
    {"venera14","Venus - Venera 14 plains",Body::Venus,-13.25,-49.85,2.1,115,-12,"UTC"},
    {"maxwell","Venus - Maxwell Montes",Body::Venus,64.98,.46,640,205,-19,"UTC"},
    {"maat","Venus - Maat Mons",Body::Venus,.5,-165.4,1200,75,-28,"UTC"},
    {"sapas","Venus - Sapas Mons",Body::Venus,8.5,-171.7,850,135,-18,"UTC"},
    {"aphrodite","Venus - Aphrodite Terra",Body::Venus,-5.8,104.8,550,15,-22,"UTC"},
    {"ishtar","Venus - Ishtar Terra",Body::Venus,70.4,27.5,680,250,-22,"UTC"},
    {"ovda","Venus - Ovda Regio",Body::Venus,-6.1,93.4,320,164,-17,"UTC"},
    {"artemis","Venus - Artemis Corona",Body::Venus,-35,135,1250,285,-25,"UTC"},
    {"mead","Venus - Mead crater",Body::Venus,12.5,57.2,1450,50,-25,"UTC"},
    {"maxwellsummit","Venus - Maxwell Summit",Body::Venus,64.497614025,3.409473257,1200,305,-18,"UTC"},
    {"maxwellwest","Venus - Maxwell Western Peak",Body::Venus,64.97314453125,.46142578125,1200,86,-17,"UTC"},
    {"maxwellnorth","Venus - Maxwell Northern Peak",Body::Venus,65.9,2.3,1200,155,-18,"UTC"},
    {"maxwelltrough","Venus - Maxwell trough",Body::Venus,64.96,5.66,650,270,-8,"UTC"},
    {"cleopatrawall","Venus - Cleopatra inner wall",Body::Venus,66.09,7,650,98,-8,"UTC"},
    {"maxwellridge","Venus - Maxwell survey ridge",Body::Venus,65,6,5400,60,-29,"UTC"},
    {"cleopatra","Venus - Cleopatra crater",Body::Venus,65.9,7,5200,150,-30,"UTC"},
    {"artemischasma","Venus - Artemis Chasma survey",Body::Venus,-40,135,4800,95,-26,"UTC"},
    {"alpharegio","Venus - Alpha Regio survey",Body::Venus,-30,11.8,4500,85,-30,"UTC"},
    {"eastovda","Venus - Eastern Ovda survey",Body::Venus,-15.205917,102.799396,5663,94,-30,"UTC"},
    {"venusclouds","Venus - Cloud cruise",Body::Venus,-7.5,-56.5,54638,90,-5,"UTC"},
    {"venusentry","Venus - Atmospheric entry",Body::Venus,-7.5,-56.5,119638,10,-16,"UTC"},
    {"grooves","Ganymede - Grooved terrain",Body::Ganymede,14,-36,2.1,0,-8,"UTC"},
    {"basins","Callisto - Crater plains",Body::Callisto,-23,52,2.1,0,-8,"UTC"},
    {"mimasice","Mimas - Impact highlands",Body::Mimas,9,-31,2.1,0,-8,"UTC"},
    {"tethysice","Tethys - Fractured plains",Body::Tethys,-14,26,2.1,0,-8,"UTC"},
    {"dioneice","Dione - Fault country",Body::Dione,21,44,2.1,0,-8,"UTC"},
    {"rheaice","Rhea - Ice highlands",Body::Rhea,-17,-41,2.1,0,-8,"UTC"},
    {"orbitmercury","Mercury - Orbital view",Body::Mercury,0,0,3781535.0,0,0,"UTC"},
    {"orbitvenus","Venus - Orbital view",Body::Venus,0,0,9380290.0,0,0,"UTC"},
    {"orbitjupiter","Jupiter - Orbital view",Body::Jupiter,0,0,110812600.0,0,0,"UTC"},
    {"orbitio","Io - Orbital view",Body::Io,0,0,2823480.0,0,0,"UTC"},
    {"orbiteuropa","Europa - Orbital view",Body::Europa,0,0,2419240.0,0,0,"UTC"},
    {"orbitganymede","Ganymede - Orbital view",Body::Ganymede,0,0,4082855.0,0,0,"UTC"},
    {"orbitcallisto","Callisto - Orbital view",Body::Callisto,0,0,3735965.0,0,0,"UTC"},
    {"orbitsaturn","Saturn - Orbital view",Body::Saturn,0,0,93415400.0,0,0,"UTC"},
    {"orbitmimas","Mimas - Orbital view",Body::Mimas,0,0,307210.0,0,0,"UTC"},
    {"orbitenceladus","Enceladus - Orbital view",Body::Enceladus,0,0,390755.0,0,0,"UTC"},
    {"orbittethys","Tethys - Orbital view",Body::Tethys,0,0,823205.0,0,0,"UTC"},
    {"orbitdione","Dione - Orbital view",Body::Dione,0,0,870170.0,0,0,"UTC"},
    {"orbitrhea","Rhea - Orbital view",Body::Rhea,0,0,1183890.0,0,0,"UTC"},
    {"orbittitan","Titan - Orbital view",Body::Titan,0,0,3990831.5,0,0,"UTC"},
    {"orbituranus","Uranus - Orbital view",Body::Uranus,0,0,39616450.0,0,0,"UTC"},
    {"orbitneptune","Neptune - Orbital view",Body::Neptune,0,0,38384200.0,0,0,"UTC"},
    {"vidflumina","Titan - Vid Flumina rim",Body::Titan,73.503,117.204,2.1,195,-18,"UTC"},
    {"ligeia","Titan - Ligeia Mare inlet",Body::Titan,74.750,112.750,2.1,240,-12,"UTC"},
    {"zurichfield","Zurich - Airport panorama",Body::Earth,47.4316,8.5718,659,329,-22,"W. Europe Standard Time"},
    {"seestrasse","Drive - Zurich - Seestrasse",Body::Earth,47.3360466,8.5400939,2.1,138.58,-4,"W. Europe Standard Time"},
    {"furkaroad","Drive - Furka Pass",Body::Earth,46.5672597,8.3832458,2.1,244.68,-4,"W. Europe Standard Time"},
    {"tremola","Drive - Old Gotthard Pass",Body::Earth,46.5418316,8.57293465,2.1,331.75,-4,"W. Europe Standard Time"},
    {"zurich","Zurich - Lake to Old Town",Body::Earth,47.35055,8.54650,520,354,-18,"W. Europe Standard Time"},
    {"kloten","Zurich - Kloten final 16",Body::Earth,47.4992,8.5197,155,154.97,-5,"W. Europe Standard Time"},
    {"lucerne","Lucerne - Lake and Pilatus",Body::Earth,47.052,8.331,760,215,-12,"W. Europe Standard Time"},
    {"eiger","Eiger - North face",Body::Earth,46.615,7.981,1386,156,-2,"W. Europe Standard Time"},
    {"lauterbrunnen","Lauterbrunnen - Valley of waterfalls",Body::Earth,46.6105,7.911,520,185,-9,"W. Europe Standard Time"},
    {"aletsch","Aletsch - Glacier descent",Body::Earth,46.501,8.037,1060,137,-19,"W. Europe Standard Time"},
    {"matterhorn","Matterhorn - Northeast face",Body::Earth,45.999,7.704,1306,235,-4,"W. Europe Standard Time"},
    {"furka","Furka Pass - Rhone Glacier",Body::Earth,46.561,8.36,640,301,-17,"W. Europe Standard Time"},
    {"gotthard","Gotthard - Tremola hairpins",Body::Earth,46.532,8.581,640,326,-22,"W. Europe Standard Time"},
    titanLookoutEntry(0),titanLookoutEntry(1),titanLookoutEntry(2),
};
inline constexpr const char* maxwellPeakEntries[]={"maxwellsummit","maxwellwest","maxwellnorth"};
inline bool isMaxwellPeak(const Destination &p){
    if(p.body!=Body::Venus)return false;
    for(auto id:maxwellPeakEntries)if(string_view(p.id)==id)return true;
    return false;
}
inline bool orbitEntry(const Destination &p){return outerWorld(p.body)&&string_view(p.id).starts_with("orbit");}
inline int siteNumber(Body b,double lat){
    const SurfaceSite *best=nullptr;
    for(auto &s:surfaceSites)if(s.body==b&&(!best||abs(s.latitude-lat)<abs(best->latitude-lat)))best=&s;
    return best?best->slot:0;
}
inline double siteLatitude(Body b,int slot){return findSite(b,slot)->latitude;}
inline double siteLongitude(Body b,int slot){return findSite(b,slot)->longitude;}
inline vector<Destination> places(begin(defaultPlaces),end(defaultPlaces));
inline int firstWorldEntry(int body){
    for(int i=0;i<int(places.size());i++)if(int(places[i].body)==body)return i;
    throw runtime_error("Missing world entry");
}
inline int placeIndex(const string &id)
{
    for (int i = 0; i < int(size(places)); i++)
        if (id == places[i].id)
            return i;
    throw runtime_error("Unknown entry " + id + ". Use --help for available entries.");
}

struct Zone
{
    DYNAMIC_TIME_ZONE_INFORMATION info{};
    string name;
};
inline string narrow(const wchar_t *s)
{
    char text[512] = {};
    WideCharToMultiByte(CP_ACP, 0, s, -1, text, sizeof(text), nullptr, nullptr);
    return text;
}
inline vector<Zone> timeZones()
{
    DYNAMIC_TIME_ZONE_INFORMATION current{};
    GetDynamicTimeZoneInformation(&current);
    vector<Zone> zones = {{current, "Local - " + narrow(current.StandardName)}};
    for (DWORD i = 0;; ++i)
    {
        DYNAMIC_TIME_ZONE_INFORMATION z{};
        if (EnumDynamicTimeZoneInformation(i, &z) != ERROR_SUCCESS)
            break;
        zones.push_back({z, narrow(z.TimeZoneKeyName)});
    }
    return zones;
}
#include "src/world/world_entries.h"
struct Launch
{
    // Forest, built environment, and low vegetation. Zero disables a layer.
    array<int, 3> density{2, 2, 2};
    int surfaceDetail=2;
    filesystem::path surfaceProfile;
    int seaState=1, waterDetail=1, runwayDetail=2, effectDetail=2, roadDetail=2;
    bool whitecaps=true;
    int ao = 1, clouds=2, cloudPreset=0;
    int imageryQuality=3;
    SkyWeather weather;
    // One launch only. These values never enter launcher.txt or scenery.txt.
    struct EditorPreview {
        bool active=false,fog=true,clouds=true,ozone=true;
        int orbit=1,tone=1,buildings=0;
        float ev=0;
        double meltOffset=0;
    } editor;
    bool cloudOverride=false,weatherModeExplicit=false,ignoreScenarioWeather=false;
    unsigned weatherExplicit=0;
    void preset(int i){
        cloudPreset=i;
        if(i==0)setCloudLayer({"3000","5000","0.45","1","8","2"});
        if(i==1)setCloudLayer({"2600","3700","0.26","0.9","6","1"});
        if(i==2)setCloudLayer({"2550","5400","0.65","1.2","10","3"});
        if(i==3)setCloudLayer({"2100","3300","1","1.5","5","2"});
        if(i==4)setCloudLayer({"1500","2400","1","2","3","0"});
    }
    void setCloudLayer(const array<string,6>& fields){
        auto number=[&](int i,float lo,float hi){
            size_t n=0;
            float x=stof(fields[i],&n);
            if(n!=fields[i].size() || !(x>=lo && x<=hi))throw runtime_error("Invalid cloud layer parameter");
            return x;
        };
        cloudBase=number(0,0,16000); cloudTop=number(1,cloudBase+100,20000);
        cloudCover=number(2,0,1); cloudDensity=number(3,.05f,5);
        cloudEast=number(4,-150,150); cloudNorth=number(5,-150,150);
    }
    int explicitRegions=0;
    bool lightingExplicit=false;
    void scenarioClouds(){
        if(!scenario.empty() && !ignoreScenarioWeather){
            auto sky=pilot::Element::read(pilot::resolve("scenarios",scenario));
            if(!(weatherExplicit&16384u) && sky.attrs.contains("humidity"))
                weather.humidity=SkyWeather::number(sky.attr("humidity"),0,1);
            int count=0;
            bool haveGround=false,haveDynamic=false;
            if(sky.attr("conditions")=="1"){
                auto &a=weather;
                if(!(weatherExplicit&512u))seaState=SkyWeather::integer(sky.attr("seaState","1"),4);
                if(!(weatherExplicit&1024u))whitecaps=SkyWeather::integer(sky.attr("whitecaps","1"),1)!=0;
                if(!(weatherExplicit&2048u))a.windMode=SkyWeather::integer(sky.attr("windMode","0"),2);
                if(!(weatherExplicit&4096u)){
                    a.windKts=SkyWeather::number(sky.attr("windKts","-1"),-1,200);
                    if(a.windKts<0 && a.windKts!=-1)throw runtime_error("Invalid scenario wind speed");
                    a.windFrom=SkyWeather::number(sky.attr("windFrom","0"),0,360);
                }
                if(!(weatherExplicit&8192u))a.clarity=SkyWeather::integer(sky.attr("clarity","3"),4);
                a.airPreset=SkyWeather::integer(sky.attr("airPreset","0"),5);
                a.visibilityKm=SkyWeather::number(sky.attr("visibilityKm","6"),.1f,250);
                a.ceilingM=SkyWeather::number(sky.attr("ceilingM","0"),0,10000);
                a.depthM=SkyWeather::number(sky.attr("depthM","650"),10,4000);
                a.featherM=SkyWeather::number(sky.attr("featherM","100"),2,2000);
                a.confined=SkyWeather::integer(sky.attr("confined","1"),1)!=0;
                a.validateAir();
                if(!explicitRegions)a.regions={};
            }
            for(auto &e:sky.children){
                if(e.tag=="dynamicWeather"){
                    if(haveDynamic)throw runtime_error("Duplicate dynamicWeather");
                    haveDynamic=true;
                    auto &d=weather.dynamic;
                    auto &w=weather.windProfile;
                    d={};w={};weather.thermal={};
                    bool haveThermal=false;
                    auto scalar=[](const auto &node,const char *key,float &v){
                        if(node.attrs.contains(key))v=SkyWeather::number(node.attr(key),-100000,100000);
                    };
                    if(!editor.active)editor.meltOffset=SkyWeather::number(e.attr("elapsedHours","0"),-1e7,1e7);
                    d.enabled=SkyWeather::integer(e.attr("enabled","1"),1)!=0;
                    d.autoSurface=SkyWeather::integer(e.attr("autoSurface","0"),1)!=0;
                    d.autoFog=SkyWeather::integer(e.attr("autoFog","0"),1)!=0;
                    scalar(e,"temperature",d.temperature);scalar(e,"lapse",d.lapse);
                    scalar(e,"precipitation",d.precipitation);scalar(e,"drying",d.drying);
                    scalar(e,"lon",d.lon);scalar(e,"lat",d.lat);scalar(e,"radius",d.radius);
                    scalar(e,"fade",d.fade);scalar(e,"east",d.east);scalar(e,"north",d.north);
                    scalar(e,"gustKts",w.gustKts);scalar(e,"gustRate",w.gustRate);
                    scalar(e,"variability",w.variability);scalar(e,"vertical",w.vertical);scalar(e,"turbulence",w.turbulence);
                    for(auto &child:e.children){
                        if(child.tag=="temperature"){
                            if(haveThermal)throw runtime_error("Duplicate temperature element");
                            haveThermal=true;
                            auto &m=weather.thermal;
                            m.mode=SkyWeather::integer(child.attr("mode","0"),2);
                            m.inversion=SkyWeather::integer(child.attr("inversion","0"),2);
                            m.daily=SkyWeather::integer(child.attr("daily","1"),1)!=0;
                            m.surfaces=SkyWeather::integer(child.attr("surfaces","1"),1)!=0;
                            m.solar=SkyWeather::integer(child.attr("solar","1"),1)!=0;
                            scalar(child,"adjustment",m.adjustment);
                            scalar(child,"range",m.range);
                            scalar(child,"strength",m.strength);
                            scalar(child,"ceiling",m.ceiling);
                            scalar(child,"anomaly",m.anomaly);
                            scalar(child,"lon",m.lon);
                            scalar(child,"lat",m.lat);
                            scalar(child,"radius",m.radius);
                            scalar(child,"fade",m.fade);
                            scalar(child,"east",m.east);
                            scalar(child,"north",m.north);
                            scalar(child,"start",m.start);
                            scalar(child,"duration",m.duration);
                            m.check();
                        }else if(child.tag=="key"){
                            if(d.count>=int(d.keys.size()))throw runtime_error("Maximum eight weather keys");
                            auto &k=d.keys[d.count++];
                            k.hour=SkyWeather::number(child.attr("hour"),0,720);
                            scalar(child,"temperature",k.temperature);scalar(child,"humidity",k.humidity);
                            scalar(child,"precipitation",k.precipitation);scalar(child,"cover",k.cover);
                            scalar(child,"speed",k.speed);scalar(child,"from",k.from);scalar(child,"visibility",k.visibility);
                        }else if(child.tag=="windLayer"){
                            if(w.count>=int(w.layers.size()))throw runtime_error("Maximum three wind layers");
                            auto &l=w.layers[w.count++];
                            l.height=SkyWeather::number(child.attr("height"),10,20000);
                            scalar(child,"speed",l.speed);scalar(child,"from",l.from);
                        }else throw runtime_error("Expected key, temperature or windLayer in dynamicWeather");
                    }
                    d.check();w.check();
                }
                if(e.tag=="surfaceWeather" && !(weatherExplicit&64u)){
                    if(haveGround)throw runtime_error("Only one surfaceWeather element is supported");
                    haveGround=true;
                    SkyWeather::Ground g;
                    g.mode=SkyWeather::integer(e.attr("mode","1"),2);
                    g.line=SkyWeather::number(e.attr("line","1800"),-1000,10000);
                    g.snow=SkyWeather::number(e.attr("snow","1"),0,1);
                    g.wet=SkyWeather::number(e.attr("wet","0"),0,1);
                    g.cleared=SkyWeather::number(e.attr("cleared","0.65"),0,1);
                    g.radius=SkyWeather::number(e.attr("radius","0"),0,10000);
                    g.lat=SkyWeather::number(e.attr("lat",g.radius?"":"40.7"),-90,90);
                    g.lon=SkyWeather::number(e.attr("lon",g.radius?"":"-111.7"),-180,180);
                    g.fade=SkyWeather::number(e.attr("fade","8"),.1f,10000);
                    g.rise=SkyWeather::number(e.attr("rise","0"),0,3000);
                    g.meltHours=SkyWeather::number(e.attr("meltHours","6"),.1f,168);
                    g.width=SkyWeather::number(e.attr("snowWidth","60"),1,10000);
                    auto &ap=g.airport;
                    ap.enabled=SkyWeather::integer(e.attr("airportOverride","0"),1)!=0;
                    auto readAirport=[](auto &r,const auto &node,const char *fallback){
                        r.id=node.attr("airport",fallback);
                        r.taxiMode=SkyWeather::integer(node.attr("taxiMode","0"),2);
                        for(auto p:{&r.runway,&r.taxi}){
                            string prefix=p==&r.runway?"runway":"taxi";
                            p->wet=SkyWeather::number(node.attr(prefix+"Wet","0"),0,1);
                            p->water=SkyWeather::number(node.attr(prefix+"WaterMm","0"),0,25);
                            p->snow=SkyWeather::number(node.attr(prefix+"Snow","0"),0,1);
                            p->ice=SkyWeather::number(node.attr(prefix+"Ice","0"),0,1);
                            p->treatment=SkyWeather::integer(node.attr(prefix+"Treatment","0"),2);
                        }
                    };
                    readAirport(ap.rule(0),e,"*");
                    for(const auto &child:e.children)if(child.tag=="airportSurface"){
                        if(ap.count>=ap.capacity)throw runtime_error("At most eight airport surface rules");
                        readAirport(ap.rule(ap.count++),child,"");
                    }
                    if(weatherExplicit&256u)g.width=weather.ground.width;
                    if(weatherExplicit&128u){
                        g.rise=weather.ground.rise;
                        g.meltHours=weather.ground.meltHours;
                    }
                    g.check();
                    weather.ground=g;
                }
                if(e.tag=="airRegion" && !explicitRegions){
                    if(count==0)weather.regions={};
                    if(count>=4)throw runtime_error("At most four atmospheric regions");
                    auto &r=weather.regions[count++];
                    r.mode=SkyWeather::placement(e.attr("mode","fixed"));
                    r.lat=SkyWeather::number(e.attr("lat",r.mode==1?"0":""),-90,90);
                    r.lon=SkyWeather::number(e.attr("lon",r.mode==1?"0":""),-180,180);
                    r.radiusKm=SkyWeather::number(e.attr("radius","35"),2,500);
                    r.fadeKm=SkyWeather::number(e.attr("fade","5"),.1f,500);
                    r.visibility=SkyWeather::number(e.attr("visibility","4"),.1f,250);
                    r.ceiling=SkyWeather::number(e.attr("ceiling","0"),0,10000);
                    r.depth=SkyWeather::number(e.attr("depth","650"),10,4000);
                    r.transition=SkyWeather::number(e.attr("transition","100"),2,2000);
                    r.valleys=SkyWeather::integer(e.attr("valleys","1"),1)!=0;
                    r.check();
                }
                if(e.tag=="volumetrics" && !lightingExplicit){
                    weather.lightingQuality=SkyWeather::integer(e.attr("quality","2"),3);
                    weather.terrainShafts=SkyWeather::integer(e.attr("terrain","1"),1)!=0;
                    weather.cloudShafts=SkyWeather::integer(e.attr("clouds","1"),1)!=0;
                    weather.cityGlow=SkyWeather::integer(e.attr("cities","1"),1)!=0;
                    weather.beams=SkyWeather::integer(e.attr("lights","1"),1)!=0;
                }
            }
        }
        if(cloudOverride){
            if(!weatherModeExplicit)weather.mode=1;
            return;
        }
        if(!weather.custom)preset(cloudPreset);
        if(scenario.empty() || ignoreScenarioWeather)return;
        auto root=pilot::Element::read(pilot::resolve("scenarios",scenario));
        bool found=false;
        for(auto& e:root.children)if(e.tag=="cloudLayer"){
            if(found)throw runtime_error("Only one cloud layer is supported");
            setCloudLayer({e.attr("base","3000"),e.attr("top","5000"),e.attr("coverage","0.45"),
                e.attr("density","1"),e.attr("east","8"),e.attr("north","2")});
            if(!weatherModeExplicit)weather.mode=SkyWeather::parseMode(e.attr("mode","local"));
            {
                if(!(weatherExplicit&1u))weather.region=SkyWeather::number(e.attr("radius","150"),1,10000);
                if(!(weatherExplicit&1u))weather.fade=SkyWeather::number(e.attr("transition","200"),1,10000);
                if(!(weatherExplicit&2u))weather.seed=SkyWeather::integer(e.attr("seed","2027"),99999999);
                if(!(weatherExplicit&4u))weather.rate=SkyWeather::number(e.attr("evolution","1"),0,20);
                if(!(weatherExplicit&8u))weather.seasonal=SkyWeather::integer(e.attr("seasonal","1"),1)!=0;
                if(!(weatherExplicit&16u))weather.motion=SkyWeather::integer(e.attr("motion","1"),1)!=0;
                if(!(weatherExplicit&32u))weather.layers=SkyWeather::integer(e.attr("layers","1"),1)!=0;
            }
            found=true;
        }
    }
    float cloudBase=3000,cloudTop=5000,cloudCover=.45f,cloudDensity=1,cloudEast=8,cloudNorth=2;
    bool directional = true, environmentReflections = true;
    int normals = 2; // half-strength steps
    int location = 0, zone = 0, width = 1440, height = 900;
    vector<string> vehicles = fleet::catalog();
    vector<string> scenarios = pilot::scenarios();
    string vehicle, scenario, livery, startupProfile, actor = "Actor1.XML";
    filesystem::path playback;
    void loadDensity(filesystem::path dir=input::profile().parent_path())
    {
        ifstream f(dir / "scenery.txt");
        array<int, 3> saved{};
        for (auto &d : saved)
            if (!(f >> d) || d < 0 || d > 3)
                return;
        density = saved;
        int quality, sky;
        if (f >> quality >> sky && quality >= 0 && quality <= 2 && (sky == 0 || sky == 1))
        {
            ao = quality;
            directional = sky != 0;
            int strength;
            if (f >> strength && strength >= 0 && strength <= 4)
                normals = strength;
            int state, detail;
            if (f >> state >> detail && state>=0 && state<=4 && detail>=0 && detail<=2)
            {
                seaState=state;
                waterDetail=detail;
                int foam;
                if (f >> foam && (foam==0 || foam==1)) whitecaps=foam!=0;
                int runway;
                if(f >> runway && runway>=0 && runway<=2) runwayDetail=runway;
                int fx; if(f>>fx && fx>=0 && fx<=3)effectDetail=fx;
                int road; if(f>>road && road>=0 && road<=2)roadDetail=road;
                int cloud; if(f>>cloud && cloud>=0 && cloud<=3)clouds=cloud;
                int preset; if(f>>preset && preset>=0 && preset<=4)cloudPreset=preset;
                SkyWeather savedWeather;
                array<string,6> fields;
                if(f>>savedWeather.mode>>savedWeather.seed>>savedWeather.region>>savedWeather.fade>>savedWeather.rate>>
                    savedWeather.seasonal>>savedWeather.motion>>savedWeather.layers>>savedWeather.custom>>
                    fields[0]>>fields[1]>>fields[2]>>fields[3]>>fields[4]>>fields[5]){
                    try{
                        savedWeather.validate();
                        setCloudLayer(fields);
                        weather=savedWeather;
                        bool ignore=false; if(f>>ignore)ignoreScenarioWeather=ignore;
                        auto a=weather;
                        if(f>>a.airPreset>>a.visibilityKm>>a.ceilingM>>a.depthM>>a.featherM>>a.confined){
                            a.validateAir();a.readRegions(f);weather=a;
                            string tag;int level;
                            if(f>>tag>>level && tag=="IMAGERY1" && level>=0 && level<=3)imageryQuality=level;
                            if(f>>tag>>level && tag=="SURFACE1" && level>=0 && level<=3)surfaceDetail=level;
                            SkyWeather::Ground g;
                            if(f>>tag && tag=="GROUND1" && f>>g.mode>>g.line>>g.snow>>g.wet>>g.cleared>>g.lat>>g.lon>>g.radius>>g.fade>>g.rise>>g.meltHours){
                                if(f>>tag && tag=="SNOWWIDTH1" && !(f>>g.width))g.width=SkyWeather::Ground{}.width;
                                try{g.check();weather.ground=g;}catch(const exception &e){std::cerr<<e.what()<<std::endl;}
                            }
                        }
                    }catch(const exception&){this->preset(cloudPreset);}
                }
            }
        }
    }
    void saveDensity(filesystem::path dir=input::profile().parent_path()) const
    {
        filesystem::create_directories(dir);
        ofstream out(dir / "scenery.txt");
        for (int d : density)
            out << d << " ";
        out << ao << " " << directional << " " << normals << " " << seaState << " " << waterDetail << " " << whitecaps << " " << runwayDetail << " " << effectDetail << " " << roadDetail << " " << clouds << " " << cloudPreset
            <<" "<<weather.mode<<" "<<weather.seed<<" "<<weather.region<<" "<<weather.fade<<" "<<weather.rate
            <<" "<<weather.seasonal<<" "<<weather.motion<<" "<<weather.layers<<" "<<weather.custom
            <<" "<<cloudBase<<" "<<cloudTop<<" "<<cloudCover<<" "<<cloudDensity<<" "<<cloudEast<<" "<<cloudNorth<<" "<<ignoreScenarioWeather
            <<" "<<weather.airPreset<<" "<<weather.visibilityKm<<" "<<weather.ceilingM<<" "<<weather.depthM<<" "<<weather.featherM<<" "<<weather.confined;
        weather.writeRegions(out);
        out<<" IMAGERY1 "<<imageryQuality<<" SURFACE1 "<<surfaceDetail;
        const auto &g=weather.ground;
        out<<" GROUND1 "<<g.mode<<" "<<g.line<<" "<<g.snow<<" "<<g.wet<<" "<<g.cleared
           <<" "<<g.lat<<" "<<g.lon<<" "<<g.radius<<" "<<g.fade<<" "<<g.rise<<" "<<g.meltHours
           <<" SNOWWIDTH1 "<<g.width;
        out.close();
        if (!out)
            throw runtime_error("Unable to save scenery settings");
    }
    void scenarioClock(const string &stamp){
        if(stamp.empty())return;
        SYSTEMTIME t{};
        int y,m,d,h,n;
        if(stamp.size()!=17 || sscanf_s(stamp.c_str(),"%4d-%2d-%2dT%2d:%2dZ",&y,&m,&d,&h,&n)!=5 ||
           stamp.back()!='Z' || y<1601 || y>9999 || m<1 || m>12 || d<1 || d>31 || h<0 || h>23 || n<0 || n>59)
            throw runtime_error("Expected startUtc YYYY-MM-DDTHH:MMZ");
        t.wYear=WORD(y);t.wMonth=WORD(m);t.wDay=WORD(d);t.wHour=WORD(h);t.wMinute=WORD(n);
        FILETIME check{};
        if(!SystemTimeToFileTime(&t,&check))throw runtime_error("Invalid scenario calendar date");
        zone=zoneIndex("UTC");
        start=t;
    }
    void selectScenario(string name)
    {
        auto root = pilot::Element::read(pilot::resolve("scenarios", name));
        if (root.tag != "scenario")
            throw runtime_error("Expected scenario XML");
        selectLocation(placeIndex(root.attr("entry")));
        scenarioClock(root.attr("startUtc"));
        scenario = name;
    }
    bool iceSurface=false;
    int venusView=0;
    bool venusDay=false;
    string orbitName;
    bool fullscreen = false, vr = false, space = false;
    SYSTEMTIME start{};
    vector<Zone> zones = timeZones();
    Launch()
    {
        selectLocation(0);
    }
    int zoneIndex(const string &wanted) const
    {
        for (int j = 0; j < int(zones.size()); ++j)
            if (!_stricmp(wanted.c_str(), j ? zones[j].name.c_str() : "local"))
                return j;
        throw runtime_error("Unknown Windows time zone " + wanted);
    }
    void selectLocation(int index)
    {
        location = index;
        zone = zoneIndex(places[index].zoneId);
        today();
    }
    void today()
    {
        SYSTEMTIME now{};
        GetSystemTime(&now);
        if (!SystemTimeToTzSpecificLocalTimeEx(&zones.at(zone).info, &now, &start))
            throw runtime_error("Cannot determine local date");
        start.wHour = 12;
        start.wMinute = start.wSecond = start.wMilliseconds = 0;
    }
    SYSTEMTIME utc() const
    {
        SYSTEMTIME result{}, check{};
        auto z = &zones.at(zone).info;
        if (start.wYear < 1601 || start.wYear > 9999 || !TzSpecificLocalTimeToSystemTimeEx(z, &start, &result) ||
            !SystemTimeToTzSpecificLocalTimeEx(z, &result, &check) || check.wYear != start.wYear ||
            check.wMonth != start.wMonth || check.wDay != start.wDay || check.wHour != start.wHour ||
            check.wMinute != start.wMinute || check.wSecond != start.wSecond)
            throw runtime_error("Invalid local date or time. Check the calendar and daylight saving transition.");
        return result;
    }
    double epochHours() const
    {
        auto t = utc();
        auto a = Astronomy_MakeTime(t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        return 24 * (a.ut - Astronomy_MakeTime(2026, 6, 21, 0, 0, 0).ut);
    }
    void validate() const
    {
        if (!vr && !fullscreen && (width < 640 || height < 360 || width > 8192 || height > 8192))
            throw runtime_error("Enter a window size between 640 x 360 and 8192 x 8192.");
        utc();
    }
    void arguments(int argc, char **argv)
    {
        // Resolve the destination and explicit override before interpreting wall time.
        int overrideZone = -1;
        bool explicitEntry=false;string selected;
        for (int i = 1; i < argc; ++i)
        {
            string flag = argv[i];
            if(flag=="--playback"){
                if(++i>=argc || !playback.empty() || !*argv[i])throw runtime_error("Expected one --playback FILE");
                playback=argv[i];
                continue;
            }
            if (flag == "--vehicle" && i+1 < argc)
                selected=argv[i+1];
            if(flag=="--profile" && i+1<argc)startupProfile=argv[i+1];
            if (flag == "--entry" || flag == "--scenario") explicitEntry = true;
            if (flag != "--zone" && flag != "--entry" && flag != "--scenario" && flag != "--actor")
                continue;
            if (++i == argc)
                throw runtime_error("Missing value for " + flag);
            if (flag == "--zone")
                overrideZone = zoneIndex(argv[i]);
            else if (flag == "--scenario")
                selectScenario(argv[i]);
            else if (flag == "--actor")
                actor = argv[i];
            else
                location = placeIndex(argv[i]);
        }
        if(!playback.empty() && scenario.empty() && selected.empty())
            throw runtime_error("--playback requires --scenario or --vehicle");
        if(!explicitEntry&&find(vehicles.begin(),vehicles.end(),selected)!=vehicles.end()&&fleet::startInfo(selected).onGround(startupProfile))
            location = placeIndex("runway");
        zone = overrideZone >= 0 ? overrideZone : zoneIndex(places[location].zoneId);
        today();
        if(!scenario.empty()){
            scenarioClock(pilot::Element::read(pilot::resolve("scenarios",scenario)).attr("startUtc"));
            if(overrideZone>=0 && zone!=overrideZone){
                auto instant=utc();
                zone=overrideZone;
                if(!SystemTimeToTzSpecificLocalTimeEx(&zones.at(zone).info,&instant,&start))
                    throw runtime_error("Invalid scenario time zone conversion");
            }
        }
        for (int i = 1; i < argc; i++)
        {
            string flag = argv[i];
            auto value = [&]() -> string {
                if (++i >= argc)
                    throw runtime_error("Missing value for " + flag);
                return argv[i];
            };
            int a = 0, b = 0, c = 0, n = 0;
            if(flag=="--surface"){iceSurface=true;orbitName=value();continue;}
            if(flag=="--venus-day"){venusDay=true;continue;}
            if(flag=="--venus-view"){
                constexpr string_view modes[]={"natural","neutral","radar","elevation","thermal","uv","clear"};
                auto v=value();
                auto m=find(begin(modes),end(modes),v);
                if(m==end(modes))throw runtime_error("Use --venus-view natural, neutral, radar, elevation, thermal, uv or clear");
                venusView=int(m-begin(modes));
                continue;
            }
            if(flag=="--orbit"){orbitName=value();continue;}
            if(flag=="--space"){space=true;continue;}
            if (flag == "--start")
                continue;
            if (flag == "--zone" || flag == "--entry" || flag == "--actor" || flag == "--scenario" || flag == "--playback")
            {
                value();
                continue;
            }
            if(flag=="--livery"){livery=value();continue;}
            if(flag=="--profile"){startupProfile=value();continue;}
            if (flag=="--whitecaps")
            {
                auto level=value();
                if (level!="0" && level!="1") throw runtime_error("Expected --whitecaps 0 or 1");
                weatherExplicit|=1024u;
                whitecaps=level=="1";
            }
            else if(flag=="--surface-profile"){
                surfaceProfile=value();
                if(!filesystem::is_regular_file(surfaceProfile))
                    throw runtime_error("Missing surface population definition "+surfaceProfile.string());
            }
            else if(flag=="--surface-detail"){
                surfaceDetail=SkyWeather::integer(value(),3);
            }
            else if(flag=="--effects"){
                auto level=value();
                if(level.size()!=1||level[0]<'0'||level[0]>'3')throw runtime_error("Expected --effects 0..3");
                effectDetail=level[0]-'0';
            }
            else if (flag=="--sea-state" || flag=="--water-detail" || flag=="--runway-detail" || flag=="--road-detail")
            {
                auto level=value();
                if (level.size()!=1 || level[0]<'0' || level[0]>(flag=="--sea-state" ? '4' : '2'))
                    throw runtime_error("Expected --sea-state 0..4, --water-detail or --runway-detail/--road-detail 0..2");
                if(flag=="--sea-state")weatherExplicit|=512u;
                (flag=="--sea-state" ? seaState : flag=="--water-detail" ? waterDetail : flag=="--road-detail" ? roadDetail : runwayDetail)=level[0]-'0';
            }
            else if(flag=="--volumetrics"){
                weather.lightingQuality=SkyWeather::integer(value(),3);lightingExplicit=true;
            }
            else if(flag=="--snow-width"){
                weatherExplicit|=256u;
                weather.ground.width=SkyWeather::number(value(),1,10000);
            }
            else if(flag=="--snowmelt"){
                weatherExplicit|=128u;
                weather.ground.rise=SkyWeather::number(value(),0,3000);
                weather.ground.meltHours=SkyWeather::number(value(),.1f,168);
            }
            else if(flag=="--surface-weather"){
                auto &g=weather.ground;
                weatherExplicit|=64u;
                g.mode=SkyWeather::integer(value(),2);
                g.line=SkyWeather::number(value(),-1000,10000);
                g.snow=SkyWeather::number(value(),0,1);
                g.wet=SkyWeather::number(value(),0,1);
                g.cleared=SkyWeather::number(value(),0,1);
                g.lat=SkyWeather::number(value(),-90,90);
                g.lon=SkyWeather::number(value(),-180,180);
                g.radius=SkyWeather::number(value(),0,10000);
                g.fade=SkyWeather::number(value(),.1f,10000);
                g.check();
            }
            else if(flag=="--air-region"){
                if(explicitRegions==0)weather.regions={};
                if(explicitRegions>=4)throw runtime_error("At most four atmospheric regions");
                auto &r=weather.regions[explicitRegions++];
                r.mode=SkyWeather::placement(value());
                r.lat=SkyWeather::number(value(),-90,90);r.lon=SkyWeather::number(value(),-180,180);
                r.radiusKm=SkyWeather::number(value(),2,500);r.fadeKm=SkyWeather::number(value(),.1f,500);
                r.visibility=SkyWeather::number(value(),.1f,250);r.ceiling=SkyWeather::number(value(),0,10000);
                r.depth=SkyWeather::number(value(),10,4000);r.transition=SkyWeather::number(value(),2,2000);
                r.valleys=SkyWeather::integer(value(),1)!=0;r.check();
            }
            else if(flag=="--wind-mode"){
                auto mode=value();
                weatherExplicit|=2048u;
                if(mode=="dynamic")weather.windMode=0;
                else if(mode=="steady")weather.windMode=1;
                else if(mode=="uniform")weather.windMode=2;
                else throw runtime_error("Expected dynamic, steady or uniform for --wind-mode");
            }
            else if(flag=="--wind"){
                weatherExplicit|=4096u;
                weather.windKts=SkyWeather::number(value(),0,200);
                weather.windFrom=SkyWeather::number(value(),0,360);
            }
            else if(flag=="--clarity"){
                auto name=value();
                int level=0;
                for(auto option:{"off","exceptional","clear","standard","hazy"}){
                    if(name==option)break;
                    ++level;
                }
                if(level==5)throw std::runtime_error("Use off, exceptional, clear, standard or hazy for clarity.");
                weatherExplicit|=8192u;
                weather.clarity=level;
            }
            else if(flag=="--humidity"){
                weather.humidity=SkyWeather::number(value(),0,1);
                weatherExplicit|=16384u;
            }
            else if(flag=="--condensation"){
                auto mode=value();
                if(mode=="off")weather.condensation=0;
                else if(mode=="auto")weather.condensation=1;
                else if(mode=="force")weather.condensation=2;
                else throw runtime_error("Expected --condensation off, auto or force");
            }
            else if(flag=="--atmosphere"){
                auto name=value();
                if(name=="standard")weather.presetAir(0);
                else if(name=="inversion")weather.presetAir(1);
                else if(name=="mist")weather.presetAir(2);
                else if(name=="fog")weather.presetAir(3);
                else if(name=="haze")weather.presetAir(4);
                else if(name=="custom"){
                    weather.presetAir(5);
                    weather.visibilityKm=SkyWeather::number(value(),.1f,250);
                    weather.ceilingM=SkyWeather::number(value(),0,10000);
                    weather.depthM=SkyWeather::number(value(),10,4000);
                    weather.featherM=SkyWeather::number(value(),2,2000);
                    weather.confined=SkyWeather::integer(value(),1)!=0;
                    weather.validateAir();
                }else throw runtime_error("Unknown atmosphere preset");
            }
            else if(flag=="--weather"){
                weather.mode=SkyWeather::parseMode(value()); weatherModeExplicit=true;
            }
            else if(flag=="--weather-area" || flag=="--weather-seed" || flag=="--evolution" ||
                    flag=="--seasonal" || flag=="--cloud-motion" || flag=="--cloud-layers"){
                weatherExplicit|=flag=="--weather-area"?1u:flag=="--weather-seed"?2u:flag=="--evolution"?4u:
                    flag=="--seasonal"?8u:flag=="--cloud-motion"?16u:32u;
                if(flag=="--weather-area"){
                    weather.region=SkyWeather::number(value(),1,10000);
                    weather.fade=SkyWeather::number(value(),1,10000);
                }else if(flag=="--weather-seed")weather.seed=SkyWeather::integer(value(),99999999);
                else if(flag=="--evolution")weather.rate=SkyWeather::number(value(),0,20);
                else if(flag=="--seasonal")weather.seasonal=SkyWeather::integer(value(),1)!=0;
                else if(flag=="--cloud-motion")weather.motion=SkyWeather::integer(value(),1)!=0;
                else weather.layers=SkyWeather::integer(value(),1)!=0;
            }
            else if(flag=="--imagery"){
                auto q=value();
                if(q.size()!=1||q[0]<'0'||q[0]>'3')throw runtime_error("Expected --imagery 0..3");
                imageryQuality=q[0]-'0';
            }
            else if(flag=="--clouds"){
                auto q=value();
                if(q.size()!=1||q[0]<'0'||q[0]>'3')throw runtime_error("Expected --clouds 0..3");
                clouds=q[0]-'0';
            }
            else if(flag=="--cloud-layer"){
                setCloudLayer({value(),value(),value(),value(),value(),value()});
                cloudOverride=true;
            }
            else if (flag == "--reflections")
            {
                auto level=value();
                if(level!="0" && level!="1")throw runtime_error("Expected --reflections 0..1");
                environmentReflections=level=="1";
            }
            else if (flag == "--normals")
            {
                auto level = value();
                if (level.size()!=1 || level[0]<'0' || level[0]>'4')
                    throw runtime_error("Expected --normals 0..4");
                normals = level[0]-'0';
            }
            else if (flag == "--ao" || flag == "--directional")
            {
                auto level = value();
                if (level.size() != 1 || level[0] < '0' || level[0] > (flag == "--ao" ? '2' : '1'))
                    throw runtime_error("Expected --ao 0..2 or --directional 0..1");
                if (flag == "--ao")
                    ao = level[0] - '0';
                else
                    directional = level == "1";
            }
            else if (flag == "--density")
            {
                auto level = value();
                if (level.size() != 1 || level[0] < '0' || level[0] > '3')
                    throw runtime_error("Density must be 0 to 3");
                density.fill(level[0] - '0');
            }
            else if (flag == "--vehicle")
            {
                vehicle = value();
                if (find(vehicles.begin(), vehicles.end(), vehicle) == vehicles.end())
                    throw runtime_error("Unknown vehicle folder " + vehicle);
            }
            else if (flag == "--vr")
                vr = true;
            else if (flag == "--fullscreen")
                fullscreen = true;
            else if (flag == "--window")
            {
                string v = value();
                if (sscanf_s(v.c_str(), "%5dx%5d%n", &a, &b, &n) != 2 || n != v.size())
                    throw runtime_error("Expected WIDTHxHEIGHT");
                width = a;
                height = b;
                fullscreen = false;
            }
            else if (flag == "--date")
            {
                string v = value();
                if (sscanf_s(v.c_str(), "%4d-%2d-%2d%n", &a, &b, &c, &n) != 3 || n != v.size())
                    throw runtime_error("Expected YYYY-MM-DD");
                start.wYear = WORD(a);
                start.wMonth = WORD(b);
                start.wDay = WORD(c);
            }
            else if (flag == "--time")
            {
                string v = value();
                if (sscanf_s(v.c_str(), "%2d:%2d%n", &a, &b, &n) != 2 || n != v.size() || a < 0 || a > 23 || b < 0 ||
                    b > 59)
                    throw runtime_error("Expected HH:MM");
                start.wHour = WORD(a);
                start.wMinute = WORD(b);
            }
            else
                throw runtime_error("Unknown option " + flag + ". Use --help.");
        }
        if(!livery.empty()&&vehicle.empty())throw runtime_error("--livery requires --vehicle");
        if(!startupProfile.empty()&&vehicle.empty())throw runtime_error("--profile requires --vehicle");
        if (!scenario.empty())
        {
            for (int j = 1; j < argc; j++)
                if (string(argv[j]) == "--entry" || string(argv[j]) == "--vehicle")
                    throw runtime_error("Scenario defines its own entry point and vehicles");
        }
        validate();
    }
};
