// Venus only. lighting[222] = inspection mode, observer density (kg/m3),
// authored terrain datum (m), elapsed seconds. Local coordinates are east/up/north.
static const float venusR=6051800;
static const int vNeutral=1,vRadar=2,vElevation=3,vThermal=4,vUV=5,vClear=6;
#include "venus_survey.hlsli"
int venusMode(){return int(lighting[222].x);}
bool venusClouds(){return (venusMode()==0 || venusMode()==vUV) && lighting[221].x==0;}
bool venusAir(){return (venusMode()==0 || venusMode()==vUV) && lighting[221].y==0;}
float venusAltitude(){return lighting[225].y+lighting[222].z+eyeOffset().y;}
float venusDay(float mu){return .003+.997*smoothstep(-.13,.42,mu);}
float3 venusTint(float h){
 return lerp(float3(1,.49,.155),float3(1,.94,.81),smoothstep(0,62000,h));
}
float3 venusHaze(float3 ray,float h){
 float glow=pow(saturate(dot(ray,sun.xyz)),7);
 float3 source=venusTint(h)*(.59+.24*ray.y+.29*glow);
 return source*venusDay(sun.y);
}
// Beer attenuation along a short slant path. The mean density factor
// integrates an exponential between the observer and the endpoint.
float venusTransmission(float d,float dy){
 // Use the simulation density at the eye. airLocalColumn integrates
 // density relative to the denser endpoint, including descending rays.
 float drop=clamp(-dy,0,82200);
 float column=airLocalColumn(d,drop,max(dy,0),13700.);
 return airTransmission(column*exp(drop/13700.)*lighting[222].y/345000);
}
float3 venusObjectAir(float3 color,float3 p){
 if(!venusAir()&&!venusClouds())return color;
 float d=max(.001,length(p)),h=venusAltitude();
 float deck=smoothstep(46000,49000,h)*(1-smoothstep(66000,71000,h));
 float transmission=(venusAir()?venusTransmission(d,p.y):1)*(venusClouds()?airTransmission(deck*d*.002):1);
 return lerp(venusHaze(p/d,h),color,transmission);
}
float2 venusUV(float3 n,float2 latLon){
 float s=sin(latLon.x),c=cos(latLon.x);
 return float2(.5+(latLon.y+atan2(n.x,n.y*c-n.z*s))/(2*pi),
               .5-asin(clamp(n.y*s+n.z*c,-1,1))/pi);
}
float3 venusInspect(float4 survey,float height,float3 natural){
 int mode=venusMode();
 if(mode==vRadar)return pow(saturate((survey.r-.22)*1.82),2).xxx;
 if(mode==vElevation){
    float k=saturate((height+2300)/11800);
    return lerp(lerp(float3(.016,.033,.23),float3(.06,.51,.41),smoothstep(0,.32,k)),
                lerp(float3(.85,.46,.09),float3(.99,.95,.88),smoothstep(.61,1,k)),smoothstep(.27,.55,k));
 }
 if(mode==vThermal){
    // Illustrative surface-temperature scale, not an IR observation.
    float t=saturate((735-.0077*height-655)/99);
    return lerp(float3(.08,.018,.21),float3(.98,.16,.02),t)+float3(.05,.64,.17)*pow(t,5);
 }
 return natural;
}
// These channels are radar response, rescaled microwave emissivity,
// Fresnel reflectivity and GTDR height. They are not visible RGB.
float3 venusBasalt(float4 m,float height,float slope,float weather){
 float rough=smoothstep(.44,.69,m.r);
 float dust=saturate(.26+.72*weather-.35*rough-1.6*slope);
 float3 rock=lerp(float3(.058,.057,.055),float3(.245,.224,.195),dust);
 float coat=smoothstep(2500,6100,height)*saturate(.48-m.g+1.7*m.b);
 return lerp(rock,float3(.275,.262,.247),coat*.65);
}
float3 venusRegion(float2 uv,float d,inout float radar){
 if(d>=95000)return 0;
 float3 sampleData=regionalMaterial(uv,2048);
 float weight=sampleData.y*(1-smoothstep(26000,95000,d));
 radar=lerp(radar,sampleData.x,weight*(venusMode()==vRadar?1:.65));
 return float3(weight,sampleData.z,sampleData.x);
}
// Return a continuous noise value and its analytic derivatives. This avoids
// screen derivatives at the local mesh / distant surface transition.
float3 venusCorner(float2 cell,float2 p){
 float x=2*frostHash(cell)-1;
 float2 g=float2(2*abs(x)-1,2*x-sign(x));
 g*=rsqrt(max(.5,dot(g,g)));
 float t=max(.5-dot(p,p),0),t2=t*t,v=dot(g,p);
 return t2*t*(float3(v,g)*t-float3(0,8*v*p));
}
float3 venusReliefNoise(float2 p){
 // Triangular lattice avoids rows of aligned flat spots in the gradients.
 float2 c=floor(p+(p.x+p.y)*.366025404);
 float2 f=p-c+(c.x+c.y)*.211324865;
 float2 k=f.x>f.y?float2(1,0):float2(0,1);
 float3 field=venusCorner(c,f)+venusCorner(c+k,f-k+.211324865)+venusCorner(c+1,f-.577350269);
 return field*float3(38,13,13);
}
// Polar material recipes. Radar controls exposure, never displacement.
// Use the pole-centred plane so the pattern stays put during page changes.
float3 venusPolarRock(float2 uv,float d,float3 n,float3 geo){
 float a=(uv.x-.5)*2*pi;
 float2 p=venusR*cos((.5-uv.y)*pi)*float2(sin(a),-cos(a));
 bool fold=geo.y==5;
 float slope=length(n.xz);
 float bright=fold?smoothstep(.54,.79,geo.z):smoothstep(.44,.64,geo.z);
 float exposure=saturate(.06+bright*.68+slope*2.2+(fold?.12:0));
 // Oblique long, buckled strata in the mountains. More isotropic clasts
 // and fine dark infill in low-return portions of the impact basin.
 float2 across=fold?float2(.91,.415):float2(.63,-.777);
 float2 along=float2(-across.y,across.x);
 float2 q=float2(dot(p,across),dot(p,along));
 float warp=frost(q/1950)-.5;
 float2 r=q+float2(490,-230)*warp+float2(96,70)*(frost(q/420)-.5);
 float3 body=venusReliefNoise(r/(fold?float2(510,1960):float2(620,480)));
 float3 ribs=venusReliefNoise((r+body.x*140)/(fold?float2(90,460):float2(150,120)));
 // Break up regular strata with broad patches of cover. Keep roughness
 // correlated with measured slope and local radar even at the finest LOD.
 float outcrop=smoothstep(.18,.94,exposure+warp*.54+body.x*.62);
 float ribFade=1-smoothstep(14500,51000,d);
 float chipFade=1-smoothstep(3200,11200,d);
 float grainFade=1-smoothstep(1050,3400,d);
 float3 chips=0;
 float grain=0;
 [branch]if(d<11200){
    float2 broken=q+float2(26,-13)*(frost(q/88)-.5);
    chips=venusReliefNoise(broken/float2(19,34));
    grain=frost(float2(broken.x+broken.y,broken.y-broken.x)/12)-.5;
 }
 float2 grad=body.yz*float2(.32,fold?.095:.21);
 float ridge=fold?-ribs.x*rsqrt(.003+ribs.x*ribs.x):1;
 grad+=ribs.yz*float2(.34,fold?.13:.26)*ridge*ribFade;
 grad+=chips.yz*float2(.29,.19)*chipFade;
 float relief=dot(grad,float2(.79,-.43));
 float strata=fold?.18-abs(ribs.x):ribs.x;
 float cracks=1-smoothstep(.012,.065,abs(chips.x+.17*ribs.x));
 float scatter=.35*body.x+.44*strata*ribFade+(.24*chips.x-.31*cracks)*chipFade+.48*grain*grainFade;
 float3 dust=fold?float3(1.16,1.00,.77):float3(.86,.77,.63);
 float3 stone=fold?float3(.72,.83,.97):float3(1.08,1.13,1.16);
 float tone=1+.26*warp+.23*(bright-.5);
 return lerp(dust,stone,.55*exposure+.45*outcrop)*clamp(tone+(.24+.83*outcrop)*(relief+scatter),.32,1.84);
}
// Body-fixed bands and grains, filtered independently as range increases.
float venusBackground(float2 uv,float d,float radar,float height,float3 geology){
 if(d>=85000)return 1;
 float a=2*pi*(uv.x-.5),b=pi*(.5-uv.y);
 float3 q=venusR*float3(cos(b)*cos(a),sin(b),cos(b)*sin(a));
 float2 p=q.xy+q.z*float2(.47,-.62);
 float warp=frost(p/560)+.36*frost(p/121);
 p+=float2(110,-78)*warp;
 float bands=frost(p/float2(184,62))-.5;
 // Interpretive fold belts, disrupted ejecta, flow edges and fault bands.
 if(geology.x>0){
    float layer=frost(p/float2(370,53))-.5;
    float pattern=geology.y==1?abs(layer)*1.8-.30:
                  geology.y==2?frost(p/91)-.5:
                  geology.y==3?.22-smoothstep(.015,.10,abs(bands)):
                  frost(p/float2(48,490))-.5;
    bands=lerp(bands,pattern,geology.x*.78);
 }
 float fine=frost(float2(p.x+p.y,p.x-p.y)/43)-.5;
 float grain=frost(p/13)-.5;
 float rough=saturate(2*radar-.55+smoothstep(1800,4700,height)*.4);
 return 1+(.6+.5*rough)*(.39*bands*(1-smoothstep(30000,85000,d))+
        .32*fine*(1-smoothstep(13000,37000,d))+.26*grain*(1-smoothstep(5400,14500,d)));
}
float3 venusPolarBlend(float2 uv,float d,float3 n,float3 geology){
 if(geology.y<=5 || geology.y>=6)return venusPolarRock(uv,d,n,geology);
 return lerp(venusPolarRock(uv,d,n,float3(geology.x,5,geology.z)),
             venusPolarRock(uv,d,n,float3(geology.x,6,geology.z)),geology.y-5);
}
float3 venusTexture(float2 uv,float d,float radar,float height,float3 geology,float3 n){
 float weight=geology.y>=5?geology.x*(1-smoothstep(46000,84000,d)):0;
 [branch]if(weight>=1)return venusPolarBlend(uv,d,n,geology);
 float3 generic=geology;
 if(geology.y>=5)generic.x=0;
 float3 background=venusBackground(uv,d,radar,height,generic).xxx;
 [branch]if(weight>0)return lerp(background,venusPolarBlend(uv,d,n,geology),weight);
 return background;
}
float3 venusMap(float2 uv,float mu,float distanceM){
 [branch]if(venusSurveyEnabled()){
    float h=venusHeight(uv);
    float footprint=max(1,distanceM*.0012);
    float3 n=venusNormal(uv,clamp(footprint,1450,18000));
    if(lighting[221].z>0)return venusDiagnostic(uv,n,h);
    float4 survey=distantMars.SampleLevel(linearS,uv,log2(max(1,footprint/4641)));
    float3 geology=venusRegion(uv,distanceM,survey.r);
    float3 rock=venusBasalt(survey,h,length(n.xz),.47)*venusTexture(uv,distanceM,survey.r,h,geology,n);
    float shade=clamp(1-2.3*n.x+1.25*n.z,.42,1.64);
    if(venusMode()!=vNeutral)rock*=venusTint(h)*venusDay(mu);
    return venusInspect(survey,h,rock*shade);
 }
 float4 m=distantMars.SampleLevel(linearS,uv,0);
 float h=m.a*16320-4096;
 float2 e=float2(1./8192,0);
 float dx=distantMars.SampleLevel(linearS,uv+e,0).a-distantMars.SampleLevel(linearS,uv-e,0).a;
 float dz=distantMars.SampleLevel(linearS,uv+e.yx,0).a-distantMars.SampleLevel(linearS,uv-e.yx,0).a;
 float3 rock=venusBasalt(m,h,length(float2(dx,dz)),.47)*clamp(1+3*dx-2*dz,.52,1.5);
 if(venusMode()!=vNeutral)rock*=venusTint(h)*venusDay(mu);
 return venusInspect(m,h,rock);
}
// Distance to a chipped slab boundary and a constant tone for each slab.
float2 venusSlabs(float2 p){
 float2 cell=floor(p),f=frac(p);
 float first=8,second=8,seed=0;
 [unroll]for(int j=-1;j<=1;++j)[unroll]for(int i=-1;i<=1;++i){
    float2 k=float2(i,j);
    float a=frostHash(cell+k);
    float2 v=k+.16+.68*float2(a,frostHash(cell+k+31.1))-f;
    float d=dot(v,v);
    if(d<first){second=first;first=d;seed=a;}
    else second=min(second,d);
 }
 return float2(sqrt(second)-sqrt(first),seed);
}
float3 venusGround(Vertex i){
 float3 ray=normalize(i.pos);
 float d=length(i.pos);
 float2 p=i.local,st=siteCoord(p),delta=p-lighting[225].xz;
 float2 e=float2(clamp(.005*d,1,56)+(venusSurveyEnabled()?1050*smoothstep(300,6500,d):0),0);
 float3 n=normalize(float3(iceHeight(p-e)-iceHeight(p+e),2*e.x,iceHeight(p-e.yx)-iceHeight(p+e.yx)));
 float height=i.height+lighting[222].z+dot(delta,delta)/(2*venusR);
 float2 uv=venusUV(normalize(float3(delta.x,venusR+height,delta.y)),lighting[ridgeBase+2].yz);
 float4 survey=distantMars.SampleLevel(linearS,uv,0);
 float stain=roadLight.SampleLevel(linearS,(clamp(st,-2047,2047)+2048.5)/4096,0);
 float flow=frost(st*.0031+.63*frost(st*.00073));
 float bend=frost(st*.0027)+.34*frost(st*.013);
 float sheet=frost(st*float2(.0018,.0061)+bend);
 [branch]if(lighting[221].z>0 && venusSurveyEnabled()){
    if(lighting[221].z==7){
        float r=max(abs(delta.x),abs(delta.y));
        float edge=max(abs(p.x),abs(p.y));
        float blend=widePageWeight(p,r);
        float3 coverage=lerp(float3(.04,.52,.32),float3(.04,.2,.64),blend);
        return abs(edge-2048)<max(3,d*.002)?float3(1,.64,.08):coverage;
    }
    return venusDiagnostic(uv,n,height);
 }
 float3 geology=0;
 if(venusSurveyEnabled())geology=venusRegion(uv,d,survey.r);
 float weather=lerp(stain,flow,smoothstep(1150,1830,max(abs(st.x),abs(st.y))));
 float3 rock=venusBasalt(survey,height,length(n.xz),weather);
 rock*=.60+.46*flow+.44*sheet+.46*(frost(st*.039)-.5)*(1-smoothstep(1600,4200,d));
 if(geology.y>=5)rock=lerp(rock,venusBasalt(survey,height,length(n.xz),.47),.85*geology.x*smoothstep(30,220,d));
 [branch]if(venusSurveyEnabled() && d<4500){
    // Thin flow margins, fractured crust and fine rubble are albedo
    // variations only. Fade each octave before it becomes subpixel.
    float2 uvRock=float2(.8*st.x+.6*st.y,.8*st.y-.6*st.x);
    float warp=frost(uvRock*.017);
    float2 field=uvRock+float2(8*warp,4*flow);
    float bands=frost(field*float2(.043,.125));
    float seams=abs(bands-.46-.12*(sheet-.5));
    float footprint=max(.01,d*.0013);
    float width=.025+.045*footprint;
    float ledge=1-smoothstep(.0,width,seams);
    float rough=smoothstep(.40,.69,survey.r);
    float contrast=lerp(.55,1.,rough)*(1-smoothstep(1200,4500,d));
    float blocks=frost(field*.24)-.5;
    float grit=frost(uvRock*.95)-.5;
    rock*=1+contrast*(.36*(bands-.5)-.31*ledge*.025/width+
          .51*blocks*(1-smoothstep(440,1500,d))+.54*grit*(1-smoothstep(120,520,d)));
 }
 [branch]if(d<130){
    float2 q=float2(st.x+.42*st.y,st.y-.42*st.x);
    float2 slab=venusSlabs(q*float2(.98,2.1)+.34*frost(st*1.4)+.063*frost(st*9.1));
    float grain=frost(st*22)-.5;
    float chips=slab.x+.049*grain+.024*(frost(q*41)-.5);
    float joint=1-smoothstep(.004,.084,chips);
    float rim=(1-smoothstep(.016,.065,abs(chips-.093)));
    float exposed=smoothstep(.26,.76,frost(q*.47)+.2*survey.r);
    float details=exposed*(.49*(slab.y-.5)-.56*joint+.19*rim)+.34*(frost(q*3)-.5);
    rock*=1+details*(1-smoothstep(18,105,d))+.49*grain*(1-smoothstep(6,32,d));
    if(i.recess>0){
        float3 face=cross(ddx(i.pos),ddy(i.pos));
        if(dot(face,ray)>0)face=-face;
        n=normalize(.24*i.unit+face/max(length(face),1e-9));
        rock*=weatheredStone(i,n)*(.61+.68*(i.recess-1));
    }else if(d<32)rock*=stoneLight(p,n,false);
 }
 siteGrain(i,rock,n,.72);
 float beam=saturate(dot(n,sun.xyz))*objectVisibility(i.pos+eyeOffset(),n);
 float3 lit=rock*(venusTint(height)*venusDay(sun.y)*(.33+.68*saturate(n.y)+.35*beam)+artificial(i.pos+eyeOffset(),n));
 [branch]if(venusSurveyEnabled()){
    // Resolve fine detail into the same body-fixed basalt and slope field
    // used by the backdrop before the terrain rings fade out.
    float blend=smoothstep(850,4800,d);
    float fade=lerp(smoothstep(200,2100,d),smoothstep(12,120,d),geology.y>=5?geology.x:0);
    float3 detail=lerp(1,venusTexture(uv,d,survey.r,height,geology,n),fade);
    float3 base=venusBasalt(survey,height,length(n.xz),.47);
    float shade=clamp(1-2.3*n.x+1.25*n.z,.42,1.64);
    if(venusMode()==vNeutral)return detail*lerp(rock*(.52+.48*n.y),base*shade,blend);
    lit=detail*lerp(lit,base*shade*venusTint(height)*venusDay(sun.y),blend);
 }else if(venusMode()==vNeutral)return rock*(.52+.48*n.y);
 if(venusMode()!=0 && venusMode()!=vUV)return venusInspect(survey,height,lit);
 return venusAir()?lerp(venusHaze(ray,venusAltitude()),lit,venusTransmission(d,i.pos.y)):lit;
}

// Rotate into a body-fixed frame before advecting cloud structure.
// Two projected noise fields avoid a seam at the date line and polar pinching.
float3 venusFixed(float3 n,float2 latLon,float drift){
 float s=sin(latLon.x),c=cos(latLon.x),a=latLon.y+drift;
 float u=n.y*c-n.z*s;
 return float3(u*cos(a)-n.x*sin(a),u*sin(a)+n.x*cos(a),n.y*s+n.z*c);
}
float venusCloudNoise(float3 pos){
 return .58*frost(pos.xy+pos.z*float2(.41,-.81))+.42*frost(pos.yz+pos.x*float2(-.37,.52));
}
// Intersect the near side of a spherical aerosol deck. Integrate only
// the visible interval. The inner boundary also blocks the opposite limb.
float3 venusSky(float3 ray,float3 lightDir,float2 latLon,float h,float clearance,float3 space){
 int mode=venusMode();
 bool clear=!venusClouds();
 float r=venusR+h,b=ray.y*r;
 float g=max(.01,clearance);
 float groundDisc=b*b-g*(2*r-g);
 bool hit=b<0 && groundDisc>0;
 float3 color=space;
 if(hit && (clear||h<46000)){
    float t=g*(2*r-g)/(-b+sqrt(groundDisc));
    float3 n=normalize(float3(0,r,0)+t*ray);
    // Refine the intersection on the survey shell away from the limb.
    // Use clearance differences to keep near-ground precision.
    [branch]if(venusSurveyEnabled() && h>1000 && -dot(n,ray)>.15){
        [unroll]for(int step=0;step<2;step++){
            float gap=max(.01,h-venusHeight(venusUV(n,latLon)));
            float disc=b*b-gap*(2*r-gap);
            if(disc<=0)break;
            t=gap*(2*r-gap)/(-b+sqrt(disc));
            n=normalize(float3(0,r,0)+t*ray);
        }
    }
    color=venusMap(venusUV(n,latLon),dot(n,lightDir),t);
    if(venusAir())color=lerp(venusHaze(ray,h),color,venusTransmission(t,ray.y*t));
 }
 if(clear)return !hit && venusAir() && h<46000 ? venusHaze(ray,h) : color;
 if(h<46000){
    if(hit)return color;
    if(venusAir())color=venusHaze(ray,h);
    if(h<20000)return color;
 }
 float outer=b*b-(h-72000)*(r+venusR+72000);
 float inner=b*b-(h-46000)*(r+venusR+46000);
 float nearT=max(0,-b-sqrt(max(0,outer)));
 float farT=-b+sqrt(max(0,outer));
 if(h<46000){
    nearT=-b+sqrt(max(0,inner));
 }else if(inner>0 && b<0){
    farT=-b-sqrt(inner);
    // Looking down out of the clouds always reveals dense lower air,
    // including rays that pass just above the solid planet's horizon.
    if(h<72000)color=venusHaze(ray,46000);
 }
 float3 tangentN=airClosest(float3(0,r,0),ray);
 float tangent=length(tangentN)-venusR;
 float mu=dot(tangentN,lightDir)/max(1,length(tangentN));
 // Rays looking out of the cloud tops see just the remaining slant
 // column. A tangent near the observer covers only half a full chord.
 float tangentHalf=airHalfColumn(venusR+70000,0,6600);
 float fraction=b>0 ? .5*airHalfColumn(r,ray.y,6600)/tangentHalf
                    : .5+.5*smoothstep(0,2*tangentHalf,-b);
 float rim=airFalloff(tangent-70000,6600)*smoothstep(-.19,.24,mu)*smoothstep(56000,68000,tangent)*fraction;
 float zenith=smoothstep(0,.54,ray.y);
 float3 limb=lerp(float3(.82,.64,.38),float3(.092,.104,.118),zenith)*rim;
 if(outer<=0 || farT<=nearT)return color+limb;
 float spanM=min(37000,farT-nearT);
 float time=lighting[222].w;
 float3 N=normalize(float3(0,r,0)+nearT*ray);
 float2 uv=venusUV(N,latLon);
 uv.x+=time*100/(2*pi*venusR);
 float lat=abs(uv.y-.5)*2;
 uv.x+=.038*sin(lat*4.1)+.04*smoothstep(.69,.97,lat)*sin(uv.x*6*pi+lat*22);
 float lod=clamp(log2(max(1,nearT/900000)),0,9);
 float atlas=distantMoon.SampleLevel(linearS,uv,lod).r;
 float3 fixedN=venusFixed(N,latLon,time*100/venusR);
 float bands=venusCloudNoise(fixedN*float3(17,17,59)+atlas*1.8);
 float cloud=.60*atlas+.40*bands;
 float sunCos=dot(N,lightDir);
 float day=.001+1.06*pow(saturate((sunCos+.09)/1.09),.71);
 float facing=saturate(-dot(N,ray));
 float3 top=float3(1,.928,.781)*(.67+.48*cloud);
 if(mode==vUV)top=lerp(float3(.115,.069,.23),float3(.96,.91,1),smoothstep(.32,.78,cloud));
 // Distant disc: resolve the column as a single opaque layer.
 float3 remote=day*top*(.82+.18*facing)+.21*limb;
 float grazing=smoothstep(0,23000,spanM);
 remote=lerp(color+limb,remote,grazing);
 float lower=h<46000?smoothstep(20000,46000,h)*exp(-nearT/44000):1;
 [branch]if(nearT>340000)return h<46000?color:remote;
 float trans=1;
 float3 scatter=0;
 const int steps=12;
 float ds=spanM/steps;
 [loop]for(int j=0;j<steps && trans>.008;++j){
    float t=nearT+(j+.5)*ds;
    float3 pos=float3(0,r,0)+t*ray;
    float z=length(pos)-venusR;
    float upper=smoothstep(55000,67000,z);
    // Match westward winds in the mean column at 50, 55, 60 and 70 km.
    float speed=60+9*saturate((z-50000)/5000)+11*saturate((z-55000)/5000)+20*saturate((z-60000)/10000);
    float3 q=venusFixed(pos,latLon,time*speed/venusR);
    float warp=venusCloudNoise(q*.00012);
    float noise=.73*venusCloudNoise(q*.00063+warp*2)+.27*venusCloudNoise(q*.0037+warp);
    float w=z+2800*(warp-.5)+1400*(noise-.5);
    float layer=smoothstep(46000,49500,w)*(1-smoothstep(65000,71200,w));
    float extinction=layer*(.00052+.0034*noise)*(.55+.55*upper+.42*(1-smoothstep(50500,55000,w)));
    float opacity=airOpacity(ds*extinction);
    float3 source=lerp(float3(.63,.445,.23),top,.19+.81*upper);
    source*=day*(.39+.51*warp+.58*noise+.11*ray.y+.16*pow(saturate(dot(ray,lightDir)),6));
    scatter+=trans*opacity*source;
    trans*=1-opacity;
 }
 float3 deck=scatter+trans*(color+limb);
 if(h<46000)return lerp(color,deck,lower);
 return lerp(deck,remote,smoothstep(95000,340000,nearT));
}
float3 venusAtlas(float3 ray){
 float4 view=lighting[212];
 float phase=lighting[213].w;
 float3 lightDir=normalize(float3(sin(phase),cos(phase),.16));
 float h=(view.z-1)*venusR;
 return venusSky(float3(ray.x,-ray.z,ray.y),lightDir,view.yx,h,h,0);
}
