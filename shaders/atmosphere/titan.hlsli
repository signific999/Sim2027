#include "shared.hlsli"
// Effective visible-band model in scene-linear RGB. Tuned optical depths
// describe a broad orange aerosol deck and much thinner high blue haze.
// A diffuse term represents light redistributed by multiple scattering.
static const float titanRadius=2574730.;
static const float titanTop=550000.;
float titanDaylight(){
 // A small night floor for the adapted eye. The broad twilight shoulder
 // represents indirect illumination even after the Sun has set.
 return .012+.15*smoothstep(-.3,.08,sun.y)+.838*smoothstep(-.10,.42,sun.y);
}
float3 titanDiffuse(float3 ray){
 // The lower sky darkens at the horizon. A diffuse solar aureole replaces
 // the hard disc under the aerosol deck. Qualitative visible-band trends
 // from doi:10.3847/1538-3881/aae519, not an absolute radiance calibration.
 float up=saturate(ray.y);
 float mu=saturate(dot(ray,sun.xyz));
 float highSun=smoothstep(-.04,.82,sun.y);
 float3 dome=lerp(float3(.425,.188,.063),float3(.88,.478,.185),up*(1.75-.75*up));
 float3 hue=lerp(float3(1,.70,.53),1.,smoothstep(-.14,.36,sun.y));
 float halo=pow(mu,7)*(.066+.12*highSun)+.19*highSun*pow(mu,96);
 return titanDaylight()*hue*(dome+float3(1,.76,.42)*halo);
}
// Integrate in coordinates relative to closest approach, keeping shell
// crossings stable at interplanetary camera distances. Return background
// unchanged for rays missing the shell or occluded by nearer geometry.
float3 titanColumn(float3 eye,float3 ray,float3 background,float limit,float illumination){
 float mid=-dot(eye,ray);
 float3 foot=cross(ray,cross(eye,ray));
 float d2=dot(foot,foot);
 if(d2>=(titanRadius+titanTop)*(titanRadius+titanTop))return background;
 float halfChord=sqrt(max(0,(titanRadius+titanTop)*(titanRadius+titanTop)-d2));
 float nearT=max(-mid,-halfChord),farT=min(limit-mid,halfChord);
 bool solid=mid>0 && d2<titanRadius*titanRadius;
 if(solid)farT=min(farT,-sqrt(max(0,titanRadius*titanRadius-d2)));
 if(farT<=nearT)return background;
 float2 H=float2(62000,40500);
 float3 blue=float3(.019,.053,.15)/H.x;
 float3 orange=float3(5.8,7.2,9.6)/H.y;
 float2 phase=airPhase(dot(ray,sun.xyz),.62);
 float forward=min(phase.y,6.);
 float3 T=1,L=0;
 // Split at tangency. A ray clearing the ground by one metre must
 // sample the same inbound column as a ray hitting the horizon.
 float turn=clamp(0.,nearT,farT);
 int inbound=nearT<turn?12:0;
 int count=inbound+(farT>turn?10:0);
 [loop]for(int i=0;i<count;i++){
   if(max(T.x,max(T.y,T.z))<.00025)break;
   bool outward=i>=inbound;
   float ds=outward?(farT-turn)/10.:(turn-nearT)/12.;
   float t=outward?turn+(i-inbound+.5)*ds:nearT+(i+.5)*ds;
   float3 sampleP=foot+ray*t;
   float r=length(sampleP),h=max(0,r-titanRadius);
   float mu=dot(sampleP,sun.xyz)/max(1.,r);
   float2 density=exp(-h/H);
   float visible;
   float2 column=airSolarColumn(titanRadius,.00049,h,mu,H,density,visible);
   float3 beam=visible*exp(-blue*column.x-orange*column.y);
   float3 warm=orange*density.y;
   float layer=(h-415000.)/30000.;
   float3 cool=blue*(density.x+.010*exp(-layer*layer));
   float3 extinction=warm+cool;
   float diffuse=smoothstep(-.30,.50,mu);
   float3 glow=float3(.98,.46,.091)*(.55*diffuse+.001);
   float3 scatter=warm*(glow+float3(.87,.50,.17)*(.55+.38*forward)*beam)
                 +cool*beam*float3(.59,.92,1.36)*(.63*phase.x+.40*forward);
   airComposite(extinction,airTransmittance(extinction,ds),scatter,T,L);
 }
 return L*illumination+T*background;
}
// The short-range, near-ground visibility term also attenuates vehicles,
// local terrain and their reflections. Keep cockpit glass and HUD crisp.
float3 titanLocalAirFromHaze(float3 source,float3 ray,float path,float h,float3 haze){
 // Effective RGB extinction in inverse metres. Keep the same wavelength
 // ordering as the orbital column. Ridges retain red contrast longest.
 // A denser boundary layer under a diffuse aerosol deck. Both
 // contributions are integrated along the slant path in metres.
 float endHeight=h+ray.y*path;
 float column=.64*airLocalColumn(path,h,endHeight,12000.)
             +.36*airLocalColumn(path,h,endHeight,900.);
 float3 transmission=airTransmittance(float3(.00027,.00035,.00048),column);
 return lerp(haze,source,transmission);
}
float3 titanLocalAir(float3 source,float3 ray,float path,float h){
 return titanLocalAirFromHaze(source,ray,path,h,titanDiffuse(ray));
}
// Two illustrative methane condensation layers. Local east/up/north vectors
// are projected onto body-fixed axes so terrain paging, stereo and changing
// longitude never re-seed the weather. The field is static in body space.
float3 eyeOffset();
float frost(float2 p);
float3 titanFixed(float3 p,float2 ll){
 float2 s=sin(ll),c=cos(ll);
 float a=p.y*c.x-p.z*s.x;
 return float3(a*c.y-p.x*s.y,a*s.y+p.x*c.y,p.y*s.x+p.z*c.x);
}
float titanWeather(float3 q,float upper){
 // Rotate the two noise domains so undulations in one deck cannot repeat
 // in the other. Radial variation produces depth inside a cloud bank.
 float2 p=lerp(q.xy+q.z*float2(.42,-.73),q.yz+q.x*float2(-.84,.31),upper);
 p*=lerp(float2(.000061,.000081),float2(.000034,.000061),upper);
 float mass=frost(p);
 float lobes=frost(float2(p.y-.62*p.x,p.x+.62*p.y)*2.74+mass);
 float wisp=frost(p*10.6+float2(lobes,mass));
 return .55*mass+.30*lobes+.15*wisp;
}
float3 titanCloudSky(float3 sky,float3 ray,float h,float2 ll){
 // The optically thick haze conceals this weather from orbit.
 [branch]if(h>=88000 || sun.y<-.32)return sky;
 float3 offset=eyeOffset();
 float r=titanRadius+h;
 float b=dot(ray,offset)+ray.y*r;
 float rr=dot(offset,offset)+2*r*offset.y;
 float disc=b*b-((h-36000)*(r+titanRadius+36000)+rr);
 float chord=sqrt(max(0.,disc));
 float nearT=max(0.,-b-chord);
 float farT=min(79000.,-b+chord);
 float ground=b*b-(h*(r+titanRadius)+rr);
 if(b<0 && ground>=0)farT=min(farT,-b-sqrt(ground));
 [branch]if(farT<=nearT)return sky;
 // Radius squared is convex along the ray. If both endpoints lie below
 // cloud base, the whole segment is clear, including the terrain fade.
 float base=(h-2600)*(r+titanRadius+2600)+rr;
 [branch]if(base<0 && base+farT*(farT+2*b)<0)return sky;
 float3 eye=float3(0,r,0)+offset;
 float3 origin=titanFixed(eye,ll),dir=titanFixed(ray,ll);
 float phase=pow(saturate(dot(ray,sun.xyz)),8);
 float3 glow=float3(1,.64,.32)*titanDaylight()*(.76+.16*phase);
 // Under the haze the distant banks are unresolved. Sample the lower
 // deck once at its mid-height and blend to full integration on ascent.
 float3 lowSky=sky;
 [branch]if(h<2350){
    float t=sqrt(b*b+(8700-h)*(r+titanRadius+8700)-rr)-b;
    float cover=smoothstep(.34,.68,titanWeather(origin+dir*t,0.));
    lowSky+=cover*(glow-sky)*.28*(1-smoothstep(13000,53000,t))*smoothstep(-.32,-.18,sun.y);
    if(h<1400)return lowSky;
 }
 float3 lightDir=titanFixed(sun.xyz,ll);
 float ds=(farT-nearT)/16.;
 float3 L=0;
 float T=1;
 // Deterministic midpoint quadrature. No frame or screen-space jitter.
 [loop]for(int j=0;j<16;j++){
    float t=nearT+(j+.5)*ds;
    float z=length(eye+ray*t)-titanRadius;
    float upper=step(15100.,z);
    float level=(z-lerp(8700.,25400.,upper))/lerp(6100.,10500.,upper);
    float profile=saturate(1-level*level);
    if(profile<=0)continue;
    float noise=titanWeather(origin+t*dir,upper);
    // Keep a broken cover. Sample into the sun-facing side of the
    // bank for diffuse self-shadow rather than shading by height alone.
    float fill=smoothstep(.41,.625,noise-.075*level);
    if(fill<=0)continue;
    float bank=titanWeather(origin+t*dir+lightDir*lerp(2200.,4100.,upper),upper);
    float shadow=smoothstep(.4,.66,bank)*saturate(.85-level);
    float tau=ds*profile*fill*lerp(.00029,.00019,upper);
    float alpha=airOpacity(tau);
    float light=(.88+.47*level+.28*(1-fill))*(1-.37*shadow);
    // Diffuse warm undersides, brighter tops and thinner sunlit fringes.
    float veil=airTransmission(t/lerp(18000.,40000.,upper))*(1-smoothstep(59000,79000,t));
    // Dense lower haze masks most cloud contrast from the surface.
    veil*=lerp(.38,1.,smoothstep(0,12000,h));
    float3 source=glow*light*lerp(float3(1,.85,.72),float3(1,1,1),upper);
    L+=T*alpha*veil*(source-sky);
    T*=1-alpha;
 }
 return lerp(lowSky,sky+L*(1-smoothstep(42000,88000,h))*smoothstep(-.32,-.18,sun.y),smoothstep(1400,2350,h));
}
// Only diffuse light reaches the surface. Use a broad, weak reduction
// from the same low deck at the incoming solar direction.
float titanCloudLight(float3 local,float2 ll){
 float3 pointP=float3(0,titanRadius,0)+local+sun.xyz*(8700./max(.31,sun.y));
 float field=titanWeather(titanFixed(pointP,ll),0.);
 return 1-.13*smoothstep(.37,.67,field)*smoothstep(-.12,.32,sun.y);
}
