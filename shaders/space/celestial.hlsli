Texture2D<float4> distantEarth:register(t23);
Texture2D<float4> distantMoon:register(t24);
Texture2D<float4> distantMars:register(t25);
Texture2D<float> nightMap:register(t26);

Texture2D<float> roadLight:register(t27);
float regionalLights(float2 ll,float2 dx,float2 dy,out float mix){
 static const float4 extents[5]={
   float4(-112.24,41.42,.77,-1.46),float4(-158.32,21.75,.70,-.52),
   float4(-156.76,21.07,.84,-.51),float4(-159.84,22.29,.58,-.42),
   float4(-156.14,20.32,1.36,-1.48)};
 mix=0;
 [unroll]for(int i=0;i<5;i++){
   float4 box=extents[i];
   float2 p=(ll-box.xy)/box.zw;
   float2 edge=min(p,1-p);
   [branch]if(all(edge>0)){
     uint w,h;
     roadLight.GetDimensions(w,h);
     if(w<2)return 0;
     mix=smoothstep(.015,.082,min(edge.x,edge.y));
     float2 tile=i==0?float2(.5,1):float2(.5,.25);
     float2 anchor=i==0?0:float2(.5,.25*(i-1));
     float2 scale=tile*float2(360,-180)/box.zw;
     return roadLight.SampleGrad(linearS,anchor+tile*p,dx*scale,dy*scale);
   }
 }
 return 0;
}
float airfieldClearance(float2 ll){
 int site=airportSite(ll);
 if(site==0)return 1;
 MapFrame m=mapFrame(site);
 float2 p=taxiPosition(m,ll,0);
 float result=inTaxiMap(m,p)?1-taxiHeights(m,p).y:1;
 int2 span=int2(strips[int2(1,site)].xy);
 [loop]for(int i=0;i<span.y;i++){
   int j=span.x+i;
   float2 strip=stripPosition(ll,0,j,strips[int2(1,j)]);
   float4 r=strips[int2(2,j)];
   result*=smoothstep(15,120,max(abs(strip.x)-r.y,max(-strip.y,strip.y-r.x)));
 }
 return result;
}
float3 urbanEmission(float value,float solar){
 return float3(1,.54,.21)*value*.72*(1-smoothstep(-.19,-.015,solar));
}
// One global radiance field for distant Earth and the terrain pass.
// Below cloud level break up the unresolved 3 km footprint into fixed
// light clusters. Fade the synthetic detail before it aliases.
// Street lamps share a sparse 40 m grid with the terrain shader. The first
// 512x512 words address 8x8 pages. Zero means no simulated fixture.
Texture2D<uint> streetGrid:register(t54);
uint streetWord(uint j){ return streetGrid.Load(int3(j&1023,j>>10,0)); }
uint extraLamp(uint j){return extraLights.Load(int3(j&1023,j>>10,0));}
uint streetAt(int2 cell){
 if(!regionalRoads){
    int2 local=cell-int2(asint(extraLamp(0)),asint(extraLamp(1)));
    if(all(uint2(local)<4096)){
       uint head=extraLamp(2+(local.y>>3)*512+(local.x>>3));
       if(head){
          uint word=extraLamp(head+(local.y&7)*8+(local.x&7));
          if(word)return word;
       }
    }
 }
 if(any(uint2(cell)>=4096))return 0;
 uint page=streetWord((cell.y>>3)*512+(cell.x>>3));
 return page?streetWord(page+8*(cell.y&7)+(cell.x&7)):0;
}
float2 lampOffset(uint word){return (float2(word&127,(word>>7)&127)+.5)*.3125;}
float2 toRoad(uint word){
 float a=((word>>16)&15)*.3926990817;
 return float2(cos(a),sin(a));
}
float3 lampTint(int2 cell,uint type){
 cell=cell>>3;
 uint h=asuint(cell.x)*73856093u^asuint(cell.y)*19349663u;
 h=(h^(h>>16))*2246822519u;
 float led=step(type>=2?.47:.71,(h&255)/255.);
 return lerp(float3(1,.54,.24),float3(.94,.88,.78),led)*(.76+.24*((h>>8)&255)/255.);
}
float localLampCoverage(float2 uv){
 uint tile=roadTile(uv);
 if(tile && roadWord(tile+262145))return 1;
 float2 edge=min(uv,roadExtent-uv)*roadScale;
 return smoothstep(0,350,min(edge.x,edge.y))*step(1.,float(streetWord(262143)));
}
float3 streetPool(float2 location,float dist){
 float2 cell=location/40.;
 int2 base=int2(floor(cell-.5));
 float3 sum=0;
 [unroll]for(int k=0;k<4;k++){
   int2 id=base+int2(k&1,k>>1);
   uint word=streetAt(id);
   [branch]if(word){
     uint type=(word>>14)&3;
     float2 diff=location-(id*40.+lampOffset(word));
     float2 inward=toRoad(word);
     float across=dot(diff,inward)-(type>=2?4.7:2.7);
     float along=dot(diff,float2(-inward.y,inward.x));
     float r2=dot(diff,diff);
     float beam=exp2(-across*across/(type>=2?34.:17.)-along*along/(type>=2?205.:119.));
     float spill=exp2(-r2*.014);
     sum+=lampTint(id,type)*(beam+.17*spill)*(1-smoothstep(200.,400.,r2))*(type>=2?.072:.041);
   }
 }
 return sum*(1-smoothstep(1600.,3350.,dist));
}

float3 cityLights(float2 uv,float2 dx,float2 dy,float2 ll,float solar,float range,float water,float2 deltaLL){
 if(solar>=-.015 || water>.99)return 0;
 float value=nightMap.SampleGrad(linearS,uv,dx,dy);
 float3 pavement=0;
 float local=0;
 [branch] if(range<5500){
   precise float2 regionUV=(geo.xy-roadOrigin)+deltaLL;
   local=localLampCoverage(regionUV);
   [branch] if(local>0 && range<3350)
     pavement=streetPool(regionUV*roadScale,range)*local*(1-saturate(water))*(1-smoothstep(-.14,-.012,solar));
 }
 if(value<=0)return pavement;
 float3 light=urbanEmission(value,solar)*(1-saturate(water));
 [branch] if(range<180000){
   float footprint=max(length(dx*float2(40000,20000)),length(dy*float2(40000,20000)))*1000;
   float near=1-smoothstep(20000,180000,range);
   float mix;
   float road=regionalLights(ll,dx,dy,mix);
   float3 mapped=light*(.016+road*2.4);
   float detail=1-smoothstep(18.,85.,footprint);
   float2 tile=ll*float2(880,1120);
   int2 id=int2(floor(tile));
   uint h=asuint(id.x)*73856093u^asuint(id.y)*19349663u;
   h=(h^(h>>16))*2246822519u;
   float2 jitter=(float2(h&255,(h>>8)&255)/255.-.5)*.68;
   float2 offset=frac(tile)-.5-jitter;
   float size=.022+min(.15,footprint*.004);
   float q=dot(offset,offset)/(size*size);
   float lamps=(h>>16)/65535.>1-value*.85?1:0;
   float lights=lamps*(exp2(-1.9*q)+.09*exp2(-.15*q))*(.11/size);
   float3 tint=(h&65536)?float3(1,.67,.36):float3(.68,.83,1);
   float3 fine=light*.03+tint*lights*value*(1-smoothstep(-.19,-.015,solar))*(1-saturate(water));
   light=lerp(light,lerp(lerp(light*.26,fine,detail),mapped,mix),near);
   // Preserve real airfield lighting and avoid painted lights underfoot.
   // Individual lamps take over from the blurred regional radiance.
   float mappedFade=smoothstep(720.,4900.,range);
   light*=lerp(smoothstep(100.,1700.,range),lerp(.035,1.,mappedFade),local);
   light+=pavement;
   if(range<60000)light*=lerp(airfieldClearance(ll),1,smoothstep(15000,60000,range));
 }
 return light;
}
// Return a planet in linear light with its silhouette coverage in alpha.
// Express the perpendicular ray miss in body radii for tiny angular sizes.
float4 globe(float3 ray,int id,float pixel,float3 skyColor){
 int base=211+5*id;
 float4 center=lighting[base];
 float along=dot(ray,center.xyz);
 float r=center.w;
 float bound=r*1.5+pixel*2;
 float3 separation=ray-center.xyz;
 [branch] if(along<0 || dot(separation,separation)>bound*bound)return 0;
 float3 miss=(along*ray-center.xyz)/r;
 float edge=length(miss);
 float aa=max(.00001,pixel/r);
 if(edge>1+aa)return 0;
 float3 n=normalize(miss-ray*sqrt(saturate(1-edge*edge)));
 float3 axis=float3(dot(n,lighting[base+1].xyz),dot(n,lighting[base+2].xyz),dot(n,lighting[base+3].xyz));
 float2 uv=float2(atan2(axis.y,axis.x)/(2*pi)+.5,.5-asin(clamp(axis.z,-1.,1.))/pi);
 float solar=dot(n,lighting[base+4].xyz);
 float mu=saturate(solar);
 float limb=1-saturate(-dot(n,ray));
 float lod=log2(max(.00001,aa)*(.5/pi)*lerp(1,3,limb*limb));
 float3 c;
 if(id==0){
   float3 tex=distantEarth.SampleLevel(linearS,uv,lod+11.4).rgb;
   float day=smoothstep(-.12,.16,solar);
   float3 haze=float3(.12,.34,.75)*(.105+.84*pow(limb,3));
   c=tex*(day*(.18+.78*mu))+day*haze;
   c+=urbanEmission(nightMap.SampleLevel(linearS,uv,lod+13),solar)*(.86-.6*limb);
 }else if(id==1){
   float3 tex=distantMoon.SampleLevel(linearS,uv,lod+12).rgb;
   c=tex*float3(.62,.63,.65)*(.003+mu*.95);
 }else{
   float3 tex=distantMars.SampleLevel(linearS,uv,lod+12).rgb;
   float3 warm=tex*float3(1.88,1.1,.64);
   warm/=1+.65*max(0.,warm.r-.52);
   float ice=smoothstep(.85,.98,abs(axis.z))*smoothstep(.25,.7,tex.g);
   c=lerp(warm,tex,ice)*(.025+.95*mu)*smoothstep(-.045,.15,solar);
   c+=float3(.56,.26,.12)*pow(limb,3)*smoothstep(0.,.15,solar);
 }
 float coverage=1-smoothstep(1-.55*aa,1+.55*aa,edge);
 return float4(c+skyColor,coverage*min(1.,3.14/(aa*aa)));
}

#include "giants.hlsli"

// Atlas camera coordinates in equatorial radii. Transform the ray to the
// unit sphere for the intersection, inverse transpose for the normal.
float3 atlasSky(float3 ray){
 float4 view=lighting[212], info=lighting[213];
 float s=sin(view.y),c=cos(view.y);
 float3 pole=float3(0,c,-s), front=float3(0,-s,-c);
 float3 eye=float3(0,0,-view.z);
 float3 lightDir=normalize(float3(sin(info.w),.16,-cos(info.w)));
 float k=1/info.x-1;
 float3 o=eye+k*dot(eye,pole)*pole,d=ray+k*dot(ray,pole)*pole;
 float b=dot(o,d),a=dot(d,d),disc=b*b-a*(dot(o,o)-1);
 float t=(-b-sqrt(max(0,disc)))/a;
 bool hit=disc>0 && t>0;
 float3 p=eye+ray*t;
 float3 n=normalize(p+pole*dot(p,pole)*(1/(info.x*info.x)-1));
 float2 uv=float2(.5+(atan2(p.x,dot(p,front))+view.x)/6.2831853,.5-asin(clamp(dot(p,pole)/info.x,-1,1))/3.14159265);
 float2 dx=ddx(uv),dy=ddy(uv);
 dx.x-=round(dx.x);dy.x-=round(dy.x);
 float3 albedo=distantMoon.SampleGrad(linearS,float2(frac(uv.x),clamp(uv.y,.0002,.9998)),dx,dy).rgb*info.z;
 float mu=dot(n,lightDir),edge=pow(1-saturate(dot(n,-ray)),3);
 float3 color=hit?albedo*(.009+1.35*pow(saturate(mu),.72))+
    info.y*edge*smoothstep(-.1,.35,mu)*float3(.105,.145,.2):0;
 float pixel=max(length(ddx(ray)),length(ddy(ray)));
 if(view.w==14 || view.w==15){
   int planet=int(view.w);
   float width=max(.000001,pixel*max(0.,-b/a));
   float3 miss=o-d*(b/a);
   float m=length(miss);
   float cover=b<0?saturate(.5+(1-m)/width):0;
   if(cover>0)color=cover*giantClouds(planet,albedo,uv,mu,-dot(ray,n),1,max(1e-7,pixel*t),n,pole,ray,lightDir,view.z);
   if(b<0)color+=giantHalo(planet,miss,m,pole,k,lightDir,width)*(1-cover);
 }
 if(view.w==7){
   float l=dot(pole,lightDir),v=dot(pole,ray);
   float shadow=-dot(pole,p)/(abs(l)<1e-5?1e-5:l);
   float u=(length(p+lightDir*shadow)-1.11)/1.21;
   if(shadow>0 && u>0 && u<1)color*=1-.83*distantMars.SampleLevel(linearS,float2(u,.5),1).a;
   float r=-dot(eye,pole)/(abs(v)<1e-5?1e-5:v);
   float3 q=eye+r*ray;
   u=(length(q)-1.11)/1.21;
   float4 ring=distantMars.SampleGrad(linearS,float2(u,.5),float2(ddx(u),0),float2(ddy(u),0));
   if(r>0 && (!hit||r<t) && u>0 && u<1){
     float3 closest=q-lightDir*min(0,dot(q,lightDir));
     float shade=smoothstep(.97,1.01,length(closest));
     color=lerp(color,ring.rgb*(.08+shade*1.85),ring.a);
   }
 }
 return color;
}

// Distances are in parent equatorial radii. Solve in scaled space to keep
// sub-pixel satellites stable even thousands of satellite radii away.
// Keep radiance independent of distance. Approximate pixel coverage
// with an area-scaled footprint for unresolved discs.
float3 vacuumSun(float3 ray,float pixel){
 float r=.00465*lighting[226].w;
 float footprint=max(r,.56*pixel);
 float ratio=r/max(footprint,1e-7);
 float coverage=saturate(.5+(footprint-length(ray-sun.xyz))/max(pixel,1e-7));
 return float3(1,.98,.94)*(12*coverage*ratio*ratio);
}
float3 systemSky(float3 ray){
 float4 meta=lighting[224],axis=lighting[223];
 float3 pole=axis.xyz;
 float pixel=max(length(ddx(ray)),length(ddy(ray)));
 float nearest=1e8,coverage=0;
 float3 haze=0;
 float hazeDepth=1e8;
 int hit=-1;
 float3 n=0,local=0;
 [loop]for(int i=0;i<int(meta.x);++i){
   if(lighting[228].w==44 && i==int(meta.y))continue;
   float4 body=lighting[211+i];
   float k=i==0?1/axis.w-1:0;
   float3 dir=ray+k*pole*dot(pole,ray),center=body.xyz+k*pole*dot(pole,body.xyz);
   float inv=rsqrt(dot(dir,dir));
   dir*=inv;
   float z=dot(center,dir);
   float3 miss=dir*z-center;
   float m=length(miss);
   float alpha=saturate(.5+(body.w-m)/max(1e-9,pixel*z));
   if(i==0 && z>0 && alpha<1){
     hazeDepth=z*inv;
     haze=giantHalo(int(meta.z),miss,m,pole,k,sun.xyz,pixel*z);
   }
   if(z<=0||alpha<=0)continue;
   float depth=sqrt(max(0,(body.w-m)*(body.w+m)));
   float t=(z-depth)*inv;
   if(t<=0||t>=nearest)continue;
   nearest=t;hit=i;coverage=alpha;
   local=normalize(miss-depth*dir);
   n=normalize(local+k*pole*dot(local,pole));
 }
 float3 color=0;
 float3 center0=lighting[211].xyz;
 if(hit<0 && sun.w>=0)color=vacuumSun(ray,pixel);
 if(hit>=0){
   float4 meridian=lighting[218+min(hit,4)];
   if(hit>=5){
     float3 facing=center0-lighting[211+hit].xyz;
     meridian=float4(normalize(facing-pole*dot(facing,pole)),1);
   }
   // The projected camera basis has a reversed Z axis.
   float3 east=cross(meridian.xyz,pole);
   float2 uv=float2(frac(.5+atan2(dot(local,east),dot(local,meridian.xyz))/6.2831853),
                    .5-asin(clamp(dot(local,pole),-1,1))/3.14159265);
   float footprint=pixel*nearest/(6.2831853*lighting[211+hit].w*max(.1,-dot(ray,n)));
   float3 tex;
   if(hit==int(meta.y)){
     uint w,h;distantMoon.GetDimensions(w,h);
     tex=distantMoon.SampleLevel(linearS,uv,log2(max(.01,w*footprint))).rgb;
   }else{
     float width=hit==0?4096:1024;
     float lod=clamp(log2(max(.01,width*footprint)),0,7);
     float2 margin=exp2(ceil(lod))*float2(.5,1)/width;
     float2 base=hit==0?float2(0,0):float2(((hit-1)%4)*1024,2048+((hit-1)/4)*512);
     float2 st=base+clamp(uv,margin,1-margin)*float2(width,width*.5);
     tex=distantEarth.SampleLevel(linearS,st/4096,lod).rgb;
   }
   float3 p=ray*nearest;
   float visibility=1;
   [loop]for(int j=0;j<int(meta.x);++j){
     if(j==hit)continue;
     float4 other=lighting[211+j];
     float3 delta=other.xyz-p;
     float k=j==0?1/axis.w-1:0;
     delta+=k*pole*dot(pole,delta);
     float3 light=normalize(sun.xyz+k*pole*dot(pole,sun.xyz));
     float along=dot(delta,light);
     float penumbra=max(.00001,along*.00465*lighting[226].w);
     if(along>0)visibility*=smoothstep(-penumbra,penumbra,length(delta-along*light)-other.w);
   }
   if(meta.z==7 && abs(dot(pole,sun.xyz))>1e-6){
     float t=dot(center0-p,pole)/dot(pole,sun.xyz);
     float u=(length(p+sun.xyz*t-center0)-1.11)/1.21;
     if(t>0 && u>0 && u<1)visibility*=1-.88*distantMars.SampleLevel(linearS,float2(u,.5),2).a;
   }
   float mu=dot(n,sun.xyz);
   float bounce=0;
   if(hit>0){
     float3 parent=center0-p;
     float r2=dot(parent,parent);
     float a=acos(clamp(dot(-normalize(parent),sun.xyz),-1,1));
     float phase=(sin(a)+(3.141593-a)*cos(a))/3.141593;
     bounce=.48*phase*saturate(dot(n,normalize(parent)))/r2;
   }
   color=tex*meridian.w*(.012+bounce+1.35*visibility*pow(saturate(mu),.72));
   if(hit==0)color=giantClouds(int(meta.z),tex*meridian.w,uv,mu,-dot(ray,n),visibility,pixel*nearest,n,pole,ray,sun.xyz,length(center0));
   if(hit==6 && meta.w<0){
     color=pow(max(tex,.0001),.57)*(.75+.45*saturate(mu));
   }else if(hit==6){
     color*=.04;
   }
   color*=coverage;
 }
 if(hit==0 || hazeDepth<nearest)color+=haze*(hit==0?1-coverage:1);
 // Preserve the dedicated infrared inspection mode. Rays just outside
 // the solid disc still intersect haze, including across the dark limb.
 if(meta.z==7 && meta.w>=0 && !(lighting[228].w==44 && meta.y==6)){
   float metres=titanRadius/lighting[217].w;
   float3 eye=-lighting[217].xyz*metres;
   color=titanColumn(eye,ray,color,hit==6?1e20:nearest*metres,1.);
 }
 if(meta.z==7){
   float v=dot(pole,ray);
   float t=dot(center0,pole)/(abs(v)>1e-7?v:1e-7);
   float3 q=t*ray-center0;
   float u=(length(q)-1.11)/1.21;
   float lod=log2(max(.01,8192*fwidth(u)));
   if(abs(dot(center0,pole))>1e-5 && t>0 && t<nearest && u>0 && u<1){
     float4 ring=distantMars.SampleLevel(linearS,float2(u,.5),lod);
     float3 closest=q-min(0,dot(q,sun.xyz))*sun.xyz;
     float shade=smoothstep(.98,1.01,length(closest+pole*dot(closest,pole)*(1/axis.w-1)));
     color=lerp(color,ring.rgb*(.07+1.85*shade),ring.a);
   }
 }
 return color;
}
