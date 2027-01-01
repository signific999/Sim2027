Texture2DArray<float4> cityTiles:register(t31);
float3 cityRoof(float2 m,float seed,float d,float3 base){
 float2 dx=ddx(m),dy=ddy(m);
 [branch] if(d<900){
   float slice=30+min(17.,floor(seed*18));
   float4 mat=cityTiles.SampleGrad(repeatWater,float3(m*.25,slice),dx*.25,dy*.25);
   float relief=dot(mat.rg*2-1,sun.xz);
   base*=lerp(1.,.62+.5*mat.b+.22*relief,1-smoothstep(400,900,d));
 }
 return base;
}
// Stable integer keys avoid diagonal phase bands and eye-dependent noise.
uint cityMix(uint x){
 x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu;
 return x^(x>>16);
}
// Shared facade materials. Coordinates in metres from the roof line.
// Keep the distant average cheap and fade fine features before undersampling.
void cityFinish(float2 uv,float width,float h,float seed,bool island,float d,float day,float area,float3 view,float2 normal,
                out float3 paint,out float3 glow){
 float tone=frac(seed*23.7);
 bool tall=h>22, shed=h<12 && area>550, home=h<8 && !shed;
 bool balcony=tall && seed<(island?.81:.21);
 bool curtain=tall && !balcony && seed>.54;
 bool brick=!island && !curtain && !shed && tone<.42;
 float3 wall=island?lerp(float3(.42,.56,.53),float3(.87,.78,.62),tone):
                    lerp(float3(.26,.25,.24),float3(.71,.63,.51),tone);
 if(brick)wall=lerp(float3(.19,.078,.051),float3(.46,.22,.125),seed);
 if(shed)wall=lerp(float3(.27,.32,.35),float3(.65,.64,.58),tone);
 float3 glass=lerp(float3(.034,.062,.078),float3(.14,.24,.32),frac(seed*11));
 float coverage=shed?.09:curtain?.78:balcony?.51:home?.20:.36;
 paint=lerp(wall,glass,coverage);
 float occupancy=shed?.08:home?.43:balcony?.34:.19;
 float3 lamp=lerp(float3(1,.52,.22),float3(.72,.82,1),tone*(home?.25:.82));
 glow=lamp*(1-day)*coverage*occupancy*.27;
 float2 dx=ddx(uv),dy=ddy(uv);
 float footprint=max(fwidth(uv.x),fwidth(uv.y));
 float detail=(1-smoothstep(.45,2.2,footprint))*(1-smoothstep(1100,3100,d));
 [branch] if(detail>0){
   float bay=shed?6:curtain?1.65:home?3.7:3.15;
   float floors=max(1.,round(h/(shed?6.:3.35)));
   float2 cell=uv*float2(max(1.,round(width/bay))/max(width,.01),floors/max(h,1.));
   float2 q=frac(cell),gap=abs(q-.5);
   float2 span=shed?float2(.37,.073):curtain?float2(.47,.42):
               balcony?float2(.43,.34):home?float2(.19,.26):float2(.32,.29);
   float2 edge=(span-gap)*float2(bay,h/floors);
   float sd=min(edge.x,edge.y);
   float aa=max(.024,footprint*.55);
   float pane=smoothstep(-aa,aa,sd)*step(uv.y,h)*step(.85,width);
   uint2 index=(uint2)max(0.,floor(cell));
   uint key=asuint(seed)^asuint(width)^(index.y*0x9e3779b9u);
   uint bits=cityMix(key^(index.x*0x85ebca6bu));
   float room=(bits&1023u)/1024.;
   float fine=1-smoothstep(.045,.32,footprint);
   float3 face=wall;
   float3 skyGlass=0;
   [branch] if(d<720){
     float family=brick?0:home?1:shed?3:curtain?4:2;
     float2 scale=family==0?float2(.8,1.1):float2(.23,.28);
     float4 mat=cityTiles.SampleGrad(repeatWater,float3(uv*scale,6*family+floor(seed*5.999)),dx*scale,dy*scale);
     float nearWeight=1-smoothstep(360,720,d);
     float3 N=float3(normal.x,0,normal.y);
     float3 T=float3(-normal.y,0,normal.x);
     float3 bumped=normalize(N+(mat.r-.5)*T+float3(0,.5-mat.g,0));
     face*=1+nearWeight*((mat.b-.76)*.84+.38*dot(bumped-N,sun.xyz));
     float3 ray=reflect(normalize(view),N);
     float fresnel=pow(1-saturate(abs(dot(normalize(view),N))),4);
     float sky=smoothstep(-.12,.28,ray.y);
     skyGlass=nearWeight*(1-.38*mat.a)*((.08+.42*fresnel)*lerp(float3(.24,.21,.18),float3(.47,.69,.97),sky)
               +pow(saturate(dot(ray,sun.xyz)),96)*smoothstep(0,.2,sun.y));
   }
   face*=1-.34*(1-smoothstep(.02,.115+aa,abs(sd)))*fine;
   if(balcony)face*=1-.43*smoothstep(.30,.48,gap.y);
   float3 reflection=glass*(.64+.59*room+.42*(1-q.y));
   reflection+=skyGlass;
   reflection+=float3(.16,.14,.11)*step(.84,room)*step(q.y,.62);
   reflection*=1-.48*fine*(1-smoothstep(.01,.06,gap.x));
   float3 result=lerp(face,reflection,pane);
   if(balcony)result=lerp(result,wall*.84,smoothstep(.66,.71,q.y)*(1-smoothstep(.8,.84,q.y)));
   // Sky occlusion at foundations, under the eave and below each balcony slab.
   float skirt=smoothstep(0.,max(1.3,aa*3),h-uv.y);
   float edgeAO=1-smoothstep(0.,home?.65:.38,uv.y);
   float slab=balcony?1-smoothstep(.0,.29,q.y):0.;
   result*=lerp(.44,1.,skirt)*(1-fine*(.31*edgeAO+.33*slab));
   paint=lerp(paint,result,detail);
   [branch] if(day<1){
     // Neighbouring bays can share a suite. Independent blinds break up runs.
     float suite=(cityMix(key^((index.x/3u)*0x27d4eb2du))&1023u)/1024.;
     float lit=step(suite,occupancy)*step(.19,room)+(1-step(suite,occupancy))*step(.955,room);
     float power=.085+.41*float((bits>>10)&1023u)/1024.;
     float3 tint=lerp(lamp,float3(1,.46,.16),.42*float(bits>>20)/4096.);
     float blind=lerp(.23,1.,smoothstep(.0,.1,q.y-.4*room));
     glow=lerp(glow,tint*(1-day)*power*pane*lit*blind,detail);
   }
 }
}

// Camera-independent lattice in the same binary angular units as terrain.
// Compute writes compact draw lists directly into GPU memory.
// Keep the 24-byte instance stride. The lower 16 bits store UNORM range
// coverage, the upper 16 the cell's snow, wetness and dormancy (6/5/5).
struct Instance {float4 data; uint ground; uint fadeAndSeason;};
uint packFade(float coverage){return uint(round(saturate(coverage)*65535));}
uint packSeason(float3 state){
 uint3 q=uint3(round(saturate(state)*float3(63,31,31)));
 return (q.x<<16)|(q.y<<22)|(q.z<<27);
}
StructuredBuffer<Instance> objectsIn:register(t44);
Texture2D<float4> foliage:register(t45);
Texture2D<float4> evergreens:register(t46);
RWStructuredBuffer<Instance> objectsOut:register(u0);
RWByteAddressBuffer commands:register(u1);

uint mixBits(uint h){
 h^=h>>16; h*=0x7feb352du; h^=h>>15; h*=0x846ca68bu; return h^(h>>16);
}
float rand01(uint seed){return (mixBits(seed)>>8)/16777216.;}
#include "flora.hlsli"
#include "geology.hlsli"
// Four filtered bands of surface variation for close approaches over bare soil.
float soilDetail(float2 meters,float distance){
 float result=0;
 float2 p=meters*.48;
 float strength=.45;
 [unroll]for(int i=0;i<4;i++){
    int2 cell=int2(floor(p));
    float2 f=smoothstep(0,1,frac(p));
    uint k=asuint(cell.x)+asuint(cell.y)*1973u;
    float grain=lerp(lerp(rand01(k),rand01(k+1),f.x),lerp(rand01(k+1973),rand01(k+1974),f.x),f.y);
    result+=(grain-.5)*strength*(1-smoothstep(35,310,distance));
    strength*=.9;distance*=3;p*=3.17;
 }
 return result;
}
void emitObject(uint group,Instance obj){
 uint slot;
 commands.InterlockedAdd(group*16+4,1,slot);
 uint side=(uint)bodies[0].w;
 objectsOut[group*side*side+slot]=obj;
}
#include "surface_population.hlsli"
float3 groundPoint(float2 deltaLL,float h){
 float lat=radians(geo.y),dest=lat+radians(deltaLL.y);
 float2 a=radians(deltaLL);
 float2 hs=gridSin(a*.5);
 float2 sine=gridSin(a);
 float drop=2*(hs.y*hs.y+cos(lat)*cos(dest)*hs.x*hs.x);
 float north=sine.y+2*sin(lat)*cos(dest)*hs.x*hs.x;
 float r=6378137*rsqrt(1-.00669438*sin(dest)*sin(dest));
 float meridian=r*.99330562/(1-.00669438*sin(dest)*sin(dest));
 return float3(sine.x*cos(dest)*(r+h),h-geo.z-(r+h)*drop,north*(meridian+h));
}
float2 buildingHalfSize(float seed){
 return float2(7+seed*10,8+frac(seed*7)*10);
}
[numthreads(8,8,1)]
void csPopulate(uint3 id:SV_DispatchThreadID){
 [branch]if(patch.z>1){populateSurface(id);return;}
 bool distant=id.z==3;
 // Eighth cells add a short ground-cover layer. Only the centre 96²
 // lanes participate and all point, water and pavement tests are shared.
 bool low=id.z==4;
 if(low && any(id.xy>=96))return;
 uint layer=distant?0:low?2:id.z;
 float rate=bodies[0][layer];
 float quality=bodies[6].z;
 uint flora=(uint)bodies[6].w;
 bool enhanced=quality>0 && flora!=0;
 float abundance=quality==0?1.:flora==0?0.:bodies[2].y;
 if(layer==0)rate*=abundance;
 if(rate==0 || (layer==0 && geo.w>2500) || (layer==2 && geo.w>50))return;
 int side=low?96:(int)bodies[0].w;
 float2 stepSize=distant?float2(3,3):layer==0?float2(1,1):layer==1?float2(10,8):float2(.25,.25);
 if(low)stepSize=.125;
 int2 origin=int2(geo.xy*16384);
 int2 cell=int2(floor(origin/stepSize))+int2(id.xy)-side/2;
 // The outer grid keeps one permanent tree per 3x3 fine cells. Both
 // dispatches use precisely the same cell, seed, dimensions and elevation.
 bool persistent=false;
 if(layer==0){
    int2 block=distant?cell:int2(floor(cell/3.));
    // Wrap only the identity, preserving the short camera-relative
    // displacement on either side of the antimeridian.
    int blockKey=plantLongitudeKey(block.x,60*16384);
    uint pick=mixBits(asuint(blockKey)*747796405u ^ asuint(block.y)*2891336453u)%9;
    int2 selected=block*3+int2(pick%3,pick/3);
    if(distant){cell=selected;stepSize=1;}
    persistent=all(cell==selected);
 }
 int keyX=layer==1?cell.x:plantLongitudeKey(cell.x,layer==0?180*16384:low?1440*16384:720*16384);
 uint seed=mixBits(asuint(keyX)*73856093u ^ asuint(cell.y)*19349663u ^ (low?4:layer)*83492791u);
 float chance=rand01(seed);
 if(chance>=rate*(layer==2?max(1.,abundance):1.))return;
 float2 jitter=float2(rand01(seed+1),rand01(seed+2))-.5;
 float2 fraction=float2(cellFraction&65535,cellFraction>>16)/65536.;
 // Subtract the camera anchor exactly in quarter cells, before any
 // floating-point jitter. Keep the two paths separate under fast math.
 int2 quarterCell=low?(cell>>1):cell*int2(stepSize*4);
 precise float2 subCell=stepSize*(.5+jitter*(layer==1?.30:.92)+(low?float2(cell&1):0.));
 precise float2 relative=float2(quarterCell-origin*4)*.25+subCell-fraction;
 precise float2 delta=relative/16384.;
 precise float2 fixedLL=(float2(quarterCell)*.25+subCell)/16384.;
 float2 ll=fixedLL;
 ll.x-=360*floor((ll.x+180)/360);
 float2 apron=abs(ll-float2(-111.979,40.786));
 if(apron.x<.029 && apron.y<.033)return;
 float2 l=localUV(ll);
 bool local=weight(l)>.99;
 float2 packUV=ll-roadOrigin;
 bool extended=roadTile(packUV)!=0;
 bool mapped=regionalRoads&&all(packUV>=0)&&all(packUV<roadExtent);
 if(mapped){
   if(layer==1&&(bigIslandRoads?(all(ll>float2(-156.055,19.53))&&all(ll<float2(-154.96,20.04))):roadOrigin.x< -159 || roadOrigin.x> -158 || (all(ll>float2(-157.974,21.246))&&all(ll<float2(-157.71,21.45)))))return;
   uint2 cellId=uint2(packUV*16384);
   if(mauiRoofs[uint2(cellId.x>>3,cellId.y)]&(128u>>(cellId.x&7)))return;
 }
 if((local||mapped||extended) && roadClearance(ll,low?1.5:layer==1?4:2))return;
 float3 page=islandPage(ll);
 bool hawaii=page.z>0;
 // Keep procedural clutter clear of every installed runway and apron.
 if(airportSite(ll)>0)return;
 if(layer==1 && ll.x> -111.91 && ll.x< -111.87 && ll.y>40.74 && ll.y<40.785)return;
 if(hawaii){
    // Leave the airport flight lines clear.
    [unroll]for(int a=0;a<7;a++){
       float2 halfSize=a==1?float2(.030,.015):float2(.015,.016);
       if(all(abs(ll-airportCenters[a])<halfSize))return;
    }
 }
 // Downtown and residential districts. Avoid lake, mountains and airport.
 float2 downtown=(ll-float2(-111.89,40.763))*float2(84300,111100);
 float core=1-smoothstep(150,1220,length(downtown*float2(1,.74)));
 bool valley=local && ll.y>40.47 && ll.y<40.81 && ll.x>-112.045 && ll.x<-111.81;
 if(hawaii){
    downtown=(ll-float2(-157.855,21.306))*float2(103800,110700);
    core=1-smoothstep(700,3000,length(downtown));
    valley=(ll.y>21.25 && ll.y<21.5 && ll.x>-158.1 && ll.x<-157.68) ||
           (ll.y>20.84 && ll.y<20.92 && ll.x>-156.52 && ll.x<-156.4) ||
           (ll.y>19.64 && ll.y<19.75 && ll.x>-155.15 && ll.x<-155.01) ||
           (ll.y>21.92 && ll.y<22.01 && ll.x>-159.41 && ll.x<-159.32);
 }
 if(layer==1 && !valley)return;
 float2 uv=(ll+float2(180,-90))/float2(360,-180);
 float h;
 if(local)h=saltDEM.SampleLevel(linearS,l,0)*4095.875;
 else{
   float2 offset=ll-patch.xy;
   offset.x-=360*round(offset.x/360);
   float2 d=offset*float2(240,-240)/2048+.5;
   h=lerp(baseDEM.SampleLevel(linearS,uv,0),detail.SampleLevel(linearS,d,0),weight(d))*32767;
   h=lerp(h,saltDEM.SampleLevel(linearS,l,0)*4095.875,weight(l));
 }
 if(hawaii)h=islandHeight(page,h);
 h=regionalHeight(ll,h);
 if(!low && (h<4 || h>3350 || (local && h<1285)))return;
 float2 lakeDelta=ll-patch.xy;
 lakeDelta.x-=360*round(lakeDelta.x/360);
 if(waterColumn(ll,uv,lakeDelta*float2(240,-240)/2048+.5,h).y>0)return;
 precise float2 roadUV=(geo.xy-roadOrigin)+delta+fraction/16384.;
 if((local||mapped||extended) && roadPage(roadUV))h=roadGround(roadUV,h);
 [branch]if(riverGrid.z>0){
   float4 bank=riverSample(ll,0);
   // Keep trunks and ground cover off the last 1.5 m of saturated bank.
   // The signed contour preserves the dry interiors of mapped islands.
   if(bank.w>=.5 && bank.y> -1.5)return;
   h=lerp(h,riverBedHeight(h,bank),bank.w);
 }
 float3 p=groundPoint(delta,h);
 float d=length(p);
 float reach=distant?2300:layer==0?775:layer==1?8050:95;
 if(d>reach || (distant && d<450) || (!distant && persistent && d>=450))return;
 float coverage=1,transition=0;
 uint nextGroup=0;
 float3 color=local?photo.SampleLevel(linearS,l,0).rgb:earth.SampleLevel(linearS,uv,0).rgb;
 if(hawaii)color=islandPaint(page,0);
 float red=color.r,green=color.g,blue=color.b;
 float variation=rand01(seed+3);
 bool jungle=flora==2 || (flora==1 && abs(ll.y)<24 && h<1200);
 uint plantKind=2;
 float3 season=0;
 float height;
 uint kind,group;
 if(layer==1){
    if(h>1530 || red<.089 || green<.07 || blue<.038 || red>blue*2.45 || green>red*1.23)return;
    // Tall clusters in the commercial centre; thin out low buildings first.
    float thinningStart=1800+core*4300;
    if(chance>rate*(1-smoothstep(thinningStart,reach,d)))return;
    // Invert the existing smoothstep survival curve. Each seed retains its
    // original cutoff, with the last 480 m reserved for a gradual dissolve.
    float quantile=.5-sin(asin(clamp(2*chance/rate-1,-1.,1.))/3.);
    float cutoff=lerp(thinningStart,reach,quantile);
    coverage=1-smoothstep(cutoff-480.,cutoff,d);
    float slope=abs(h-saltDEM.SampleLevel(linearS,l+float2(.00018,0),0)*4095.875)
               +abs(h-saltDEM.SampleLevel(linearS,l+float2(0,.00022),0)*4095.875);
    if(hawaii)slope=length(islandSlope(page))*.0002;
    if(slope>4)return;
    float tower=pow(variation,7);
    height=5+variation*6+core*(9+tower*120);
    if(core<.15 && rand01(seed+6)>.9)height+=10;
    // Only surviving building candidates need edge checks. Probe at most
    // nine metres apart, using the same packed seed as the vertex shader.
    if(local || mapped){
       float2 halfMeters=buildingHalfSize((seed&255)/255.);
       if(!streetBoxClear(roadUV,halfMeters+1.6))return;
       float2 halfLL=halfMeters/roadScale;
       [loop]for(int i=0;i<4;i++){
          float t=i*.5-1;
          if(roadClearance(ll+halfLL*float2(t,-1),4) ||
             roadClearance(ll+halfLL*float2(1,t),4) ||
             roadClearance(ll+halfLL*float2(-t,1),4) ||
             roadClearance(ll+halfLL*float2(-1,-t),4))return;
       }
    }
    kind=4;group=2;
 }else if(layer==0){
    if(green<.006 || green<red*1.18 || green<blue*1.35 || green>.36 || h>3130)return;
    if(!local && (abs(ll.y)>62 || blue>red*1.25))return;
    float forest=local?smoothstep(1550,1850,h):.8;
    if(chance>rate*lerp(.29,1.,forest))return;
    // Finish fading before the grid boundary, including at higher latitudes.
    float edge=min(1.,cos(radians(ll.y))/.76);
    float last=(persistent?2290:770)*edge;
    coverage=1-smoothstep(last*(.48+.14*rand01(seed+8)),last,d);
    if(coverage<.01)return;
    kind=forest>.5 && variation>.10?0:1;
    if(hawaii){
       // Vary stands over roughly 100-300 m. Both grids use the same
       // world cell, so a tree keeps its species across the LOD boundary.
       float2 patchPos=float2(cell%4096)*(6.2831853/4096.);
       float stand=sin(dot(patchPos,float2(97,43)))*sin(dot(patchPos,float2(-53,121)));
       float evergreenShare=lerp(.14,.76,smoothstep(120.,1450.,h))+.12*stand;
       kind=variation<evergreenShare?0:1;
    }
    if(enhanced && (jungle || flora==3))kind=1;
    height=lerp(6.,kind==0?22.:14.,rand01(seed+4));
    if(enhanced)height*=bodies[2].z;
    group=distant?1:0;
    // Ordinary trees keep the same atlas image all the way to the
    // observer. Only the explicitly selected alien fans have a separate
    // close silhouette. They still share the original reflection proxy.
    if(enhanced && flora==3 && !distant){
       float range=(quality<2?25.:quality<3?45.:75.)*(.86+.14*rand01(seed+9))*bodies[2].w;
       float treeDistance=length(p+float3(0,clamp(-p.y,0,height),0));
       if(treeDistance<range){
          plantKind=7;
          transition=smoothstep(.84*range,range,treeDistance);
          group=11;
       }
    }
 }else{
    bool understory=local && (h>1550 || (enhanced && !valley)) && h<3100 && green>red*1.18 && green>blue*1.35;
    if(enhanced && (jungle || flora==3 || !local))
       understory=green>=.006 && green<.36 && green>red*1.18 && green>blue*1.35 && h<3100;
    if(low){
       float limit=min(13.,quality*6.)*bodies[2].w;
       if(!enhanced || d>=limit || ((local||mapped||extended)&&!visualStreetClear(roadUV,1.5)))return;
       bool dry=!understory && !valley;
       if(!understory && !dry)return;
       // Ambiguous terrain gets occasional stones instead of guessed greenery.
       // Keep bright ice and snow clear of exposed debris.
       bool barren=dry && !(h<3100 && abs(ll.y)<60 && red>blue*1.09 && green>.025 &&
                            green<.54 && red<green*1.65);
       if(barren && (variation>=.32 || min(red,min(green,blue))>.48))return;
       float stand=smoothstep(.22,.72,plantNoise(float2(cell&8191)*.125));
       if(chance>=rate*abundance*(dry?.38+.60*stand:.23+.74*stand))return;
       season=saturate(seasonalSurface(ll,h).xyz);
       float fade=(1-smoothstep(limit*.58,limit,d))*(1-smoothstep(.04,.53,season.x));
       if(fade<.01)return;
       Instance clump;
       // The 13 m cap limits this layer to <1,100 entries at 65 degrees.
       uint units=uint(clamp((7+16*rand01(seed+7))*(jungle?1.42:1.)*bodies[2].z,4.,45.));
       bool pebble=barren || (dry && variation<.34);
       if(dry){
          season.z=max(season.z,.54+.38*rand01(seed+9));
          if(pebble)units=2+uint(5*rand01(seed+11));
       }
       uint species=pebble?3:dry?6:1;
       clump.data=float4(p,float((species<<21)|(units<<8)|(seed&255)));
       // Dry clumps carry a soil reference for straw colour and stone fill.
       uint3 soil=uint3(sqrt(saturate(color))*255);
       clump.ground=dry && !pebble?(soil.x|(soil.y<<8)|(soil.z<<16)):0;
       clump.fadeAndSeason=packSeason(season)|packFade(fade);
       emitObject(pebble?8:7,clump);
       return;
    }
    if(!understory && (red<green*1.12 || red<blue*1.55 || green<.035 || red>.91 || (valley && h<1500)))return;
    if(understory && variation>=.16)rate*=abundance;
    // Correlated stands a few metres across. The binary cell period
    // tiles the longitude seam and avoids coordinate drift between eyes.
    // Keep sparse clearings and fallen timber independent of fern density.
    float occupancy=.43,patchGrowth=1.;
    if(understory && enhanced){
       occupancy=jungle?.78:.43;
       if(variation>=.214){
          float2 q=float2(cell&4095)*.25;
          float patchiness=smoothstep(.29,.74,plantNoise(q));
          occupancy=lerp(jungle?.53:.41,1.,patchiness);
          patchGrowth=lerp(.81,1.14,patchiness);
       }
    }
    coverage=(1-smoothstep(34,reach,d))*(1-smoothstep(10,50,geo.w));
    if(coverage<.01)return;
    if(chance>=rate*occupancy){
       // Reuse only vacant understory cells. Litter and living clumps
       // together cannot exceed one Sage entry per cell. Ground-hugging
       // debris has no brush-sized shadow proxy and disappears under snow.
       float limit=quality*6.*bodies[2].w;
       if(!understory || !enhanced || flora==3 || d>=limit || variation<.214 ||
          chance>=rate*(occupancy+.34) || ((local||mapped||extended) && !visualStreetClear(roadUV,2.)))return;
       season=saturate(seasonalSurface(ll,h).xyz);
       float fade=coverage*(1-smoothstep(.6*limit,limit,d))*(1-smoothstep(0,.24,season.x));
       if(fade<.01)return;
       float lat=radians(ll.y);
       float3 n=earthNormal(ll,uv,l,float3(0,cos(lat),sin(lat)),page);
       if(n.y<.72)return;
       uint2 slope=uint2(round((.5-.5*n.xz/n.y)*4095));
       Instance litter;
       uint units=uint(clamp((5+6*rand01(seed+17))*(jungle?1.5:1.)*bodies[2].z,3.,19.));
       litter.data=float4(p,float((units<<8)|(seed&255)));
       litter.ground=slope.x|(slope.y<<12);
       litter.fadeAndSeason=packSeason(season)|packFade(fade);
       emitObject(7,litter);
       return;
    }
    kind=variation<.16?3:2;
    height=kind==2?.16+rand01(seed+5)*.40:.09+rand01(seed+5)*.33;
    if(understory)height*=enhanced && kind==2?(jungle?2.45:2.15)*patchGrowth*bodies[2].z:.67;
    group=kind==3?8:3;
    // Shorter plants disappear first. Cull buried debris before emitting
    // any geometry, including its shadow proxy. This is visual depth only.
    season=saturate(seasonalSurface(ll,h).xyz);
    float burial=.38*season.x*season.x;
    float nearLimit=understory && enhanced?quality*16.*bodies[2].w:24.;
    if(understory && enhanced && variation>=.16 && variation<.214){
       // Disjoint from stones. Use the solid debris silhouette for its
       // own shadow. Do not emit an additional legacy brush depth proxy.
       float limit=(24.+quality*12.)*bodies[2].w;
       if(d>=limit || ((local||mapped||extended) && !visualStreetClear(roadUV,2.)))return;
       Instance timber;
       uint mm=uint((82.+470.*pow(rand01(seed+11),2))*bodies[2].z);
       if(burial>=mm*.001)return;
       p.y-=burial;
       timber.data=float4(p,float(6u*2097152u+(mm<<8)+(seed&255)));
       timber.ground=7;
       timber.fadeAndSeason=packSeason(season)|packFade(coverage*(1-smoothstep(.64*limit,limit,d)));
       emitObject(14,timber);
       return;
    }else if(kind==2 && d<nearLimit){
       group=7;nextGroup=3;transition=smoothstep(nearLimit*(understory && enhanced?.78:.5),nearLimit,d);
       if(understory && enhanced)plantKind=flora==3?7:jungle?5:1;
    }
    if(burial>=height)return;
    p.y-=burial;
 }
 if(layer!=1 && (local||mapped||extended) && !visualStreetClear(roadUV,2.))return;
 if(layer==0)season=saturate(seasonalSurface(ll,h).xyz);
 // Integer-packed payload kept below 2^24, so all bits survive float transport.
 Instance item;
 item.data=float4(p,float(kind*2097152u+((uint)(height*50)<<8)+(seed&255)));
 // Keep the same terrain reference for every LOD. Approximate the local
 // slope so shaded hillsides do not acquire sunlit crowns in the distance.
 float3 ground=color;
 if(layer!=1){
    if(green>red*1.18 && green>blue*1.35)ground=dormantGrass(ground,season.z);
    ground=lerp(ground*(1-.27*season.y),snowTint,season.x);
 }
 if(local && layer!=1){
    float east=saltDEM.SampleLevel(linearS,l+float2(1./12288,0),0)*4095.875-h;
    float south=saltDEM.SampleLevel(linearS,l+float2(0,1./10240),0)*4095.875-h;
    float ndl=saturate(dot(sun.xyz,normalize(float3(-east/8.6,1,south/10.3))));
    ground*=.012+smoothstep(-.12,.16,sun.y)*(.18+.8*ndl);
 }else ground*=.012+.7*smoothstep(-.12,.16,sun.y);
 uint3 rgb=uint3(255*sqrt(saturate(ground))+.5);
 item.ground=rgb.x|(rgb.y<<8)|(rgb.z<<16);
 uint state=packSeason(season);
 if(sun.y>0 && group!=11 && !(group==7 && enhanced && plantKind!=2) && d<(layer==1?580:layer==0?210:55)){
    float castFade=coverage;
    if(layer==0)castFade*=1-smoothstep(165,210,d);
    if(layer==2)castFade*=1-smoothstep(35,55,d);
    item.fadeAndSeason=state|packFade(castFade);
    emitObject(4+layer,item);
 }
 item.fadeAndSeason=state|packFade(coverage);
 // One entry per near-grid cell, independent of the main camera frustum.
 if(bodies[1].x>0 && !distant && layer<2 && d<(layer==0?650:2300))emitObject(9+layer,item);
 float3 v=p+float3(0,height*.5,0);
 float z=dot(v,forwardAxis.xyz);
 float margin=height+4+(layer==1?36:0);
 float2 xy=float2(dot(v,rightAxis.xyz),dot(v,upAxis.xyz));
 // Guard band covers the second eye; depth testing handles terrain occlusion.
 // Detailed trees serve as their own shadow casters, including the ones
 // behind the observer. Emit once and share between sun and both eyes.
 if(group==11 || (group==7 && enhanced && plantKind!=2) || (z+margin>0 && all(abs(xy)<max(abs(frustum.xz),abs(frustum.yw))*max(z,0)+margin*2+abs(z)*.12)))
 {
    if(transition>0){
       // Pack the shared transition once. Keep altitude fade independent.
       item.ground|=max(1u,uint(round(transition*127)))<<24;
       emitObject(nextGroup,item);
       item.ground|=0x80000000;
    }
    // Reflection, shadow and far proxies retain the legacy atlas kinds.
    if(group==11 || group==7)
       item.data.w=float((uint(item.data.w)&2097151u)|(plantKind<<21));
    emitObject(group,item);
 }
}

struct ClutterV{
 float4 clip:SV_Position;
 float3 pos:POSITION;
 float2 uv:TEXCOORD;
 float photoW:TEXCOORD3; // Photographic divisor, or relative depth below the leader for boughs.
 nointerpolation float3 normal:NORMAL;
 nointerpolation uint kind:TYPE;
 nointerpolation float seed:SEED;
 nointerpolation float4 groundFade:TEXCOORD1;
 nointerpolation uint handoff:TEXCOORD2;
 nointerpolation float4 season:TEXCOORD4;
};
ClutterV vsClutter(uint vertex:SV_VertexID,uint instance:SV_InstanceID){
 uint group=asuint(bodies[6].x);
 Instance object=objectsIn[group*asuint(bodies[6].y)+instance];
 float4 data=object.data;
 uint bits=(uint)data.w;
 uint kind=bits>>21;
 float height=((bits>>8)&8191)*.02;
 float seed=(bits&255)/255.;
 uint k=vertex%6,face=vertex/6;
 float u=k==1||k==4||k==5?1:-1,v=k==2||k==3||k==5?1:-1;
 float3 p=data.xyz;
 ClutterV o;
 o.kind=kind;o.seed=seed;o.photoW=1;
 float3 ground=float3(object.ground&255,(object.ground>>8)&255,(object.ground>>16)&255)/255.;
 uint state=object.fadeAndSeason;
 o.groundFade=float4(ground*ground,(state&65535)/65535.);
 o.season.xyz=float3((state>>16)&63,(state>>22)&31,state>>27)/float3(63,31,31);
 // Distinguish autumn from spring at equal levels of dormancy. The
 // tropical band has no dormancy, even for cells crossing the equator.
 o.season.w=saturate(lighting[seasonBase+2].w*sign(geo.y));
 o.handoff=object.ground>>24;
 o.uv=float2(u,-v)*.5+.5;
 if(group>=12){
    o.groundFade.x=float(object.ground);
    geologyVertex(vertex,group,seed,height*.05,object.ground,p,o.normal,o.uv);
 }else if(kind==4){
    bool crown=face>=5;
    face%=5;
    bool tower=height>24;
    float2 halfSize=buildingHalfSize(seed);
    float top=height,base=-3;
    if(crown){
       base=height-.12;
       top=height+(tower?height*.14:1.05);
       halfSize*=tower?.74:.27;
       if(!tower)p.xz+=float2(2,-2);
    }
    float3 n=face==0?float3(1,0,0):face==1?float3(-1,0,0):
             face==2?float3(0,0,1):face==3?float3(0,0,-1):float3(0,1,0);
    float2 side=float2(n.z,-n.x);
    float2 offset=face==4?float2(u,v):n.xz+side*u;
    p.xz+=offset*halfSize;
    p.y+=face==4?top:(v>0?top:base);
    o.groundFade.xy=float2(top,2*dot(abs(side),halfSize));
    o.normal=n;
    if(crown && !tower)o.kind=5;
    o.uv=face==4?offset*halfSize:float2(u*dot(abs(side),halfSize),p.y-data.y);
 }else if(kind==3){
    // A coarse depth proxy, then two irregular rings and a sloping cap.
    if(group==6){
    uint side=vertex/3;
    float angle=(side+(vertex%3==1?1:0))*1.04719755+seed*6.28;
    float3 edge=float3(cos(angle),0,sin(angle));
    p+=height*(vertex%3==2?float3(.18,.83,.12):edge*1.24-float3(0,.22,0));
    o.normal=normalize(edge+float3(0,1,0));
    }else{
       bool cap=vertex>=36;
       uint section=cap?(vertex-36)/3:face;
       uint index=(section+(cap?(vertex%3==1):(u>0)))%6;
       float a=index*1.04719755+seed*6.28;
       float3 dir=float3(cos(a),0,sin(a));
       float r=1+.26*frac(sin(a*17)*137.);
       float3 base=dir*r-float3(0,.48,0);
       float3 rim=dir*r*.72+float3(.11,.5+.16*sin(a*2),.04);
       p+=height*(cap && vertex%3==2?float3(-.09,.78,.02):cap||v>0?rim:base);
       o.normal=normalize(dir+float3(0,cap?2.8:.47,0));
    }
 }else if(group==11 || (group==7 && kind!=2)){
    float3 offset;
    if(group==7 && kind==0 && face>=10){
       o.clip=float4(0,0,-1,1);o.normal=0;o.pos=p;
       return o;
    }
    if(group==7 && kind==0){
       float2 slope=float2(object.ground&4095,(object.ground>>12)&4095)*(2./4095.)-1;
       litterVertex(face,seed,u,v,height,slope,offset,o.normal,o.uv);
       o.kind=Litter;
    }else if(group==7){
       understoryVertex(face,kind,seed,u,v,height,offset,o.normal,o.uv,o.kind);
       if(kind==6)o.handoff=128; // dry grass, zero transition fraction
       displacePlant(p,offset);
    }else if(kind<2 && face>=firstBough(kind)){
       bool shadow=asuint(bodies[7].w)!=0;
       bool branches=face<firstProfile;
       float fraction=branchCoverage(p,height);
       // Upper seven bits carry the close layer independently from
       // the cell handoff. The lower byte still belongs to the billboard.
       uint mix=uint(round(fraction*127));
       if(branches?mix==0:mix==127){
           o.clip=float4(0,0,-1,1);
           o.normal=0;o.pos=p;
           return o;
       }
       if(mix>0 && mix<127)o.handoff|=mix<<8;
       if(branches){
           treeVertex(face,kind,seed,u,v,height,offset,o.normal,o.uv,o.kind);
           o.photoW=saturate(1-offset.y/height);
       }else{
           crownProfile(face-firstProfile,p,height,kind,seed,u,v,shadow,offset,o.normal,o.uv,o.photoW);
       }
    }else treeVertex(face,kind,seed,u,v,height,offset,o.normal,o.uv,o.kind);
    p+=offset;
 }else if(group==7){
    if(face>=10){o.clip=float4(0,0,-1,1);o.normal=0;o.pos=p;return o;}
    float a=face*2.399963+seed*6.28;
    float3 dir=float3(cos(a),0,sin(a));
    float t=face/10.;
    float3 side=float3(dir.z,0,-dir.x);
    float3 offset=height*(dir*(v>0?(.18+.78*t):.05)+float3(0,v>0?1-.42*t:-.09,0)+side*u*.42);
    if(bodies[6].z>0)displacePlant(p,offset);
    p+=offset;
    o.normal=dir;
 }else{
    float angle=seed*6.283185+face*1.047198;
    float3 side=float3(cos(angle),0,sin(angle));
    if(group<=1 || group==9){
       float2 away=group==9?data.xz-eyeOffset().xz:data.xz;
       side=dot(away,away)>1e-8?normalize(float3(away.y,0,-away.x)):float3(1,0,0);
    }
    float width=height*(kind<2?treeHalfWidth(kind,seed):.92);
    p+=side*u*width;

    // Lean the cards slightly inward. A steep view still sees the crown.
    float lean=kind==2?.20:.07;
    if(group==3 || group==4 || group==6)
       p+=float3(side.z,0,-side.x)*height*lean*(v>0?-1:0);
    p.y+=height*(v>0?1:-.065);
    o.normal=float3(side.z,0,-side.x);
 }
 o.pos=p;
 o.clip=projectObject(p);
 return o;
}
float4 leafAtlas(ClutterV i){
 if(i.kind>=Bark)return samplePlant(i.kind,i.uv);
 if(i.kind<2){
    i.uv/=max(i.photoW,.01);
    clip(min(i.uv,1-i.uv));
 }
 if(i.kind==0){
    uint variant=evergreenTile(i.seed);
    float2 tile=float2(variant%3,variant/3);
    float2 uv=clamp(i.uv,.003,.997);
    return evergreens.SampleBias(linearS,(tile+uv)/float2(3,2),-.4);
 }

 return foliage.Sample(linearS,plantUV(i.kind,i.uv));
}
float4 leafSample(ClutterV i){
 float4 leaf=leafAtlas(i);
 // Thin the broadleaf silhouette consistently in depth, shadow and colour.
 // The distant atlas includes the trunk, so keep the opaque core intact.
 if(i.kind==1 || i.kind==LeafCluster)
    leaf.a*=1-.62*smoothstep(.42,1.,i.season.z);
 return leaf;
}
float3 seasonalStone(float3 color,float3 season,float up){
 return lerp(color*(1-.32*season.y),snowTint,season.x*smoothstep(.32,.94,up));
}
float thresholdAt(float2 pixel){
 return frac(52.982*frac(dot(floor(pixel),float2(.06711056,.00583715))));
}
// Start with the lower, nearer boughs. Overlap the bands slightly so
// parallax cannot carve a moving gap through the middle of a crown.
bool isBough(uint kind){return kind==Spruce || kind==LeafCluster;}
float crownHeight(ClutterV i){
    return isBough(i.kind)?1.-i.photoW:1.-1.065*i.uv.y/max(i.photoW,.01);
}
void maskBough(ClutterV i){
    if(i.handoff>=256){
        float fraction=(i.handoff>>8)/127.;
        bool bough=isBough(i.kind);
        float front=saturate((fraction-.41*saturate(crownHeight(i))-(bough?0:.08))/.51);
        float noise=rand01(uint(i.clip.x)+uint(i.clip.y)*16384);
        if(bough!=(noise<front))discard;
    }
}
void psClutterShadow(ClutterV i){
 if(asuint(bodies[6].x)==7 && (i.kind==2 || i.kind==Litter))discard;
 maskBough(i);
 if(i.kind<3)clip(leafSample(i).a-.35);
 if(i.kind>Bark)clip(leafSample(i).a-.255);
 clip(i.groundFade.w-thresholdAt(i.clip.xy));
}
void maskClutter(ClutterV i){
 // Use complementary masks only during LOD changes. Range and altitude
 // fades blend continuously, including during a handoff.
 maskBough(i);
 // Avoid walking through a screen-filling sheet of needles. Measure from
 // the shared head centre, with no change to the sun pass or solid wood.
 if(isBough(i.kind) && dot(i.pos,i.pos)<1.44){
    float visibility=smoothstep(.36,1.2,length(i.pos));
    clip(visibility-thresholdAt(i.clip.xy)-.00001);
 }
 if((i.handoff&127)!=0){
    bool incoming=thresholdAt(i.clip.xy)<(i.handoff&127)/127.;
    if(incoming==((i.handoff&128)!=0))discard;
 }
}
// Match both passes. Nearly transparent texels must not occlude a
// second branch with the sky color already in the render target.
static const float foliageCutoff=.255;
void psClutterDepth(ClutterV i){
 maskClutter(i);
 clip(leafSample(i).a-foliageCutoff);
}
float4 psClutter(ClutterV i):SV_Target{
 float3 color,n=i.normal;
 float alpha=i.groundFade.w;
 if((i.kind==4 || i.kind==5) && alpha<1)clip(alpha-thresholdAt(i.clip.xy));
 maskClutter(i);
 float3 glow=0;
 float d=length(i.pos);
 if(i.kind==6){
    clip(alpha-thresholdAt(i.clip.xy));
    float3 faceNormal=cross(ddx(i.pos),ddy(i.pos));
    if(dot(faceNormal,faceNormal)>1e-18)
        n=normalize(n+.9*normalize(faceNormal)*sign(dot(faceNormal,n)));
    color=geologyColor(i.seed,(uint)i.groundFade.x,i.uv,n,d);
    if(patch.z==1)color=seasonalStone(color,i.season.xyz,n.y);
    float3 stone=illuminate(i.pos,n,color);
    // A steep face sees the lit regolith beside it. Preserve black
    // silhouettes against the night sky and dim slopes facing upwards.
    if(patch.z==2)stone+=color*(.093*saturate(sun.y)*(1-.68*saturate(n.y)));
    return display(objectAir(stone,i.pos));
 }
 if(i.kind==3)color=seasonalStone(lerp(float3(.13,.11,.09),float3(.34,.26,.19),i.seed),i.season.xyz,n.y);
 else if(i.kind==5)color=float3(.22,.23,.22);
 else if(i.kind==4){
   float tone=frac(i.seed*37);
   color=lerp(float3(.16,.087,.053),float3(.65,.62,.55),tone);
   if(i.seed>.67)color=lerp(float3(.13,.16,.19),float3(.45,.48,.49),tone);
   if(n.y>.5){
      float stripe=step(.94,frac(i.uv.x*.8))*(1-smoothstep(80,280,d));
      color=lerp(float3(.095,.088,.079),float3(.49,.47,.436),frac(17*i.seed))*(1-.28*stripe);
      color=cityRoof(i.uv,i.seed,d,color);
   }
   else{
     cityFinish(float2(i.uv.x+i.groundFade.y*.5,i.groundFade.x-i.uv.y),
                i.groundFade.y,i.groundFade.x,i.seed,false,d,smoothstep(-.14,.05,sun.y),0,i.pos,n.xz,color,glow);
   }
 }else if(i.kind==Bark){
   color=barkColor(i.uv,i.seed,d)*(1-.26*i.season.y);
 }else{
   float4 leaf=leafSample(i);
   clip(leaf.a-foliageCutoff);
   alpha*=smoothstep(.04,.34,leaf.a);
   color=leaf.rgb*(.70+.44*i.seed);
   if(i.kind==1)color*=float3(.68,.68,.75);
   if(i.kind==2)color*=float3(.67,.70,.56);
   if(i.kind==2 && geo.z+i.pos.y>1550)color*=float3(.42,.67,.36);
   if((i.kind==1 || i.kind==LeafCluster) && bodies[6].z>0 && bodies[6].w==3)
      color=color.g*float3(1.75,.24,.86);
   if(i.kind==Fan){
      color*=lerp(float3(.78,1.6,1.5),float3(1.19,1.13,.66),frac(i.seed*27));
      float night=1-smoothstep(-.14,.025,sun.y);
      float x=abs(2*i.uv.x-1);
      float vein=abs(frac((1-i.uv.y)*16-x*1.65+.5)-.5);
      float emission=1-smoothstep(.008,.045,x)+.32*(1-smoothstep(.012,.068,vein));
      glow=float3(.012,.052,.039)*emission*night*(1-smoothstep(10,36,d));
   }
   if(i.kind==Palm)color*=lerp(float3(.67,.81,.71),float3(1.56,1.13,.93),frac(i.seed*31));
   if(i.kind==Spruce){
      // Match the relative linear colour of tiles F..K in the photo atlas.
      uint tile=evergreenTile(i.seed);
      float3 tint=tile==0?float3(1.64,.73,.93):tile==1?float3(2.05,.92,.76):
                  tile==2?float3(1.58,.65,.68):tile==3?float3(1.13,.49,.63):
                  tile==4?float3(1.62,.90,.48):float3(1.62,.88,.62);
      color*=tint;
      // Resolve fine needle clusters on the closest visible boughs. Mirror
      // the inner spray to avoid a repeating hard seam. Use gradients from
      // before the fold for stable filtering through the mip chain.
      float2 detailUV=i.uv*float2(3.2,4.8);
      float2 dx=ddx(detailUV),dy=ddy(detailUV);
      [branch]if(d<5){
         float2 fold=.18+abs(frac(detailUV)-.5)*1.28;
         float2 scale=float2(.32,.64);
         float4 fine=foliage.SampleGrad(linearS,fold*float2(.25,.5),dx*scale,dy*scale);
         float needles=.75+min(fine.g*2.8,.85)+.1*fine.a;
         color*=lerp(needles,1.,smoothstep(1.,5.,d));
      }
   }else if(i.kind==LeafCluster){
      color*=.95;
   }else if(i.kind==Litter){
      color*=lerp(float3(.11,.09,.06),float3(.46,.31,.18),frac(i.seed*19));
   }else if(i.kind>=Fern){
      color*=lerp(.58,1.,1-i.uv.y);
      if(i.kind==GrassClump && i.handoff==128){
         // Retain the scanned blade contrast, with lighter sun-bleached tips.
         float straw=lerp(.29,.68,frac(i.seed*37))*(1-.73*i.uv.y);
         color+=float3(1.18,.86,.43)*straw*(.13+.55*i.groundFade.g+sqrt(color.g));
      }
      if(i.kind==TropicalLeaf)color*=float3(.46,.61,.55);
   }else if(i.kind>=Palm){
      // Warm transmission on backlit sprays, shaded bases on low fronds.
      color*=lerp(1.,.76,i.uv.y);
      color*=1+.36*saturate(dot(sun.xyz,normalize(i.pos)))*saturate(sun.y*5.);
   }else{
      float across=i.uv.x/max(i.photoW,.01)-.5;
      n=normalize(float3(i.normal.x*across,.65,i.normal.z*across));
   }
   if(i.kind==1 || i.kind==LeafCluster){
      // Vary fall colour by tree, fading to bare-branch brown in winter.
      float3 autumn=lerp(float3(1.71,.52,.12),float3(1.57,1.08,.23),frac(i.seed*17));
      color=lerp(color,autumn*color.g,i.season.w*smoothstep(.02,.38,i.season.z));
      color=lerp(color,float3(.69,.51,.36)*color.g,smoothstep(.38,.91,i.season.z));
   }else if(i.kind==2 || i.kind==Fern || i.kind==GrassClump || i.kind==Nettle)
      color=dormantGrass(color,i.season.z);
   // Retain dark gaps in the photographed crown and under lower boughs.
   // Use the same vertical coordinate across both crown representations.
   float crown=i.kind<2 || isBough(i.kind)?saturate(crownHeight(i)):saturate(1-i.uv.y);
   float held=(.17+.56*crown)*smoothstep(.005,.115,color.g);
   if(isBough(i.kind))held*=saturate(n.y*1.15);
   color=lerp(color*(1-.22*i.season.y),snowTint,i.season.x*held);
 }
 // Wind and attachment angles tilt the actual receiver independently
 // of the soft foliage lighting normal. Use its geometric slope for the
 // sun cascade comparisons to avoid bands on broad, grazing leaves.
 float3 receiver=n;
 if(i.kind>=Bark || (asuint(bodies[6].x)==11 && i.kind<2)){
    float3 plane=cross(ddx(i.pos),ddy(i.pos));
    if(dot(plane,plane)>1e-18)receiver=normalize(plane);
 }
 float direct;
 // Use the same diffuse light gradient on both sides of the handoff.
 bool branch=isBough(i.kind);
 float crownY=branch?i.photoW:i.uv.y/max(i.photoW,.01);
 float crownLight=i.kind<2 || branch?1.-.56*smoothstep(.18,.88,crownY):-1.;
 float3 lit=surfaceLight(i.pos,n,color,direct,receiver,crownLight)+glow;
 if(i.kind>=Bark && !branch)return float4(display(objectAir(lit,i.pos)).rgb,alpha);
 if(i.kind==4 || i.kind==5){
    return display(objectAir(lit,i.pos));
 }
 // Blend the canopy with the underlying imagery before applying the air column.
 float3 ground=i.groundFade.rgb;
 if(i.kind==2 || i.kind==3){
    lit=lerp(lit,ground,.18+.48*smoothstep(12,90,d));
 }else{
    float canopy=smoothstep(30,600,d);
    float luminance=dot(lit,float3(.25,.65,.10));
    float3 toned=ground*(.68+.79*saturate(luminance*12));
    lit=lerp(lit,toned,.15+.67*canopy);
 }
 return float4(display(objectAir(lit,i.pos)).rgb,alpha);
}
