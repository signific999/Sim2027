#include "shared.hlsli"
// Effective visible-band model in scene-linear RGB. Tuned optical depths
// describe a broad orange aerosol deck and much thinner high blue haze.
// A diffuse term represents light redistributed by multiple scattering.
static const float titanRadius=2574730.;
static const float titanTop=550000.;
float3 titanDiffuse(float3 ray){
 float daylight=.018+.982*smoothstep(-.18,.32,sun.y);
 float mu=saturate(dot(ray,sun.xyz));
 return daylight*(lerp(float3(.84,.46,.184),float3(.55,.245,.058),sqrt(saturate(ray.y)))+
     float3(1,.76,.42)*(.23*pow(mu,9)+.62*pow(mu,140)+1.1*pow(mu,2400)));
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
float3 titanLocalAir(float3 source,float3 ray,float path,float h){
 // h is the observer altitude for both foreground meshes and terrain.
 float depth=.00094*airLocalColumn(path,h,h+ray.y*path,12000.);
 return lerp(source,titanDiffuse(ray),airOpacity(depth));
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
 float3 eye=float3(0,r,0)+offset;
 float3 origin=titanFixed(eye,ll),dir=titanFixed(ray,ll);
 float sunlight=smoothstep(-.27,.37,sun.y);
 float phase=pow(saturate(dot(ray,sun.xyz)),8);
 float3 glow=float3(1,.64,.32)*(.006+sunlight*(.63+.17*phase));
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
    float3 source=glow*light*lerp(float3(1,.85,.72),float3(1,1,1),upper);
    L+=T*alpha*veil*(source-sky);
    T*=1-alpha;
 }
 return sky+L*(1-smoothstep(42000,88000,h))*smoothstep(-.32,-.18,sun.y);
}
// Only diffuse light reaches the surface. Use a broad, weak reduction
// from the same low deck at the incoming solar direction.
float titanCloudLight(float3 local,float2 ll){
 float3 pointP=float3(0,titanRadius,0)+local+sun.xyz*(8700./max(.31,sun.y));
 float field=titanWeather(titanFixed(pointP,ll),0.);
 return 1-.13*smoothstep(.37,.67,field)*smoothstep(-.12,.32,sun.y);
}
