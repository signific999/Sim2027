cbuffer Frame : register(b0) {
 float4 rightAxis, upAxis, forwardAxis; // w = eye offset in local frame
 float4 frustum; // left, right, bottom, top tangents
 float4 geo; // longitude, latitude, altitude, terrain clearance
 float4 sun; // direction and local sidereal angle
 float4 patch; // center longitude, latitude, enabled, sRGB target
 float4 bodies[8];
 float2 aerialOrigin;
 uint cellFraction;
};
Texture2D<float> baseDEM:register(t0);
Texture2D<float> saltDEM:register(t1);
Texture2D<float4> earth:register(t2);
Texture2D<float4> photo:register(t3);
Texture2D<float> detail:register(t4);
Texture2D<float4> basin:register(t5);
Texture2D<float4> aerial:register(t6);
Texture2D<float4> provo:register(t30);
Texture2D<float4> west:register(t7);
SamplerState linearS:register(s0);
SamplerState anisotropicS:register(s3);
Buffer<float4> lighting:register(t33);
Texture2D<float> hydro:register(t8);
Texture2D<uint2> lakePatch:register(t9);
Texture2DArray<float2> ripples:register(t10);
Texture2D<uint2> bankDepth:register(t11);
Texture2D<float> islandIndex:register(t12);
Texture2DArray<float> islandDEM:register(t13);
Texture2DArray<float4> islandColor:register(t14);
Texture2DArray<float4> islandAir:register(t15);
SamplerState repeatWater:register(s2);
static const float pi=3.14159265;
// patch.z selects Earth (1), Moon (2), or Mars (3).
float bodyRadius(){return patch.z==2?1737400:(patch.z==3?3396190:6371000);}
#define radius bodyRadius()
float weight(float2 uv){
 float2 e=min(uv,1-uv);
 return smoothstep(.001,.035,min(e.x,e.y));
}
float sitePPD(){return patch.z==2?512.:1200.;}
float2 siteUV(float2 ll){return (ll-aerialOrigin)*float2(1,-1)*(sitePPD()/1536.)+.5;}
float2 planetUV(float2 ll){
 float2 d=ll-patch.xy;
 d.x-=360*round(d.x/360);
 return (d*float2(240,-240)+.5)/2048+.5;
}
// Combine the 16 cubic weights into four hardware bilinear reads.
// Only geometry needs the full filter. Lighting already differences a two-post span.
void cubicPairs(float2 uv,float size,out float2 lo,out float2 hi,out float2 left){
 float2 p=uv*size-.5,f=frac(p),g=1-f;
 float2 w0=g*g*g/6,w3=f*f*f/6;
 left=w0+(4-6*f*f+3*f*f*f)/6;
 lo=(floor(p)+.5-w0/left)/size;
 hi=(floor(p)+1.5+w3/(1-left))/size;
}
float surveyHeight(Texture2D<float> dem,float2 uv,float size,bool geometry){
 if(!geometry)return dem.SampleLevel(linearS,uv,0);
 float2 lo,hi,left;
 cubicPairs(uv,size,lo,hi,left);
 return lerp(lerp(dem.SampleLevel(linearS,hi,0),dem.SampleLevel(linearS,float2(lo.x,hi.y),0),left.x),
             lerp(dem.SampleLevel(linearS,float2(hi.x,lo.y),0),dem.SampleLevel(linearS,lo,0),left.x),left.y);
}
float surveyLayer(Texture2D<float4> dem,float2 uv){
 const float size=2048;
 float2 lo,hi,left;
 cubicPairs(uv,size,lo,hi,left);
 return lerp(lerp(dem.SampleLevel(linearS,hi,0).r,dem.SampleLevel(linearS,float2(lo.x,hi.y),0).r,left.x),
             lerp(dem.SampleLevel(linearS,float2(hi.x,lo.y),0).r,dem.SampleLevel(linearS,lo,0).r,left.x),left.y);
}
float2 deltaSurveyUV(float2 ll){
 return .5+radians(ll-float2(77.45,18.44))*3396190*float2(cos(radians(18.4663)),-1)/16384;
}
float2 reliefUV(float2 ll){
 return .5+radians(ll-aerialOrigin)*radius*float2(cos(radians(aerialOrigin.y)),-1)/6144;
}
// Slots 6 and 7 carry normalized FP32 survey heights on planets. One-pixel placeholders
// keep installations without the optional packs on the regional terrain.
float explorationHeight(float2 ll,float h,float2 residual=0){
 // The outer chart sphere slot carries the two survey origin corrections
 // on Moon and Mars. Retain the low bits after subtracting longitudes.
 float4 correction=lighting[237+3*4096+33+32];
 precise float2 localDegrees=(ll-aerialOrigin)+(correction.xy+residual);
 float2 uv=.5+radians(localDegrees)*radius*float2(cos(radians(aerialOrigin.y)),-1)/6144;
 [branch] if(max(abs(uv.x-.5),abs(uv.y-.5))<.499)
    h+=surveyLayer(aerial,uv)*32767/128;
 precise float2 deltaDegrees=(ll-float2(77.45,18.44))+(correction.zw+residual);
 uv=.5+radians(deltaDegrees)*3396190*float2(cos(radians(18.4663)),-1)/16384;
 float t=smoothstep(0,.12,.495-max(abs(uv.x-.5),abs(uv.y-.5)));
 [branch] if(patch.z==3 && t>0){
    uint w,rows;
    west.GetDimensions(w,rows);
    if(w==2048)h=lerp(h,surveyLayer(west,uv)*32767/8,t);
 }
 return h;
}
float planetHeight(float2 ll,bool geometry=false,float2 residual=0){
 if(aerialOrigin.x==0)return baseDEM.SampleLevel(linearS,(ll+float2(180,-90))/float2(360,-180),0);
 precise float2 siteDegrees=(ll-aerialOrigin)+(lighting[237+3*4096+33+32].xy+residual);
 float2 l=siteDegrees*float2(1,-1)*(sitePPD()/1536.)+.5, d=planetUV(ll);
 float a=weight(l), b=weight(d);
 [branch] if(a==1)return surveyHeight(saltDEM,l,1536,geometry);
 float h=surveyHeight(detail,d,2048,geometry);
 [branch] if(b<1)h=lerp(baseDEM.SampleLevel(linearS,(ll+float2(180,-90))/float2(360,-180),0),h,b);
 [branch] if(a>0)h=lerp(h,surveyHeight(saltDEM,l,1536,geometry),a);
 return h;
}
float2 localUV(float2 ll){return (ll-float2(-112.5,41))/float2(1.25,-.95);}
bool localLake(float2 ll){
 return ll.x>-112.45 && ll.x<-111.3 && ll.y>40.09 && ll.y<40.96;
}
uint2 reservoir(float2 ll){
 return bankDepth.Load(int3(int2(localUV(ll)*float2(6144,5120)),0));
}
// Cubic B-spline on cell centres. Only interpolate continuous shading
// quantities. The nearest wet sample supplies an exact ID and level.
float4 bankWeights(float t){
 float u=1-t;
 return float4(u*u*u,4-6*t*t+3*t*t*t,4-6*u*u+3*u*u*u,t*t*t)/6;
}
float2 bankField(float2 local,out uint2 closest){
 float2 grid=local*float2(6144,5120)-.5;
 int2 origin=int2(floor(grid))-1;
 float4 wx=bankWeights(frac(grid.x)),wy=bankWeights(frac(grid.y));
 float best=0;
 float2 field=0;
 closest=0;
 [unroll]for(int y=0;y<4;y++){
   [unroll]for(int x=0;x<4;x++){
     uint2 cell=bankDepth.Load(int3(origin+int2(x,y),0));
     float w=wx[x]*wy[y];
     field+=w*float2(cell.y>0?1.:0.,(cell.x>>16)/6.);
     if(cell.y && w>best){best=w;closest=cell;}
   }
 }
 return field;
}
float saltSample(int2 xy){
 uint2 cell=bankDepth.Load(int3(xy,0));
 return cell.y?-10.:float(cell.x&65535)-32768.;
}
// Mirror World::water. Interpolate signed distances, never IDs or levels.
bool saltShore(float2 local,float h,bool inAtlas){
 float outside=length(min(local,0))*105000.;
 float confidence=1-smoothstep(0.,8000.,outside);
 float margin=1278.72+4.905*smoothstep(0.,.25,-min(local.x,local.y))-h;
 float shore=inAtlas?clamp(margin*100.,-500.,500.):-500.;
 [branch]if(confidence>0 && local.x<.47 && local.y<.37){
   float2 g=max(0.,local*float2(6144,5120)-.5);
   int2 p=int2(g);
   float2 f=frac(g);
   float a=lerp(saltSample(p),saltSample(p+int2(1,0)),f.x);
   float b=lerp(saltSample(p+int2(0,1)),saltSample(p+1),f.x);
   shore=lerp(shore,lerp(a,b,f.y)+outside*(1-confidence),confidence);
 }
 return shore>0 && margin>0;
}
#include "terrain/regional_dem.hlsli"
// Use the same anchor in the bed, distant fallback and water passes.
float channelWeight(float2 delta,float4 river){
 float2 posts=delta*riverGrid.zw;
 float range=max(max(abs(posts.x),abs(posts.y))*2.,abs(geo.z-river.x));
 // Hand broad, deep water back to the lake waves before the grid ends.
 // Terrain bed, water coverage and the independent surface use one fade.
 float sheltered=1-smoothstep(48.,112.,river.y);
 return river.w*sheltered*(1-smoothstep(2200.,3800.,range));
}
float3 waterColumn(float2 ll,float2 uv,float2 d,float h,out uint id){
 int2 cell=int2(frac(uv.x)*5400,min(2699.,saturate(uv.y)*2700));
 float coarse=round(hydro.Load(int3(cell,0))*32767);
 float code=coarse;
 id=0;
 [branch]if(all(d>=0)&&all(d<1)){
   uint2 sampleLake=lakePatch.Load(int3(int2(d*2048),0));
   id=sampleLake.y; code=id?sampleLake.x:0;
 }
 float3 surveyed;
 if(regionalWater(ll,h,id,surveyed))return surveyed;
 // At orbital range the overview carries the level code only.
 bool saltAtlas=id==67 || (!id && code==9114 && ll.x>-113.2 && ll.x<-111.88 &&
                           ll.y>40.64 && ll.y<41.25);
 if(localLake(ll)){
   uint2 r=reservoir(ll);
   if(r.y){
     id=r.y;
     float surfaceLevel=(r.x&65535)/8.;
     if(h<surfaceLevel+1)return float3(surfaceLevel,1,1);
     return float3(h,0,0);
   }
   code=0;id=0;
   if(ll.y<40.4 && ll.x>-111.94 && ll.x<-111.64 && h<1367.09){code=9468;id=788;}
 }
 float2 local=localUV(ll);
 [branch]if(local.x<.49 && local.y<.38 && all(local>-.25) && (saltAtlas || (!id && all(local>=0)))){
   id=saltShore(local,h,saltAtlas)?67:0;
   return id?float3(1278.625,1,1):float3(h,0,0);
 }
 float level=id==67?1278.625:(code-4000)*.25;
 if(code>0 && h<level+5)return float3(level,1,1);
 if(code<=0 && coarse<0 && h<0)return float3(0,1,0);
 return float3(h,0,0);
}
float3 waterColumn(float2 ll,float2 uv,float2 d,float h){uint id;return waterColumn(ll,uv,d,h,id);}
#include "water/coastal_exposure.hlsli"
float2 coastSample(int2 index,float2 wind,float2 swell){
 uint2 cell=lakePatch.Load(int3(index,0));
 uint mask=cell.y?0:cell.x;
 return float2(exposure(mask,wind.x,wind.y),exposure(mask,swell.x,swell.y));
}
float2 oceanExposure(float2 d,float2 wind){
 float2 p=d*2048-.5;
 float2 edge=min(p,2047-p);
 float fade=smoothstep(2,72,min(edge.x,edge.y));
 if(fade<=0)return 1;
 float2 dir=-lighting[199].xy;
 dir/=max(1e-8,length(dir));
 int2 q=int2(p);
 float2 t=frac(p);
 float2 a=lerp(coastSample(q,wind,dir),coastSample(q+int2(1,0),wind,dir),t.x);
 float2 b=lerp(coastSample(q+int2(0,1),wind,dir),coastSample(q+1,wind,dir),t.x);
 return lerp(1.,lerp(a,b,t.y),fade);
}
// Match World::waterState and sea::resolve. Sample upwind until leaving the body.
float2 waterState(float2 ll,float2 d,uint id){
 const int base=237+3*4096;
 float4 config=lighting[base];
 float raw=lighting[196].w;
 float offshore=raw<0?-raw-1:raw;
 float2 state=float2(config.w<0?offshore:min(4.,config.w/10),offshore);
 [branch]if(id>0){
   float2 stepLL=config.yz/(111195*float2(max(.01,cos(radians(ll.y))),1));
   float fetch=0;
   float r=40;
   [loop]for(int k=0;k<12;k++){
     float2 test=ll+stepLL*r;
     int2 index=int2(d*2048+stepLL*r*float2(240,-240));
     uint other=localLake(test)&&id!=67&&id!=788?reservoir(test).y:lakePatch.Load(int3(index,0)).y;
     if(other!=id)break;
     fetch=r;r*=1.65;
   }
   state*=.25+.75*sqrt(saturate(fetch/12000));
 }
 [loop]for(int i=0;i<(int)config.x;i++){
   float4 rule=lighting[base+1+2*i],area=lighting[base+2+2*i];
   if(rule.x>=0 && rule.x!=float(id))continue;
   float a=rule.w;
   if(area.z>0){
     float2 delta=ll-area.xy;
     delta.x=(delta.x-360*round(delta.x/360))*cos(radians(area.y));
     a*=saturate((area.z-111195*length(delta))/max(1.,area.w));
   }
   state=lerp(state,clamp((rule.y<0?state:rule.y)*rule.z,0.,4.),a);
 }

 return state;
}
float waveGain(float s){
 return s<1?.075+.925*s:s<2?1+1.35*(s-1):s<3?2.35+1.25*(s-2):3.6+1.4*(s-3);
}
// 12 cells per degree, indexed from 180 W, 30 N. A zero page is open
// ocean or outside the coverage area. All slices have a neighbouring gutter.
float3 islandPage(float2 ll){
 if(ll.x< -180 || ll.x>=-154 || ll.y<=18 || ll.y>30)return 0;
 float2 grid=(ll-float2(-180,30))*float2(12,-12);
 return float3(frac(grid),round(islandIndex.Load(int3(int2(grid),0))*32767));
}
// Inside the unprojected terrain grid, keep the interpolated displacement
// separate from the large longitude. One float ULP on Maui is about 1.6 m.
float3 terrainIslandPage(float2 ll,float2 delta){
 if(geo.z>=90000 || abs(geo.y)>=65 || max(abs(delta.x),abs(delta.y))>1.4)
   return islandPage(ll);
 // The snapped anchor is a multiple of 1/16384 degree. Split its exact
 // page address before adding delta so the fraction retains its precision.
 precise float2 anchor=(geo.xy-float2(-180,30))*float2(12,-12);
 precise float2 local=frac(anchor)+delta*float2(12,-12);
 int2 tile=int2(floor(anchor))+int2(floor(local));
 if(tile.x>=360*12)tile.x-=360*12;
 if(any(tile<0)||any(tile>=int2(312,144)))return 0;
 return float3(frac(local),round(islandIndex.Load(int3(tile,0))*32767));
}
float islandHeight(float3 page,float parent){
 if(page.z==0)return parent;
 float h=islandDEM.SampleLevel(linearS,float3((page.xy*900+2)/904,page.z-1),0)*5461.166667;
 return h<0?min(h,parent):h;
}
float2 islandSlope(float3 page){
 float3 s=float3((page.xy*900+2)/904,page.z-1);
 float2 dx=float2(1./904,0),dy=dx.yx;
 float e=islandDEM.SampleLevel(linearS,s+float3(dx,0),0)-islandDEM.SampleLevel(linearS,s-float3(dx,0),0);
 float n=islandDEM.SampleLevel(linearS,s-float3(dy,0),0)-islandDEM.SampleLevel(linearS,s+float3(dy,0),0);
 return float2(e,n)*(5461.166667*5400);
}
// Same order and extents as hawaii.py. The observer cell anchor is exact
// so adding the interpolated small offset retains sub-metre precision.
static const float2 airportCenters[7]={
 float2(-156.4305,20.8986),float2(-157.922,21.316),float2(-159.339,21.976),
 float2(-156.046,19.739),float2(-155.049,19.721),float2(-157.096,21.153),float2(-156.951,20.785)};
float3 islandPaint(float3 page,float lod){
 uint w,h,s;
 islandColor.GetDimensions(w,h,s);
 return islandColor.SampleLevel(linearS,float3((page.xy*1000+12)/1024,page.z-1),max(0.,lod+log2(float(w)/1024))).rgb;
}
#include "terrain/seasons.hlsli"
#include "terrain/airport.hlsli"
#include "terrain/roads.hlsli"
// Reversed horizontal bounds encode an overhead view. y,w carry half extents in metres.
float4 worldProjection(float3 v){
 if(frustum.x>frustum.y){
   float range=max(100.,abs(geo.z)+2*frustum.w+20000.);
   return float4(v.xy/frustum.yw,1-v.z/range,1);
 }
 return float4((2*v.xy-v.z*(frustum.xz+frustum.yw))/(frustum.yw-frustum.xz),.08,v.z);
}
struct Vertex{float4 clip:SV_Position; float3 pos:POSITION;float3 unit:TEXCOORD;float height:HEIGHT;float4 water:TEXCOORD2;float bankRise:TEXCOORD5;float2 local:TEXCOORD1;float2 deltaLL:TEXCOORD3;float recess:TEXCOORD4;};
// Nearby grid offsets are tiny angles. On some GPUs the sine intrinsic
// loses sub-meter changes here. Keep the offset as the leading term, with
// bounded polynomial corrections over the grid's +/- 8.1 degree extent.
float2 gridSin(float2 angle){
 float2 squared=angle*angle;
 return angle*(1+squared*(-1./6.+squared*(1./120.-squared/5040.)));
}
#include "atmosphere/titan.hlsli"
#include "space/celestial.hlsli"
// Atlas pages are shared by both eyes. Screen space never seeds the terrain.
bool roamingSurface(){return lighting[228].w==44&&aerialOrigin.x>=44;}
float2 siteCoord(float2 p){return roamingSurface()?p+patch.xy:p;}
// Share the page transition with slope filtering, including when a pan
// approaches the edge of the fine page before its replacement is ready.
float widePageWeight(float2 xz,float r){
 return max(smoothstep(680,1170,r),smoothstep(1880,2032,max(abs(xz.x),abs(xz.y))));
}
float iceHeight(float2 xz){
 [branch]if(roamingSurface()){
   float2 at=siteCoord(xz);
   float extent=max(abs(at.x),abs(at.y));
   float scale=lighting[224].w<0?1024:250;
   float local=scale*nightMap.SampleLevel(linearS,(clamp(at,-2047,2047)+2048.5)/4096,0);
   float nearH=baseDEM.SampleLevel(linearS,(clamp(xz/8,-256,255)+256.5)/512,0);
   float farH=saltDEM.SampleLevel(linearS,(clamp(xz/64,-512,511)+512.5)/1024,0);
   float2 delta=xz-lighting[225].xz;
   float r=max(abs(delta.x),abs(delta.y));
   // Fade to the wide grid before crossing the fine page boundary
   // when a fast editor pan outruns the background terrain worker.
   float fineFade=widePageWeight(xz,r);
   float globalH=lerp(nearH,farH,fineFade);
   if(lighting[224].w<0&&cellFraction!=0){
     float measured=8192*distantMars.SampleLevel(linearS,(clamp(at/32,-1023,1023)+1024.5)/2048,0).r;
     // Near contact and graphics share the same R32 page, including
     // the regional craters. Sample the raw survey only in the outer rings.
     float remote=lerp(farH,measured,(cellFraction==2?1:smoothstep(1900,3600,extent))*(1-smoothstep(24500,31500,extent)));
     globalH=lerp(nearH,remote,fineFade);
   }
   float bend=smoothstep(850,2100,r)*dot(delta,delta)/(2*aerialOrigin.y);
   if(aerialOrigin.x==45)return globalH-bend;
   return lerp(local,globalH,smoothstep(1100,1800,cellFraction==2 && lighting[224].w<0?length(at):extent))-bend;
 }
 return 250*nightMap.SampleLevel(linearS,(clamp(xz,-2048,2047)+2048.5)/4096,0);
}
// TitanHydro::coverage supplies 25 flags over the full rolling grid.
// Retain the independent, authored northern shore elsewhere.
bool titanBasin(float2 p){
 if(cellFraction!=0){
   uint2 tile=(uint2)clamp(p*(5./65536.)+2.5,0.,4.);
   return (cellFraction & (1u<<(tile.y*5+tile.x)))!=0;
 }
 float2 at=abs(siteCoord(p));
 return lighting[224].w==3 && aerialOrigin.x==44 && max(at.x,at.y)<1800;
}
float titanPlane(float2 p){
 float2 d=p-lighting[225].xz;
 return -smoothstep(850,2100,max(abs(d.x),abs(d.y)))*dot(d,d)/(2*aerialOrigin.y);
}
bool titanLiquid(float2 p,float bed){
 return titanBasin(p) && bed<titanPlane(p);
}
float titanContact(float2 p,float bed){
 return titanBasin(p)?max(bed,titanPlane(p)):bed;
}
float mercuryShadow(float2 p,float h,float footprint){
 if(sun.y<=0)return 0;
 float shade=1,dist=1.1;
 [loop]for(int j=0;j<26 && shade>.001;j++){
   // Skip occluders below a half pixel on distant ground, keeping the
   // original sample sequence and far limit. Objects keep contact taps.
   if(dist<footprint*.5){dist*=1.52;continue;}
   float2 at=p+dist*sun.xz;
   if(max(abs(at.x),abs(at.y))>32500)break;
   float diff=h+dist*sun.y-iceHeight(at);
   shade=min(shade,saturate(.53+diff/(.08+.0093*lighting[226].w*dist)));
   dist*=1.52;
 }
 return shade;
}
// Hexagonal chipped scree. The skirt embeds in the same two triangles as physics.
float frostHash(float2 p);
// Grid keys are in site space, centres in the current tangent page. Subtract
// the origin before adding jitter so fractional cobble and gravel spacing survives a page change.
float stoneSpacing(bool rounded,bool gravel){return gravel?.24:rounded?.73:1.;}
float2 stoneGrid(float2 p,float spacing){
 return (p+siteCoord(float2(0,0)))/spacing;
}
uint stoneHash(int2 cell){
 uint h=0x731ca317u+asuint(cell.x)*0x9e3779b1u+asuint(cell.y)*0x85ebca77u;
 h=(h^(h>>16))*0x7feb352du;
 h=(h^(h>>15))*0x846ca68bu;
 return h^(h>>16);
}
struct Stone {float2 center;float stoneRadius;float seed;float shape;};
Stone stoneAt(int2 cell,bool rounded,bool gravel){
 Stone s;
 float spacing=stoneSpacing(rounded,gravel);
 uint h=stoneHash(cell);
 float2 jitter=float2(h&255u,(h>>8)&255u)/255.;
 s.seed=float((h>>16)&255u)/255.;
 s.shape=float(h>>24)/255.;
 float2 origin=siteCoord(float2(0,0));
 s.center=(float2(cell)*spacing-origin)+(.23+.54*jitter)*spacing;
 float d=length(s.center-lighting[225].xz);
 float2 metres=float2(cell)*spacing;
 // Coarse deposits contain both exposed blocks and beds of small fragments.
 float deposit=float(stoneHash(int2(floor(metres*.53)))&255u)/255.;
 float size=s.seed*s.seed*s.seed;
 float stoneRadius=rounded?.032+.172*size:.018+.128*size*size;
 stoneRadius*=.62+.38*deposit;
 float fade=rounded?1-smoothstep(12,16,d):1-smoothstep(21,30,d);
 if(gravel){
    stoneRadius=(.008+.027*s.shape)*smoothstep(.34,.76,deposit+.32*s.seed);
    fade=1-smoothstep(3.3,4.4,d);
 }
 if(lighting[224].w==4){
    // Broad, low, angular fragments on the Venera plains.
    stoneRadius=gravel?stoneRadius*1.6:(.048+.38*s.seed*s.seed)*(.36+.64*deposit);
 }
 s.stoneRadius=stoneRadius*fade;
 return s;
}
float stoneOcclusion(float2 p,float3 n,Stone s,bool rounded,bool gravel){
 if(s.stoneRadius<.0002)return 0;
 float2 v=(p-s.center)/s.stoneRadius;
 float contact=1-smoothstep(.48,1.24,length(v));
 // Project the exposed height onto the local slope. Cap grazing shadows
 // within the neighbour search and retain contact in diffuse light.
 float incidence=dot(n,sun.xyz);
 uint material=(uint)lighting[2].z;
 float exposed=rounded?.62:material==5?1.25:material==4?.72:.49;
 float2 tail=-sun.xz*min(gravel?.35:rounded?1.5:2.4,exposed*n.y/max(.04,incidence));
 float t=saturate(dot(v,tail)/max(.00001,dot(tail,tail)));
 float width=lerp(.91,.52,t);
 float cast=1-smoothstep(.42*width,width+(rounded?.46:.2),length(v-t*tail));
 float beam=sun.w<0?0:smoothstep(0,.22,incidence);
 return max(.52*contact,cast*beam*(rounded?.34:.78));
}
float stoneLight(float2 p,float3 n,bool rounded){
 float d=length(p-lighting[225].xz);
 if(d>(rounded?16.9:31.))return 1;
 // In diffuse Titan light the outermost shadow is at most
 // (1.5+.52+.46)*.204 m < (.5+.23)*.73 m to the next omitted centre.
 // The four closest grid cells cover that support, even at maximum jitter.
 int2 cell=int2(floor(stoneGrid(p,stoneSpacing(rounded,false))-(rounded?.5:1.)));
 float dark=0;
 [unroll]for(int y=0;y<(rounded?2:3);y++)[unroll]for(int x=0;x<(rounded?2:3);x++){
    Stone s=stoneAt(cell+int2(x,y),rounded,false);
    dark=max(dark,stoneOcclusion(p,n,s,rounded,false));
 }
 if(d<4.5){
    Stone g=stoneAt(int2(floor(stoneGrid(p,.24))),rounded,true);
    dark=max(dark,stoneOcclusion(p,n,g,rounded,true));
 }
 return 1-dark;
}
Vertex scree(uint id,float3 cam){
 bool titan=lighting[224].w==1;
 uint firstGravel=titan?48*48*252:64*64*54;
 bool gravel=id>=firstGravel;
 if(gravel)id-=firstGravel;
 bool cobble=titan&&!gravel;
 uint stride=cobble?252:54,side=gravel?40:cobble?48:64;
 uint stone=id/stride,tri=(id%stride)/3,k=id%3;
 float spacing=stoneSpacing(titan,gravel);
 int2 key=int2(floor(stoneGrid(cam.xz,spacing)))+int2(stone%side,stone/side)-int(side/2);
 Stone rock=stoneAt(key,titan,gravel);
 float2 center=rock.center,cell=floor(center);
 float seed=rock.seed,r=rock.stoneRadius;
 if(r<.0002){Vertex empty=(Vertex)0;empty.clip=float4(2,2,2,1);return empty;}
 float2 uv=center-cell;
 float h0=iceHeight(cell),hx=iceHeight(cell+float2(1,0)),hz=iceHeight(cell+float2(0,1)),h1=iceHeight(cell+1);
 float base=uv.x+uv.y<=1?h0+dot(uv,float2(hx,hz)-h0):h1+dot(1-uv,float2(hz,hx)-h1);
 float2 grade=uv.x+uv.y<=1?float2(hx-h0,hz-h0):float2(h1-hz,h1-hx);
 uint face=tri%3;
 uint index=face==0?(k==0?0:k==1?1:2):face==1?(k==0?2:k==1?1:3):(k==0?2:k==1?3:4);
 uint edge=(tri/3+index%2)%6;
 float noise=frostHash(siteCoord(cell)+edge*43);
 float a=edge*1.04719755+seed*19+.4*noise;
 float2 offset=float2(cos(a),sin(a))*(.73+.49*noise);
 float top=rock.shape;
 if(index>=2)offset=offset*(.32+.38*noise)+float2(top-.5,.25-seed*.46)*.46;
 if(index==4)offset=float2(.09,-.08);
 offset.y*=.55+.35*top;
 float elevation=0;
 if(cobble){
    // Four latitude bands with a buried skirt, closed at a shared pole.
    uint strip=tri%7;
    uint corner=strip==6?k:(strip%2==0?k:(k==0?2:k==1?1:3));
    uint band=strip/2+corner/2;
    float t=((tri/7+corner%2)%12)*.52359878+seed*6;
    float phi=-.38+band*.48769908;
    float2 axis=float2(cos(t),sin(t));
    float wear=1+(.04+.055*top)*sin(3*t+seed*13)+.045*cos(5*t+top*9);
    elevation=sin(phi)*(.50+.31*top);
    offset=axis*float2(1,.61+.35*seed)*cos(phi)*wear;
    offset.x+=.18*(top-.5)*sin(phi);
    float rot=top*15+seed*4;
    offset=mul(float2x2(cos(rot),-sin(rot),sin(rot),cos(rot)),offset);
 }
 // Retain the existing centres, fade radii and buried skirts. The same
 // master grid drives contact shading, including across page boundaries.
 uint material=(uint)lighting[2].z;
 bool prism=material==5 || material==10;
 bool slab=material==4 || material==9;
 if(!cobble && (slab || prism)){
    float2 flank=float2(cos(a),sin(a))*(.85+.25*noise);
    offset=index==4?float2(.04,-.07):flank*(index<2?1:.88);
    if(prism)offset=offset*.59+float2(.26*(top-.5),.16*(seed-.5))*(index<2?0:1);
 }
 float2 xz=center+r*offset;
 float h=base+r*(index<2?-.65:index==4?.45+.39*top:.21+.25*top+.26*noise);
 if(lighting[224].w==4 && !gravel){
    float thickness=.13+.26*top;
    h=base+r*(index<2?-.37:thickness*(index==4?1.06:.81+.32*noise));
 }
 if(cobble)h=base+r*(.03+elevation);
 else if(index>=2 && (prism || slab)){
    float level=prism?(index==4?1.12+.49*top:.79+.33*top):
                      (index==4?.55+.39*top:.43+.34*top+.11*noise);
    h=base+r*level;
 }
 h+=r*dot(grade,offset);
 float3 p=float3(xz.x,h,xz.y)-cam-float3(rightAxis.w,upAxis.w,forwardAxis.w);
 Vertex o=(Vertex)0;
 o.clip=worldProjection(float3(dot(p,rightAxis.xyz),dot(p,upAxis.xyz),dot(p,forwardAxis.xyz)));
 o.local=xz;o.height=h;o.pos=p;o.recess=1+seed;
 float ny=cobble?elevation/pow(.50+.31*top,2):index==4?2.:.44;
 o.unit=normalize(float3(offset.x-grade.x*ny,ny,offset.y-grade.y*ny));
 return o;
}
float2 ringCollapse(int2 cell,float edgeDist,bool rear){
 return float2(cell&1)*smoothstep(rear?52:210,rear?62:254,edgeDist);
}
static const uint airBase=237+3*4096+33+37+1+4096+512*320/4;
float mercuryMeshHeight(float2 p);
Vertex vsTerrain(uint id:SV_VertexID){
 if(lighting[228].w==44){
   float3 cam=lighting[225].xyz;
   if(id>=4000000)return scree(id-4000000,cam);
   int level=id/(513*513),stepSize=1u<<level;
   int2 grid=int2(id%513,(id/513)%513)-256;
   int2 cell=int2(floor(cam.xz/stepSize))+grid;
   float2 xz=cell*stepSize;
   float2 delta=abs(xz-cam.xz)/stepSize;
   xz-=stepSize*ringCollapse(cell,max(delta.x,delta.y),false);
   // Stretch only the outer Mercury ring, after collapsing shared edges.
   // Preserve the inner rings and the index budget. The last row lies
   // beyond the geometric horizon even at the start of the orbital fade.
   bool mercury=lighting[224].w<0 && lighting[221].w==-1;
   if(mercury && level==7){
      float2 offset=xz-cam.xz;
      float edge=max(abs(offset.x),abs(offset.y));
      float t=saturate((edge-21000.)/11768.);
      xz+=offset*(225000.*t*t*t/max(edge,1.));
   }
   // Keep the metre mesh and page handoff unchanged. Expand after
   // collapse so both sides of the 8/16 m join map to identical points.
   // Clear-air inspection uses the original full eight rings.
   if(lighting[224].w>=1 && lighting[224].w<=3 && lighting[airBase+12].y==0 && level>=3){
      float2 offset=xz-cam.xz;
      float edge=max(abs(offset.x),abs(offset.y));
      float u=saturate((edge-1664.)/2432.);
      xz+=offset*(23700.*u*u/max(edge,1.));
   }
   float h=mercury?mercuryMeshHeight(xz):iceHeight(xz);
   if(lighting[224].w>=1 && lighting[224].w<=3)h=titanContact(xz,h);
   float3 p=float3(xz.x,h,xz.y)-cam-float3(rightAxis.w,upAxis.w,forwardAxis.w);
   Vertex o=(Vertex)0;
   o.clip=worldProjection(float3(dot(p,rightAxis.xyz),dot(p,upAxis.xyz),dot(p,forwardAxis.xyz)));
   o.pos=p;o.local=xz;o.height=h;
   return o;
 }

 float2 horizontal,ll,deltaLL;
 float3 unit;
 float lat=radians(geo.y);
 float oneMinusCos;
 if(geo.z<90000){
   // Integer grid addresses are invariant under translation and altitude changes.
   // Collapse odd vertices onto their even parents as a ring approaches its
   // outer edge. Both sides of each join then use exactly the same positions.
   bool rear=id>=10*513*513;
   if(rear)id-=10*513*513;
   uint stride=rear?129:513;
   uint level=id/(stride*stride);
   int stepSize=int(1u<<level);
   int2 grid=int2(id%stride,(id/stride)%stride)-int(stride/2);
   int2 origin=int2(geo.xy*16384);
   int2 cell=(origin>>int(level))+grid;
   float2 fraction=float2(cellFraction&65535,cellFraction>>16)/65536.;
   float2 relative=float2(cell*stepSize-origin)-fraction;
   float edgeDist=max(abs(relative.x),abs(relative.y))/stepSize;
   float2 offset=ringCollapse(cell,edgeDist,rear);
   relative-=offset*stepSize;
   deltaLL=relative/16384.;
   lat+=radians(fraction.y/16384.);
   float2 fixedLL=(float2(cell*stepSize)-offset*stepSize)/16384.;
   // Blend the distant grid into azimuthal coordinates for horizon coverage
   // and use that projection near the poles, avoiding longitude singularities.
   float span=max(abs(deltaLL.x),abs(deltaLL.y));
   float polar=smoothstep(65,80,abs(geo.y));
   float blend=max(polar,smoothstep(1.5,5.,span));
   float2 da=radians(deltaLL);
   float sinLat=sin(lat),cosLat=cos(lat);
   float cosDest=cos(lat+da.y);
   float2 halfSine=gridSin(.5*da);
   float sx=halfSine.x,sy=halfSine.y;
   float2 sine=gridSin(da);
   horizontal=float2(cosDest*sine.x,sine.y+2*sinLat*cosDest*sx*sx);
   oneMinusCos=2*(sy*sy+cosLat*cosDest*sx*sx);
   ll=fixedLL;
   if(blend>0){
     float extra=max(0.,span-4.);
     float2 plane=da*float2(lerp(max(.35,cosLat),1.,polar),1.);
     // Extend the outer four degrees beyond the horizon even at high latitude.
     plane*=1+extra*extra*.23;
     if(patch.z>1)plane*=lerp(1,1.58,smoothstep(3,7.8,span));
     float angle=length(plane);
     horizontal=lerp(horizontal,plane*(angle<.01 ? 1-angle*angle/6 : sin(angle)/angle),blend);
     oneMinusCos=dot(horizontal,horizontal)/(1+sqrt(saturate(1-dot(horizontal,horizontal))));
     float x=(1-oneMinusCos)*cosLat-horizontal.y*sinLat;
     float z=(1-oneMinusCos)*sinLat+horizontal.y*cosLat;
     ll=float2(geo.x+fraction.x/16384.,0)+degrees(float2(atan2(horizontal.x,x),atan2(z,length(float2(horizontal.x,x)))));
   }
   unit=float3(horizontal.x,(1-oneMinusCos)*cosLat-horizontal.y*sinLat,(1-oneMinusCos)*sinLat+horizontal.y*cosLat);
 }else{
   float angle=((id%1025)%1024)*(2*pi/1024);
   float t=(id/1025)/384.;
   float scale=clamp(geo.w*.65,200.,radius);
   float limit=frustum.x>frustum.y ? .5*pi : min(pi,acos(radius/(radius+geo.z))+.065);
   float arc=scale*(exp(t*log(1+limit*radius/scale))-1)/radius;
   horizontal=float2(sin(angle),cos(angle))*sin(arc);
   unit=float3(horizontal.x,cos(arc)*cos(lat)-horizontal.y*sin(lat),cos(arc)*sin(lat)+horizontal.y*cos(lat));
   ll=float2(geo.x,0)+degrees(float2(atan2(unit.x,unit.y),atan2(unit.z,length(unit.xy))));
   deltaLL=ll-geo.xy;
   oneMinusCos=2*sin(.5*arc)*sin(.5*arc);
 }
 float2 uv=(ll+float2(180,-90))/float2(360,-180);
 float h;
 float4 water=0;
 float bankRise=0;
 float recess=0;
 if(patch.z==1){
 h=baseDEM.SampleLevel(linearS,uv,0)*32767;
 float2 delta=ll-patch.xy;
 delta.x-=360*round(delta.x/360);
 float2 d=delta*float2(240,-240)/2048+.5;
 h=lerp(h,detail.SampleLevel(linearS,d,0)*32767,weight(d)*patch.z);
 float2 l=localUV(ll);
 h=lerp(h,saltDEM.SampleLevel(linearS,l,0)*4095.875,weight(l));
 float2 wrappedLL=float2(frac(uv.x)*360-180,ll.y);
 if(ll.x>=-180 && ll.x<180)wrappedLL=ll;
 h=regionalHeight(wrappedLL,h);
 h=roadHeight(wrappedLL,islandHeight(islandPage(wrappedLL),h),recess);
 h+=recess;
 h=gradedHeight(wrappedLL,h);
 uint lakeId;
 float3 column=waterColumn(wrappedLL,uv,d,h,lakeId);
 [branch]if(riverGrid.z>0){
    float4 channel=riverSample(wrappedLL,0);
    float nearWater=channelWeight(deltaLL,channel);
    column.x=lerp(column.x,riverBedHeight(h,channel),nearWater);
    column.yz*=1-nearWater;
 }
 water.xy=column.yz;
 // Continuous visual coverage for the regional reservoirs. Do not move
 // dry vertices or change the discrete water queries used by simulation.
 [branch]if(localLake(wrappedLL)){
   float2 fineUV=(float2(.501,-.189)+aerialOrigin*float2(.116,-.060)+deltaLL)/float2(1.25,-.95);
   float2 bankUV=lerp(fineUV,l,smoothstep(40000,80000,length(deltaLL)*100000));
   uint2 nearest;
   float2 bank=bankField(bankUV,nearest);
   water.w=bank.y;
   if(nearest.y && lakeId!=67 && lakeId!=788){
     float level=(nearest.x&65535)/8.;
     lakeId=nearest.y;
     // Clip steep slopes after interpolation to avoid tracing the mesh diagonals.
     bankRise=clamp(h-level,0.,12.);
     water.xy=bank.x;
   }
 }
 // Carry depth tint through the old reservoir rectangle.
 if(lakeId==67){
   float2 bankEdge=min(l,1-l);
   float fade=smoothstep(.045,.06,min(bankEdge.x,bankEdge.y));
   water.w=lerp(1.,water.w,fade);
 }
 [branch]if(water.x>0){
   float2 states=waterState(wrappedLL,d,lakeId);
   if(!lakeId && !water.y){
     float4 config=lighting[237+3*4096];
     float2 shelter=oceanExposure(d,config.w<0?float2(0,0):config.yz);
     states.x*=shelter.x;
     // Inland water uses w for bank depth. Ocean uses it for swell gain.
     water.w=water.x*waveGain(states.y)*shelter.y;
   }
   water.z=water.x*states.x;
 }
 h=column.x-recess;
 }else{
   h=planetHeight(ll,true)*32767;
   if(aerialOrigin.x!=0)h=explorationHeight(ll,h);
 }
 // WGS84 ellipsoid in the observer's east/up/north basis. Rationalize the
 // difference of prime vertical radii to avoid subtracting two 6,000 km floats.
 float a=patch.z==1?6378137:radius,e2=patch.z==1?.00669437999:0;
 float ds=horizontal.y*cos(lat)-oneMinusCos*sin(lat);
 float q0=sqrt(1-e2*sin(lat)*sin(lat)), q1=sqrt(1-e2*unit.z*unit.z);
 float dn=a*e2*ds*(unit.z+sin(lat))/(q0*q1*(q0+q1));
 float dz=e2*((a/q1)*ds+dn*sin(lat));
 float height=h;
 float r=a/q1+height;
 float3 p=float3(horizontal.x*r,height-geo.z-r*oneMinusCos+dn-dz*sin(lat),horizontal.y*r-dz*cos(lat));
 // Resolve the same five long swells used for hull displacement.
 [branch]if(water.x>0 && dot(p,p)<64000000){
   float swell=0;
   [unroll]for(int j=0;j<5;++j){
     float4 wave=lighting[199+j];
     swell+=wave.w*sin(dot(wave.xy,p.xz)+wave.z);
   }
   p.y+=(1-smoothstep(.1,1.,bankRise))*(water.y>0?water.x*waveGain(water.z/max(.001,water.x)):water.w)*swell*lerp(1.,.33,water.y/max(.001,water.x))*(1-smoothstep(800,3400,length(p)));
 }
 p-=float3(rightAxis.w,upAxis.w,forwardAxis.w);
 float3 v=float3(dot(p,rightAxis.xyz),dot(p,upAxis.xyz),dot(p,forwardAxis.xyz));
 Vertex o;
 o.clip=worldProjection(v);
 o.recess=recess;
 o.deltaLL=deltaLL+float2(cellFraction&65535,cellFraction>>16)/1073741824.;
 o.local=aerialOrigin+deltaLL/float2(.116,-.060);
 // ll is the fixed vertex location. geo.xy is only the camera grid anchor,
 // so adding deltaLL to it would lose the fractional camera displacement.
 if(patch.z>1)o.local=radians(ll-aerialOrigin)*radius*float2(cos(radians(aerialOrigin.y)),1);
 o.pos=p;o.unit=unit;o.height=h;o.water=water;o.bankRise=bankRise;
 return o;
}

float3 cloudReflection(float3 ray,float3 skyColor);
// Chord length avoids loss of angular precision near the solar centre.
float3 solarDisc(float3 ray,float air){
 float radiusSun=.00465*max(.1,lighting[226].w);
 float x=length(ray-sun.xyz)/radiusSun;
 float disc=1-smoothstep(.89,1.12,x);
 float low=air*(1-smoothstep(-.015,.21,sun.y));
 float3 tint=lerp(float3(1,.97,.91),float3(1,.46,.145),low);
 if(patch.z==3)tint=lerp(float3(1,.97,.91),float3(.72,.86,1),low);
 return disc*tint*(lerp(12.,5.,air)-.65*saturate(x*x))*(1-.47*low);
}
#include "atmosphere/orbital.hlsli"
#include "atmosphere/sky_air.hlsli"
#include "atmosphere/mars.hlsli"
float3 sky(float3 ray,bool reflection,bool discEnabled=true,float sunGlow=1){
 float h=max(geo.z,0);
 float air=exp(-h/10500);
 float horizon=ray.y+sqrt(saturate(1-pow(radius/(radius+h),2)));
 float glow=exp(-abs(horizon)*(7+150*(1-air)+h*.00006));
 float mu=saturate(dot(ray,sun.xyz));
 float daylight=smoothstep(-.16,.2,sun.y);
 float3 haze=lerp(float3(1,.34,.12),float3(.63,.79,.98),smoothstep(.01,.32,sun.y));
 if(patch.z==2){air=0;glow=0;}
 if(patch.z==3)haze=float3(.85,.45,.27);
 float3 zenith=patch.z==3?float3(.30,.16,.105):float3(.055,.29,.68);
 float3 c=lerp(zenith*air,haze,glow)*(.012+.988*daylight);
 // On Mars the sun angle at the tangent point varies around the disc.
 // Use local sky lighting near the ground and a spherical limb from orbit.
 [branch] if(patch.z==3){
   daylight=smoothstep(-.075,.16,sun.y);
   float dustLoad=lighting[237+3*4096+33+36].z;
   dustLoad=saturate(dustLoad);
   c=lerp(zenith*air,haze,glow)*daylight;
   c=lerp(c,float3(.59,.315,.19)*daylight,.68*dustLoad*air);
   // Blue forward-scattering aureole and warmer diffuse dust away from the sun.
   c=marsHalo(c,mu,h,sun.y,dustLoad,daylight,sunGlow);
   float3 eye=float3(0,radius+h,0);
   float3 closest=airClosest(eye,ray);
   float r=max(1.,length(closest));
   float solar=dot(closest,sun.xyz)/r;
   float3 limb=marsLimb(haze,r-radius,solar,dustLoad,ray.y,h);
   c=lerp(c,limb,smoothstep(15000.,75000.,h));
 }
 // From orbit the visible limb spans many local solar times. Find the
 // closest point on each forward ray in the WGS84 ellipsoid metric.
 float table=tableWeight();
 [branch]if(table>0)c=tableAir(0,1,ray,1e15);
 [branch] if(patch.z==1 && h>20000 && table<1){
   float3 axis=float3(0,sin(radians(geo.y)),cos(radians(geo.y)));
   const float a=6378137., e2=.00669438, k=e2/(1-e2);
   float N=a*rsqrt(1-e2*axis.y*axis.y);
   float3 eye=float3(0,N+h,0)-axis*(N*e2*axis.y);
   float polar=dot(ray,axis);
   float t=max(0.,-(dot(eye,ray)+k*dot(eye,axis)*polar)/(1+k*polar*polar));
   float3 closest=eye+t*ray;
   float3 normal=closest+axis*(k*dot(closest,axis));
   float altitude=max(0.,sqrt(dot(closest,normal))-a);
   float solar=dot(normalize(normal),sun.xyz);
   // Aerosols dominate the lower limb. Above it, retain the blue molecular tail.
   float forwardScatter=pow(mu,5)*(1-smoothstep(.04,.30,solar));
   float3 tint=lerp(float3(.34,.54,.84),float3(.94,.42,.19),forwardScatter);
   float3 upper=float3(.095,.34,.91)*smoothstep(-.14,.11,solar);
   float3 limb=tint*smoothstep(-.09,.16,solar)*exp(-altitude/8700.)
              +upper*(1-exp(-altitude/6500.))*exp(-altitude/14900.);
   // At orbital distances one sky pixel can cover the entire aerosol
   // layer. Integrate across its angular width normal to the horizon.
   float3 up=normalize(normal);
   float width=reflection ? 0 : length(float2(dot(up,ddx(ray)),dot(up,ddy(ray))));
   [branch]if(orbitMode()!=0){
     int samples=orbitMode()==1 && t*width>600 && altitude<5000+t*width ? 4 : 1;
     limb=0;
     [loop]for(int s=0;s<samples;s++){
       float offset=((s+.5)/samples-.5)*width;
       float3 dir=samples==1 ? ray : normalize(ray+up*offset);
       limb+=orbitAir(0,1,dir,1e15);
     }
     limb/=samples;
   }
   c=lerp(c,limb,table>0 ? 1-table : smoothstep(20000.,65000.,h));
 }
 // Forward scattering belongs to the sky, including reflected views.
 if(patch.z!=3)c+=float3(1,.76,.47)*pow(mu,90)*air*.48*sunGlow;
 // Reflections get the source disc but no camera glare.
 [branch] if(discEnabled && mu>(reflection?.99996:.978)){
   c+=solarDisc(ray,air);
 }
 if(reflection)return c; // Mesh transforms reuse celestial constants.
 float night=1-daylight*saturate(air*5);
 float pixel=max(length(ddx(ray)),length(ddy(ray)));
 float3 background=c;
 [unroll]for(int j=0;j<6;j++){
   float3 diff=ray-bodies[j].xyz;
   background+=night*saturate(1-dot(diff,diff)*500000)*.85;
 }
 float closest=1e9;
 [loop]for(int id=0;id<3;id++){
   if(id==int(patch.z)-1 && geo.z<12*radius)continue;
   float dist=lighting[215+5*id].w;
   if(dist>=closest)continue;
   float4 disc=globe(ray,id,pixel,c*air);
   if(disc.a>0){
     background=lerp(background,disc.rgb,disc.a);
     closest=dist;
   }
 }
 return background;
}
float4 display(float3 c){return float4(max(0,c),1);}
// Progressively shed detail toward each boundary. A footprint at
// least as large as the parent texel suppresses a visible sharpness step.
float3 composite(float3 parent,Texture2D<float4> child,float2 uv,float2 size,float width,float parentLOD){
 float2 e=min(uv,1-uv);
 float2 ramp=smoothstep(.002,width,e);
 float blend=ramp.x*ramp.y;
 float footprint=max(length(ddx(uv)*size),length(ddy(uv)*size));
 float lod=log2(max(1.,footprint));
 // Fade on the original geographic footprint, sample the retained mip chain.
 uint w,h;
 child.GetDimensions(w,h);
 float4 c=child.SampleLevel(linearS,uv,max(0.,max(lod,parentLOD*(1-blend))+log2(float(w)/size.x)));
 return lerp(parent,c.rgb,blend*c.a*(1-smoothstep(6.,9.,lod)));
}
// Bilinear sampling interpolates the central differences across cell boundaries.
// Texture V runs south. Return east and north gradients in metres per degree.
float2 gradientDEM(Texture2D<float> dem,float2 uv,float2 size,float2 span,float scale){
 float2 x=float2(1./size.x,0), y=float2(0,1./size.y);
 float e=max(0.,dem.SampleLevel(linearS,uv+x,0))-max(0.,dem.SampleLevel(linearS,uv-x,0));
 float n=max(0.,dem.SampleLevel(linearS,uv-y,0))-max(0.,dem.SampleLevel(linearS,uv+y,0));
 return float2(e,n)*(.5*scale)*size/span;
}
float3 earthNormal(float2 ll,float2 uv,float2 l,float3 unit,float3 page){
 float2 delta=ll-patch.xy;
 delta.x-=360*round(delta.x/360);
 float2 d=delta*float2(240,-240)/2048+.5;
 float localBlend=weight(l), detailBlend=weight(d)*patch.z;
 float2 slope=0;
 [branch] if(page.z>0)slope=islandSlope(page);
 else if(localBlend<1){
   [branch] if(detailBlend<1)
     slope=gradientDEM(baseDEM,uv,float2(10800,5400),float2(360,180),32767);
   [branch] if(detailBlend>0)
     slope=lerp(slope,gradientDEM(detail,d,2048,2048./240,32767),detailBlend);
 }
 [branch] if(localBlend>0)
   slope=lerp(slope,gradientDEM(saltDEM,l,float2(12288,10240),float2(1.25,.95),4095.875),localBlend);

 slope=regionalSlope(ll,slope);
 // WGS84 spacing and tangent basis in the camera's east/up/north frame.
 unit=normalize(unit);
 float q=sqrt(1-.00669438*unit.z*unit.z);
 float cosLat=length(unit.xy);
 slope/=radians(1.)*float2(6378137*max(.0001,cosLat)/q,6335439.327/(q*q*q));
 float s,c;
 sincos(radians(geo.y),s,c);
 float3 up=float3(unit.x,unit.y*c+unit.z*s,unit.z*c-unit.y*s);
 float3 east=float3(unit.y,-unit.x*c,unit.x*s)/max(.000001,cosLat);
 return normalize(up-east*slope.x-cross(east,up)*slope.y);
}
Texture2D<float> depthAtlas:register(t32);
// Header, vehicle centre/radius, cockpit extent, then three float4s per light.

Texture2D<float> vehicleDepth:register(t42);
Texture2D<float> cockpitDepth:register(t43);
SamplerComparisonState shadowCompare:register(s1);
float3 eyeOffset(){return float3(rightAxis.w,upAxis.w,forwardAxis.w);}
float span(uint k){return k==0?12:(k==1?80:640);}
float3 lightSpace(float3 p){
 float3 l=sun.xyz;
 float3 x=normalize(cross(l,abs(l.y)<.95?float3(0,1,0):float3(1,0,0)));
 return float3(dot(p,x),dot(p,cross(l,x)),dot(p,l));
}
float4 projectObject(float3 p){
 uint pass=asuint(bodies[7].w);
 if(pass>=4){
   float4 focus=lighting[1];
   float3 q=lightSpace(p-focus.xyz)/focus.w;
   // Tighten only XY around the shared seat origin. Keep the entire
   // aircraft depth interval so even distant canopy and tail casters survive.
   if(pass==5)q.xy=lightSpace(p).xy/lighting[2].y;
   return float4(q.xy,.5+.5*q.z,1);
 }
 if(pass>0){
   float3 q=lightSpace(p);
   return float4(q.xy/span(pass-1),.5+q.z/2048,1);
 }
 p-=eyeOffset();
 float3 v=float3(dot(p,rightAxis.xyz),dot(p,upAxis.xyz),dot(p,forwardAxis.xyz));
 return worldProjection(v);
}
float sampleCascade(float3 q,uint k,float3 plane){
 float size=lighting[0].z;
 float2 uv=(.5+q.xy*float2(.5,-.5)/span(k))*size-.5;
 float2 f=frac(uv);
 int2 t=int2(floor(uv))+int2(k*size,0);
 // Compare at the four texel centers on the receiver plane. A single
 // center depth makes a sunlit plane shadow itself as the sun gets low.
 float texel=2*span(k)/size;
 float z00=q.z+texel*(plane.z-dot(plane.xy,f));
 float4 depth=.5+(z00+texel*float4(0,plane.x,plane.y,plane.x+plane.y))/2048;
 float4 depths=float4(depthAtlas.Load(int3(t,0)),depthAtlas.Load(int3(t+int2(1,0),0)),
                     depthAtlas.Load(int3(t+int2(0,1),0)),depthAtlas.Load(int3(t+1,0)));
 float4 visible=step(depths,depth);
 return lerp(lerp(visible.x,visible.y,f.x),lerp(visible.z,visible.w,f.x),f.y);
}
float nearbyVisibility(float3 p,float3 n){
 [branch] if(lighting[0].y==0 || dot(p,p)>640*640)return 1;
 float d=length(p);
 uint k=d<12?0:(d<80?1:2);
 float3 q=lightSpace(p);
 // In light space dZ = -(Nx*dX + Ny*dY)/Nz. Atlas V increases downwards.
 // Bound near-parallel projections and leave a small rasterization margin.
 float3 N=lightSpace(n);
 float2 gradient=float2(-N.x,N.y)*sign(N.z)/max(.05,abs(N.z));
 float3 plane=float3(gradient,.23+.035*(abs(gradient.x)+abs(gradient.y)));
 float fade=smoothstep(.85,.99,d/span(k));
 float next=1;
 if(fade>0 && k<2)next=sampleCascade(q,k+1,plane);
 return lerp(sampleCascade(q,k,plane),next,fade);
}
float filteredDepth(Texture2D<float> map,float2 xy,float depth,float size){
 float2 uv=.5+xy*float2(.5,-.5);
 float2 h=float2(.5,.5)/size;
 return .25*(map.SampleCmpLevelZero(shadowCompare,uv+h,depth)
            +map.SampleCmpLevelZero(shadowCompare,uv-h,depth)
            +map.SampleCmpLevelZero(shadowCompare,uv+h*float2(1,-1),depth)
            +map.SampleCmpLevelZero(shadowCompare,uv+h*float2(-1,1),depth));
}
#include "atmosphere/clouds.hlsli"
float objectVisibility(float3 p,float3 n){
 float nearby=nearbyVisibility(p,n);
 float size=lighting[0].w;
 [branch] if(size==0 || nearby==0)return nearby;
 float4 focus=lighting[1];
 float3 q=lightSpace(p-focus.xyz)/focus.w;
 // The map also projects onto the runway and nearby vehicles behind the caster.
 [branch] if(max(abs(q.x),abs(q.y))>=1 || q.z>=1 || q.z*focus.w<=-640)return nearby;
 float ndl=dot(n,sun.xyz);
 float slope=sqrt(saturate(1-ndl*ndl));
 float3 bias=lightSpace(n)*sign(ndl)*(2.8*slope);
 float2 inset=lighting[2].xy;
 float blend=0, panel=1;
 [branch] if(inset.x>0 && q.z>=-1){
   float2 local=lightSpace(p).xy/inset.y;
   blend=1-smoothstep(.8,.98,max(abs(local.x),abs(local.y)));
   [branch] if(blend>0){
     float depth=.5+.5*q.z+(.65+.5*bias.z)*inset.y/(focus.w*inset.x);
     panel=filteredDepth(cockpitDepth,local+bias.xy/inset.x,max(0.,depth),inset.x);
     if(blend==1)return min(nearby,panel);
   }
 }
 q+=bias/size;
 float depth=max(0.,.5+.5*q.z+.65/size);
 float v=filteredDepth(vehicleDepth,q.xy,depth,size);
 return min(nearby,lerp(lerp(v,panel,blend),1,smoothstep(540,640,-q.z*focus.w)));
}
#include "terrain/ridge.hlsli"
#include "effects/iris.hlsli"
float visibility(float3 p,float3 n){return objectVisibility(p,n)*cloudShadow(p)*ridgeVisibility(p);}
float attenuation(float3 p,uint j,out float3 L){
 float4 source=lighting[j], axis=lighting[j+1];
 float3 delta=source.xyz-p;
 float d=length(delta);
 L=source.w==0?-axis.xyz:delta/max(.0001,d);
 float soft2=max(0,-lighting[j+2].w);
 float power=source.w==0?1:pow(saturate(1-d*d/(source.w*source.w)),2)/(1+d*d+soft2);
 if(axis.w>=0)power*=smoothstep(axis.w,lerp(axis.w,1,.25),dot(axis.xyz,-L));
 return power;
}
// Long, soft-core cruiser beams intersect the nearby DEM. Local site meshes
// on smaller worlds have their own vertical datums, so skip those here.
float beamTerrain(float3 p,float3 source){
 float clear=1;
 [loop] for(int t=1;t<=7;t++){
   float3 a=lerp(p,source,t*.125);
   float2 ll=geo.xy+degrees(a.xz/radius)/float2(max(.02,cos(radians(geo.y))),1);
   float h;
   if(patch.z==1){
      float2 d=(ll-patch.xy)*float2(240,-240)/2048+.5;
      h=lerp(baseDEM.SampleLevel(linearS,(ll+float2(180,-90))/float2(360,-180),0),
             detail.SampleLevel(linearS,d,0),weight(d))*32767;
      float2 l=localUV(ll);
      h=lerp(h,saltDEM.SampleLevel(linearS,l,0)*4095.875,weight(l));
      h=regionalHeight(ll,h);
   }else h=planetHeight(ll,true)*32767;
   clear=min(clear,smoothstep(-1.6,.05,geo.z+a.y-h+.38));
 }
 return clear;
}
float3 artificial(float3 p,float3 n){
 float3 result=0;
 [loop] for(uint j=3;j<3+3*(uint)lighting[0].x;j+=3){
   float3 L;
   float strength=attenuation(p,j,L);
   [branch] if(strength>0 && lighting[j+2].w< -2500 && lighting[228].w!=44 &&
      patch.z>=1 && patch.z<=3 && length(lighting[j].xyz-p)>32)
      strength*=beamTerrain(p,lighting[j].xyz);
   result+=lighting[j+2].rgb*strength*saturate(dot(n,L));
 }
 return result;
}
float planetDay(float solar){
 return patch.z==2?smoothstep(0.,.055,solar):smoothstep(-.045,.15,solar);
}
float cloudAerosol(bool clearBypass){
 // Local cloud cover proxies moisture. The observer position is shared
 // between eyes, so a regional weather boundary cannot split the view.
 float aerosol=1;
 [branch]if(lighting[cloudIndex].w>0){
    float3 local=regionalProperties(cloudOrigin());
    if(clearBypass && local.x<=0)return 1;
    float overcast=smoothstep(.35,.94,local.x)*saturate(local.y);
    float lowDeck=1-smoothstep(800,4100,lighting[cloudIndex].x);
    float dawn=1-smoothstep(.01,.28,abs(sun.y));
    // Dry, sparse decks reduce aerosol load. Dense low decks enhance it.
    aerosol-=.30*(1-smoothstep(.05,.45,local.x*saturate(local.y)));
    aerosol+=overcast*(.75+.65*lowDeck*(1-local.z)+.36*dawn);
 }
 return aerosol;
}
// Optical depth between the eye and a surface. Endpoints may be in
// either order (a valley observer looking uphill or a descending aircraft).
float3 localEarthAir(float3 color,float path,float height,float3 ray,float solar,float day,float clarity){
 // Integrate molecular and aerosol density separately along the ray.
 float2 scale=float2(8000,1400);
 float2 altitude=max(0,min(geo.z,height))/scale;
 float2 drop=(max(0,max(geo.z,height))-max(0,min(geo.z,height)))/scale;
 float2 integral=(1-exp(-drop))/max(drop,.0001);
 integral=lerp(1-.5*drop,integral,saturate(drop*500));
 float2 column=min(exp(-altitude)*path*integral,float2(260000,114000));
 float aerosol=cloudAerosol(false);
 float3 transmission=exp(-column.x*float3(5.8,13.5,33.1)*1e-6-column.y*1.6e-5*clarity*aerosol);
 float mu=saturate(dot(ray,sun.xyz));
 float dusk=1-smoothstep(.02,.32,solar);
 float3 scatter=lerp(float3(.85,.31,.105),float3(.49,.65,.86),1-dusk);
 scatter=lerp(scatter,float3(.22,.35,.60),dusk*(1-pow(mu,6)));
 scatter*=day*(.48+.36*mu*mu+.26*pow(mu,30))*(1-.46*dusk);
 float grazing=1-smoothstep(.025,.31,abs(dot(ray,normalize(float3(0,radius+geo.z,0)+ray*path))));
 float veil=grazing*smoothstep(24000.,180000.,path)*smoothstep(5000.,19000.,geo.z);
 float3 rim=lerp(float3(.34,.54,.84),float3(.94,.42,.19),pow(mu,5)*(1-smoothstep(.04,.30,solar)));
 return lerp(lerp(scatter,color,transmission),rim*smoothstep(-.09,.16,solar),.82*veil);
}
float3 earthAir(float3 color,float path,float height,float3 ray,float solar,float day){
 float table=tableWeight();
 [branch]if(table>0){
    float3 air=tableAir(color,1,ray,path);
    [branch]if(table<1)air=lerp(orbitAir(color,1,ray,path),air,table);
    return air;
 }
 float clarity=lighting[airBase+12].w;
 bool clearAir=lighting[airBase+12].y>0 || clarity<=0;
 float w=orbitWeight();
 if(clearAir && orbitMode()!=1)return color;
 float3 localAir=color;
 [branch]if(!clearAir && w<1)localAir=localEarthAir(color,path,height,ray,solar,day,clarity);
 [branch]if(w>0)return lerp(localAir,orbitAir(color,1,ray,path),w);
 return localAir;
}
float3 marsAir(float3 color,float path,float day,float endpointHeight,float incidence,float sunMu){
 if(lighting[airBase+12].y>0)return color;
 float dust=saturate(lighting[irisBase+3].z);
 return marsSurfaceAir(color,path,day,geo.z,endpointHeight,incidence,dust,sunMu,sun.y);
}
float3 venusObjectAir(float3 color,float3 p);
float3 objectAir(float3 color,float3 position){
 float3 p=position-eyeOffset();
 float path=length(p);
 [branch]if(lighting[228].w==44 && lighting[224].w==4)return venusObjectAir(color,p);
 [branch]if(lighting[228].w==44 && lighting[224].w>=1 && lighting[224].w<=3 &&
             lighting[airBase+12].y==0 && path>12 && frustum.x<frustum.y)
    return titanLocalAir(color,p/path,path-12,lighting[225].y-lighting[ridgeBase+2].w);
 [branch]if((patch.z!=1 && patch.z!=3) || path<12 || frustum.x>=frustum.y)return color;
 float solar=dot(normalize(p+float3(0,radius+geo.z,0)),sun.xyz);
 float3 distant;
 [branch]if(patch.z==3){
    float3 radial=p+float3(0,radius+geo.z,0);
    distant=marsAir(color,path,planetDay(solar),length(radial)-radius,-dot(normalize(radial),p/path),dot(p/path,sun.xyz));
 }
 else{
    float height=geo.z+p.y+dot(p.xz,p.xz)/(2*radius);
    distant=earthAir(color,path,height,p/path,solar,smoothstep(-.12,.16,solar));
 }
 return lerp(color,distant,smoothstep(12,45,path));
}
// Approximate ground bounce on the airless Moon and additional sky fill on Mars.
// Scale with local solar elevation so indirect light cannot overwhelm a low sun.
float planetFill(float solar){
 return patch.z==2 ? .001+.014*saturate(solar) : .016+.105*saturate(solar);
}
// Four preconvolved sky/ground coefficients follow 64 three-vector light records.
float3 diffuseEnvironment(float3 n,float day,float fallback){
 float4 dc=lighting[195];
 if(dc.w==0)return fallback.xxx;
 float3 fill=max(0,dc.rgb+n.x*lighting[196].rgb+n.y*lighting[197].rgb+n.z*lighting[198].rgb);
 return day*fill+(patch.z==1?.012:0);
}
float3 earthFill(float3 p,float3 n,float solar,float day){
 float dusk=1-smoothstep(.01,.32,solar);
 float3 tint=lerp(float3(.86,.95,1.04),float3(.43,.65,1.05),dusk);
 float3 fill=day*(.14+.065*n.y)*tint+.006;
 if(dot(p,p)<25000000){
   float3 local=diffuseEnvironment(n,day,day*(.19+.075*n.y)+.012);
   local=max(.004,(local-.012)*.78*tint+.006);
   fill=lerp(local,fill,smoothstep(2000,5000,length(p)));
 }
 return fill*(1-.32*dusk)*skyAccess(p);
}
// Compare solar elevation with the depressed horizon at the observer.
float limbClearance(float height){
 float h=max(0.,height), r=radius;
 return sun.y+sqrt(saturate(h*(2*r+h)/((r+h)*(r+h))));
}
float orbitalSun(float height){
 float angular=.00465*max(.1,lighting[226].w);
 return smoothstep(-angular,angular,limbClearance(height));
}
#include "space/planetshine.hlsli"
float3 surfaceLight(float3 p,float3 n,float3 albedo,out float direct,float3 receiver,float crownLight=-1){
 direct=0;
 if(patch.z<0)return albedo;
 float day=patch.z>1?planetDay(sun.y):smoothstep(-.12,.16,sun.y);
 float space=smoothstep(12000,50000,geo.z+p.y);
 float disc=orbitalSun(geo.z+p.y);
 // A leafy volume transmits light. Limit hard self-shadow from the
 // crossed card proxy or hull while retaining ridge and weather occlusion.
 float local=objectVisibility(p,receiver);
 if(crownLight>=0)local=lerp(crownLight,local,.14);
 float incidence=local*cloudShadow(p)*ridgeVisibility(p)*saturate(dot(n,sun.xyz));
 if(patch.z==1){
   float3 beam=lerp(solarBeam(sun.y,p.y+geo.z),1.47*disc,space)*incidence;
   direct=dot(beam,float3(.2126,.7152,.0722));
   return albedo*(earthFill(p,n,sun.y,day)+beam+artificial(p,n));
 }
 if(lighting[228].w==44){
   if(lighting[224].w==4){
       float above=smoothstep(50000,72000,lighting[225].y+lighting[222].z+p.y);
       float diffuse=.003+.997*smoothstep(-.13,.42,sun.y);
       direct=lerp(.14*diffuse,1.85,above)*incidence;
       float3 tint=lerp(float3(1,.49,.155),1,above);
       return albedo*(tint*((.4+.46*n.y)*diffuse*(1-.92*above)+direct)+artificial(p,n));
   }
   if(lighting[224].w>0&&lighting[224].w<=3){
     float sky=.035+.965*smoothstep(-.18,.32,sun.y);
     direct=sky*incidence*.58;
     return albedo*(sky*float3(.27,.165,.082)*(.83+.17*n.y)+direct*float3(1,.76,.5)+artificial(p,n));
   }
   if(lighting[224].w<0){
     float3 loc=lighting[225].xyz+p+float3(rightAxis.w,upAxis.w,forwardAxis.w);
     direct=day*incidence*mercuryShadow(loc.xz,loc.y,0);
     return albedo*(float3(.068,.071,.085)*(.6+.4*n.y)+direct+artificial(p,n));
   }
   direct=sun.w<0?0:day*incidence;
   float3 fill=satelliteFill(p,float3(0,1,0),n,float3(.056,.082,.12)*(.58+.42*n.y));
   return albedo*(fill+direct+artificial(p,n));
 }
 direct=lerp(day,disc,space)*incidence*(patch.z==3?1-.34*lighting[irisBase+3].z:1);
 return albedo*(diffuseEnvironment(n,day,day*planetFill(sun.y))+direct+artificial(p,n));
}
float3 surfaceLight(float3 p,float3 n,float3 albedo,out float direct){
 return surfaceLight(p,n,albedo,direct,n);
}
float3 illuminate(float3 p,float3 n,float3 albedo){
 float direct;
 return surfaceLight(p,n,albedo,direct);
}
#include "terrain/ground_cover.hlsli"
float soilDetail(float2 meters,float distance);
float3 floraFloor(float3 c,float2 deltaLL,float d,float pixelSize);
float3 geologicalGround(float3 base,float2 meters,float distance,uint material);
float3 geologyColor(float seed,uint material,float2 uv,float3 normal,float distance);
// Preserve orbital color while adding the finer monochrome survey as reflectance detail.
float surveyBand(Texture2D<float4> map,float2 uv,float parent,inout float coverage){
 float2 edge=min(uv,1-uv);
 float footprint=4096*max(length(ddx(uv)),length(ddy(uv)));
 float lod=log2(max(1.,footprint));
 float w=smoothstep(.005,.10,min(edge.x,edge.y))*(1-smoothstep(6,9,lod));
 coverage=max(coverage,w);
 [branch] if(w<=0)return parent;
 float a=map.SampleLevel(linearS,uv,lod).r;
 float background=map.SampleLevel(linearS,uv,max(4.,lod+2)).r;
 return lerp(parent,(patch.z==2?.55:1.05)*(a-.5)+1.38*(a-background),w);
}
float3 orbitalColor(float2 ll,float2 local,float3 fallback){
 uint width,height;
 earth.GetDimensions(width,height);
 if(width==1)return fallback;
 float2 uv=(ll+float2(180,-90))/float2(360,-180);
 float2 dx=ddx(uv),dy=ddy(uv);
 dx.x-=round(dx.x);
 dy.x-=round(dy.x);
 float3 rgb=earth.SampleGrad(linearS,uv,dx,dy).rgb;
 bool moon=patch.z==2;
 // Keep the warm surface palette without tinting the Martian polar caps.
 if(moon)rgb*=float3(.62,.63,.65);
 else{
   float ice=smoothstep(58,79,abs(ll.y))*smoothstep(.25,.7,rgb.g);
   float3 warm=rgb*float3(1.88,1.1,.64);
   // Compress bright slopes together so the red channel does not clip independently.
   warm/=1+.65*max(0.,warm.r-.52);
   rgb=lerp(warm,rgb,ice);
 }
 float2 degreesFromSite=degrees(local/(radius*float2(cos(radians(aerialOrigin.y)),-1)));
 float2 origin=moon?float2(-21.,12.)+float2(-.5,.5)/3600.:float2(76.,20.);
 float2 region=((aerialOrigin-origin)*float2(1,-1)+degreesFromSite)/(moon?3.:4.);
 float2 fine=degreesFromSite*(moon?3600.:11855.)/4096.+.5;
 float coverage=0;
 float band=surveyBand(photo,region,0,coverage);
 band=surveyBand(basin,fine,band,coverage);
 // The Viking mosaic includes broad shadows from a different sun angle.
 // Retain its regional hue but let CTX and live terrain normals supply relief.
 [branch] if(!moon && coverage>0){
   float3 base=earth.SampleLevel(linearS,uv,4).rgb*float3(1.88,1.1,.64);
   rgb=lerp(rgb,base,.84*coverage);
 }
 return saturate(rgb*exp2(band*1.55));
}
// Animated slope sample with continuous temporal wrap. Explicit gradients avoid
// reading derivatives across water/shore or quality branches.
// A stationary, periodic bend breaks up tiling without transporting ripples
// with the animated slopes of larger waves. Integer frequencies wrap at 180?.
float2 waterBend(float4 parent,float2 metres){
 float2 uv=parent.xy+metres*parent.z;
 return .040*sin(2*pi*(float2(3,-4)*uv.yx+uv))
       +.017*cos(2*pi*(float2(7,5)*uv-2*uv.yx));
}
float2 waveField(float4 tile,float2 metres,float2 dxMetres,float2 dyMetres,float2 warp){
 float2 u=tile.xy+metres*tile.z+warp;
 float slice=floor(tile.w);
 float2 dxUV=dxMetres*tile.z,dyUV=dyMetres*tile.z;
 float2 a=ripples.SampleGrad(repeatWater,float3(u,slice),dxUV,dyUV);
 float2 b=ripples.SampleGrad(repeatWater,float3(u,slice>=63?0:slice+1),dxUV,dyUV);
 return lerp(a,b,frac(tile.w))-.5;
}
static const uint treadBase=237+3*4096+33+37;
float treadCell(uint2 cell){
 uint k=cell.y*512+cell.x;
 uint4 bits=asuint(lighting[treadBase+1+(k>>6)]);
 return ((bits[(k>>4)&3]>>((k&15)*2))&3)/3.;
}
float treadDepth(float2 p){
 uint2 cell=(uint2)floor(p);
 float2 f=frac(p);
 return lerp(lerp(treadCell(cell),treadCell(cell+uint2(1,0)),f.x),
             lerp(treadCell(cell+uint2(0,1)),treadCell(cell+1),f.x),f.y);
}
float rand01(uint seed);
#include "terrain/station_cuts.hlsli"
// Fracture fields share one metre samples with the walking camera.
float frostHash(float2 p){
 // Adjacent cells must hash their shared corners identically. Distributing
 // the multiply over (i + 1) changes rounding and leaves seams in the noise.
 precise float3 scaled=p.xyx*float3(.1031,.11369,.13787);
 float3 a=frac(scaled);
 a+=dot(a,a.yzx+19.19);
 return frac((a.x+a.y)*a.z);
}
float frost(float2 p){
 float2 i=floor(p),f=frac(p);f=f*f*(3-2*f);
 return lerp(lerp(frostHash(i),frostHash(i+float2(1,0)),f.x),
             lerp(frostHash(i+float2(0,1)),frostHash(i+1),f.x),f.y);
}
// Analytic columns of dispersed ice grains. Evaluate only the portion in
// front of the first terrain intersection, in the same local frame as the eye.
float3 geysers(float3 color,float3 ray,float limit){
 if(lighting[224].z!=7||lighting[224].y!=2)return color;
 float3 cam=lighting[225].xyz+eyeOffset();
 float clock=lighting[225].w;
 float tau=0;
 [unroll]for(int i=0;i<4;i++){
   float z=i==0?112:i==1?136:i==2?325:460;
   float2 vent=float2(-72+.34*z,z)-(roamingSurface()?patch.xy:float2(0,0));
   float2 drift=float2(.06*sin(24*i+1),.08*cos(9*i));
   float base=iceHeight(vent)-1;
   float2 dir=ray.xz-drift*ray.y;
   float2 origin=cam.xz-vent-drift*(cam.y-base);
   float t=-dot(origin,dir)/max(.0001,dot(dir,dir));
   float h=cam.y+t*ray.y-base;
   if(t<0||h<0||h>1500)continue;
   float width=1.2+h*(.072+.025*i);
   float2 q=(origin+dir*t)/width;
   float turb=frost(float2(q.x+.25*q.y,h*.075-clock*1.9)+17*i);
   float profile=exp(-dot(q,q)*1.5);
   tau+=profile*(.45+.85*turb)*smoothstep(-width,width,limit-t)*exp(-h*.005)/(1+.015*h);
 }
 return lerp(color,float3(.72,.86,1.06)*(.27+.64*saturate(sun.y*4)+.35*pow(saturate(dot(ray,sun.xyz)),8)),1-exp(-tau));
}

float3 titanCanopy(float3 ray,float3 sky){
 float time=lighting[222].w-1;
 if(time<14 || ray.y<.05)return sky;
 float size=time<35?.51:.27;
 float2 xy=(ray.xz+float2(rightAxis.w,forwardAxis.w)/14)/ray.y;
 xy.x+=.033*sin(time*1.7);
 float r=length(xy)/size,angle=atan2(xy.y,xy.x);
 float rib=abs(sin(angle*12));
 if(r>1){
   float cord=(1-smoothstep(.003,.016,rib))*smoothstep(.11,.4,ray.y);
   return lerp(sky,float3(.09,.052,.03),cord*.72);
 }
 if(r<.13)return sky;
 float3 fabric=lerp(float3(.54,.21,.055),float3(.91,.7,.42),step(0,sin(angle*6)));
 return fabric*(.6+.32*rib+.12*r)*smoothstep(14,15,time);
}
float3 titanSky(float3 ray){
 float h=max(0.,lighting[225].y-lighting[ridgeBase+2].w);
 float3 lower=titanDiffuse(ray);
 float3 sky=lower;
 [branch]if(h>8000){
    float3 eye=float3(0,titanRadius+h,0)+eyeOffset();
    float3 high=titanColumn(eye,ray,systemSky(ray),1e20,1.);
    sky=lerp(lower,high,smoothstep(8000,72000,h));
 }
 return titanCanopy(ray,titanCloudSky(sky,ray,h,lighting[ridgeBase+2].yz));
}
float3 bodySurface(float3 n,float3 ray,float d,float4 site,float R);
float3 weatheredStone(Vertex i,float3 face){
 float2 st=siteCoord(i.local);
 float2 uv=st+float2(.41,-.82)*i.height;
 float rough=frost(uv*34)-.5;
 float wear=frost(uv*9)+.22*rough;
 float3 tint=lerp(float3(.74,.68,.61),float3(1.09,1.05,.99),saturate(.62*(i.recess-1)+.38*wear));
 uint material=(uint)lighting[2].z;
 if(material!=0){
    float3 mineral=geologyColor(i.recess-1,material,uv,face,length(i.pos));
    // Keep the authored site palette as the prevailing colour.
    tint*=lerp(1.,.65+min(1.,mineral*1.5),.54);
 }
 return tint*(.91+.13*saturate(face.y)+.16*rough);
}
// Sky reflection and the dark silhouette of the opposite bank. This runs
// instead of the terrain material and orbital atlas on flooded pixels.
float3 titanSea(float2 p,float2 st,float3 ray,float d,float daylight){
 float time=lighting[225].w;
 // Advect irregular wavelets along two oblique directions. The broad
 // swell bends both fields without tying their crests to the DEM axes.
 float2 wind=float2(.8,.6),crosswind=float2(-.6,.8);
 float2 uv=float2(dot(st,crosswind),dot(st,wind));
 float swell=(frost(uv*float2(.064,.139)-float2(.014,.063)*time)-.5)*(1-smoothstep(450,1700,d));
 float2 slope=wind*(.026*swell);
 [branch]if(d<360){
    float2 q=uv+float2(.94,-1.38)*swell;
    float a=frost(q*float2(.63,2.17)-float2(.019,.47)*time)-.5;
    float2 tilted=float2(dot(q,float2(.84,-.54)),dot(q,float2(.54,.84)));
    float b=frost(tilted*float2(1.27,3.31)-float2(.047,.58)*time+.46*a)-.5;
    slope+=(wind*(.041*a+.016*b)+crosswind*(.034*b-.009*a))*(1-smoothstep(55,360,d));
 }
 float3 normal=normalize(float3(slope.x,1,slope.y));
 float3 refl=reflect(ray,normal);
 float2 march=normalize(refl.xz+1e-6);
 float rim=-1;
 float level=titanPlane(p);
 [unroll]for(int k=0;k<5;k++){
    float s=24*exp2(k*1.62);
    rim=max(rim,(iceHeight(p+march*s)-level)/s);
 }
 float fres=.025+.86*pow(1-saturate(dot(normal,-ray)),4);
 float3 reflection=lerp(titanDiffuse(refl),float3(.185,.103,.061)*daylight,smoothstep(-.018,.018,rim-refl.y));
 return lerp(float3(.021,.014,.011)*daylight,reflection,fres)*(1+.085*swell)
        +float3(.42,.28,.15)*pow(saturate(dot(refl,sun.xyz)),320)*daylight;
}
float3 titanSediment(Vertex i,float2 st,float d,float bed,float daylight,float3 light){
 float2 p=i.local;
 float site=lighting[224].w;
 float3 ray=i.pos/max(.001,d);
 float extent=max(abs(st.x),abs(st.y));
 float authored=aerialOrigin.x==45?0:1-smoothstep(1100,1800,extent);
 float stain=.5;
 [branch]if(authored>0)stain=lerp(.5,roadLight.SampleLevel(linearS,(st+2048.5)/4096,0),authored);
 // Differencing inside one bilinear cell exposes constant slope bands.
 // One full texel on each side interpolates the node gradients instead.
 // Only filter lighting. Vertex heights and contact still sample the DEM.
 float2 delta=abs(p-lighting[225].xz);
 float spacing=lerp(8.,64.,widePageWeight(p,max(delta.x,delta.y)));
 float footprint=lerp(spacing,1.,authored);
 float2 e=float2(max(footprint,clamp(d*.0025,1,64)),0);
 float3 n=normalize(float3(iceHeight(p-e)-iceHeight(p+e),2*e.x,iceHeight(p-e.yx)-iceHeight(p+e.yx)));
 // Long streaks of organic fines collect between pale bars of ice
 // gravel. Fade the two finer scales before they alias in motion.
 float2 along=float2(st.x+.25*st.y,st.y-.25*st.x);
 float deposit=(frost(along*float2(.44,.12))-.5)*(1-smoothstep(240,930,d));
 float grain=.5;
 [branch]if(d<96){
   grain+=.65*(frost(st*2)-.5)*(1-smoothstep(20,96,d))
         +.35*(frost(st*21)-.5)*(1-smoothstep(4,16,d));
 }
 float exposure=saturate(stain+.23*deposit+.53*(1-n.y));
 float3 sand=lerp(float3(.102,.049,.029),float3(.67,.422,.225),exposure);
 if(site==2&&authored>0){
   float ripple=sin(43*(st.y+.18*st.x)+4*frost(st*.8));
   sand*=lerp(1,.53+.38*stain+.085*ripple*(1-smoothstep(4,17,d)),authored);
 }
 float3 sandDetail=1;
 siteGrain(i,sandDetail,n,.62);
 float visible=siteVisibility(p,i.height);
 float3 color=sand*(.69+.6*grain)*(.38+.17*n.y+.57*saturate(dot(n,light))*objectVisibility(i.pos+eyeOffset(),n)*visible)*daylight;
 if(site==2){
   float slope=dot(n,normalize(float3(.14,.16,.96)));
   color*=lerp(1,.72+.7*smoothstep(-.12,.52,slope),authored);
 }
 // Match the same body-fixed atlas and relief as the orbital view.
 float mapMix=1-authored*(1-smoothstep(1200,8500,d));
 [branch]if(mapMix>0){
    float4 sphere=lighting[ridgeBase+2];
    float2 q=p-lighting[225].xz;
    float3 radial=normalize(float3(q.x,sphere.x+i.height,q.y));
    float3 mapped=bodySurface(radial,ray,d,sphere,sphere.x);
    float slope=clamp(.86+.14*n.y+1.8*dot(n.xz,light.xz),.54,1.46);
    color=lerp(color,mapped*slope*(.69+.62*grain+.19*deposit)*lerp(.62,1,visible),mapMix);
 }
 // Pale beds and dark sediment seams follow the canyon walls.
 if(site==3 && cellFraction!=0){
    float2 cliff=float2(st.x+.37*st.y,st.y-.28*st.x);
    float fault=frost(cliff*.017)+.42*frost(cliff*.064);
    float strata=i.height*.164+5.8*frost(st*.009)+1.4*fault;
    float lens=frost(float2(cliff.x*.009+cliff.y*.007,strata*.32));
    float face=smoothstep(.07,.48,1-n.y)*(1-smoothstep(850,2650,d));
    float band=smoothstep(.48,.91,lens+.12*sin(strata));
    color*=lerp(1.,.76+.27*fault+.24*band,face);
 }
 color*=sandDetail;
 if(titanBasin(p)){
   float bank=bed-titanPlane(p)+.34*deposit;
   float wet=1-smoothstep(.08,1.42,bank);
   float crust=1-smoothstep(.03,.53,abs(bank-1.74));
   color*=1-.53*wet+.27*crust;
 }
 if(site==1&&d<24)color*=stoneLight(p,n,true);
 return color;
}
float3 titanGround(Vertex i){
 float3 ray=normalize(i.pos);
 float d=length(i.pos);
 float2 p=i.local;
 float site=lighting[224].w;
 float3 haze=titanDiffuse(ray);
 float altitude=max(0.,lighting[225].y-lighting[ridgeBase+2].w);
 bool air=lighting[airBase+12].y==0;
 float2 st=siteCoord(p);
 float bed=titanBasin(p)?iceHeight(p):i.height;
 float daylight=titanDaylight();
 float3 light=normalize(sun.xyz+float3(0,.28,0));
 float3 color;
 // Beyond the fine page use the rasterized face and Fresnel sky.
 // Blend before dropping the five reflection taps and local shadow work.
 bool liquid=titanLiquid(p,bed);
 float distant=air?smoothstep(2200,3600,d):0;
 float3 farColor=0;
 float3 faceCross=cross(ddx(i.pos),ddy(i.pos));
 [branch]if(distant>0){
    float3 slope=faceCross*rsqrt(max(1e-14,dot(faceCross,faceCross)));
    slope*=sign(slope.y);
    float3 bank=float3(.40,.245,.135)*daylight*(.47+.5*saturate(dot(slope,light)));
    float fres=.025+.80*pow(saturate(1+ray.y),4);
    float3 sea=lerp(float3(.021,.014,.011)*daylight,titanDiffuse(float3(ray.x,-ray.y,ray.z)),fres);
    farColor=liquid?sea:bank;
 }
 [branch]if(distant>=1){
   color=farColor;
 }else if(liquid){
   color=titanSea(p,st,ray,d,daylight);
 }else if(site==1&&i.recess>0){
   // Sediment coats buried flanks. Exposed ice catches diffuse light
   // from the whole sky, with a broad sheen along grazing edges.
   float3 face=normalize(i.unit);
   float top=saturate(face.y);
   float3 ice=lerp(float3(.235,.119,.061),float3(.64,.443,.257),smoothstep(.02,.68,top));
   float sheen=1-saturate(dot(face,-ray));
   float visible=siteVisibility(p,i.height)*objectVisibility(i.pos+eyeOffset(),face);
   color=daylight*(ice*weatheredStone(i,face)*(.37+.28*top+.45*saturate(dot(face,light))*visible)
                  +float3(.12,.082,.046)*sheen*sheen*top);
 }else{
   color=titanSediment(i,st,d,bed,daylight,light);
 }
 if(lighting[airBase+12].y>0)return color;
 [branch]if(distant<1)color=lerp(color*titanCloudLight(i.pos+eyeOffset(),lighting[ridgeBase+2].yz),farColor,distant);
 // Only the outer margin of the streamed mesh meets the sky. At
 // ground level less than 0.5% red transmission remains there.
 float extent=max(abs(i.pos.x),abs(i.pos.z));
 float margin=max(smoothstep(20500,26500,extent),smoothstep(8500,26000,altitude));
 [branch]if(margin>0)haze=lerp(haze,titanSky(ray),margin);
 return titanLocalAirFromHaze(color,ray,d,altitude,haze);
}
#include "space/regional_material.hlsli"
#include "space/mercury.hlsli"
#include "space/geology.hlsli"
// Blend elevations once, before depth testing. A color blend with a
// second ray intersection lets the far wall show through the crater rim.
float mercuryMeshHeight(float2 p){
 float2 q=p-lighting[225].xz;
 float edge=max(abs(p.x),abs(p.y));
 [branch]if(edge<=24500)return iceHeight(p);
 float4 site=lighting[ridgeBase+2];
 float R=site.x;
 float r2=dot(q,q);
 float y=sqrt(max(1.,R*R-r2));
 float2 uv=mercuryUV(float3(q.x,y,q.y)/R,site.yz);
 float h=mercuryElevation(uv,0);
 float outer=h-lighting[222].z+(h*h-r2)/(sqrt(max(1.,(R+h)*(R+h)-r2))+R+h);
 return lerp(iceHeight(p),outer,smoothstep(24500,32000,edge));
}
float3 mercuryGround(Vertex i){
 float2 p=i.local;
 float d=length(i.pos);
 float3 ray=normalize(i.pos);
 float stepM=clamp(.004*d,1.,48.);
 if(mercurySurveyEnabled()){
    // A short difference inside a bilinear cell reveals its constant
    // slope. Span a source texel on either side to blend node gradients.
    float2 at=siteCoord(p),delta=abs(p-lighting[225].xz);
    float extent=max(abs(at.x),abs(at.y));
    float spacing=lerp(8.,64.,widePageWeight(p,max(delta.x,delta.y)));
    if(cellFraction!=0){
       // The 8 m contact page is itself sampled from the 32 m field.
       float regional=(cellFraction==2?1:smoothstep(1900,3600,extent))*(1-smoothstep(24500,31500,extent));
       spacing=lerp(spacing,32.,regional);
    }
    if(aerialOrigin.x!=45)
       spacing=lerp(1.,spacing,smoothstep(1100,1800,cellFraction==2?length(at):extent));
    stepM=max(spacing,min(.007*d,150.));
 }
 float2 e=float2(stepM,0);
 float3 n=normalize(float3(iceHeight(p-e)-iceHeight(p+e),2*stepM,iceHeight(p-e.yx)-iceHeight(p+e.yx)));
 [branch]if(lighting[221].w==-1 && max(abs(p.x),abs(p.y))>24000){
    e.x=lerp(stepM,760.,smoothstep(24500,34000,max(abs(p.x),abs(p.y))));
    n=normalize(float3(mercuryMeshHeight(p-e)-mercuryMeshHeight(p+e),2*e.x,
                       mercuryMeshHeight(p-e.yx)-mercuryMeshHeight(p+e.yx)));
 }
 float mask=roadLight.SampleLevel(linearS,(clamp(siteCoord(p),-2047,2047)+2048.5)/4096,0);
 float2 stable=siteCoord(p);
 Geology geo=geology(stable,geologySpan(stable));
 float m=lerp(mask,.42,smoothstep(1450,2000,max(abs(siteCoord(p).x),abs(siteCoord(p).y))));
 float frostArea=lighting[224].w==-2?smoothstep(.57,.9,m):0;
 float3 albedo=lerp(float3(.29,.268,.252)*(.55+1.05*m),float3(.53,.58,.65),frostArea);
 float3 variation=regolithVariation(geo,frostArea);
 albedo*=variation;
 float shade=1;
 [branch]if(d<36000)shade=objectVisibility(i.pos+eyeOffset(),n)*mercuryShadow(p,max(i.height,iceHeight(p)),min(60.,d*.001));
 [branch]if(mercurySurveyEnabled()){
    float2 delta=p-lighting[225].xz;
    float h=i.height+lighting[222].z+dot(delta,delta)/(2*2439700.);
    float3 radial=normalize(float3(delta.x,2439700.+h,delta.y));
    float2 uv=mercuryUV(radial,lighting[ridgeBase+2].yz);
    float3 mat=mercuryMaterial(uv,d,h,n);
    if(lighting[221].z>=2)return mat;
    mat*=lerp(1,.84+.37*m,1-smoothstep(350,1500,d));
    mat*=variation;
    n=geoNormal(n,geo,.68);
    if(i.recess>0){
        n=normalize(i.unit);
        if(dot(n,ray)>0)n=-n;
        mat*=weatheredStone(i,n)*(.52+.23*(i.recess-1));
    }else if(d<34)mat*=stoneLight(p,n,false);
    if(lighting[221].z==1)return mat;
    siteGrain(i,mat,n,.84);
    return mat*(mercuryLight(n,ray,shade)+artificial(i.pos+eyeOffset(),n));
 }
 n=geoNormal(n,geo,.68);
 siteGrain(i,albedo,n,.84);
 float3 bounce=lerp(float3(.009,.009,.012),float3(.085,.087,.104),smoothstep(-.04,.04,sun.y));
 float3 lit=albedo*(bounce*(.5+.5*n.y)+shade*1.8*saturate(dot(n,sun.xyz)));
 if(i.recess>0){
   float3 face=normalize(i.unit);
   if(dot(face,ray)>0)face=-face;
   lit=albedo*weatheredStone(i,face)*(.47+.23*(i.recess-1))*(bounce*(.62+.38*face.y)+shade*1.84*saturate(dot(face,sun.xyz)));
 }else if(d<34){
   lit*=stoneLight(p,n,false);
 }
 return lit+albedo*artificial(i.pos+eyeOffset(),n);
}
float3 mercurySky(float3 ray){
 return vacuumSun(ray,max(length(ddx(ray)),length(ddy(ray))));
}
// Register the orbital mosaic to the physical hit point, even when the
// local terrain protrudes above the mathematical sphere.
float3 bodySurface(float3 n,float3 ray,float d,float4 site,float R){
   float kind=lighting[224].w;
   float3 color;
   float s=sin(site.y),c=cos(site.y);
   float2 uv=float2(frac(.5+(site.z+atan2(n.x,n.y*c-n.z*s))/6.2831853),
                    .5-asin(clamp(n.y*s+n.z*c,-1,1))/3.14159265);
   uint w,height;distantMoon.GetDimensions(w,height);
   float lod=log2(max(1.,w*d/(6283*R*max(.03,-dot(n,ray)))));
   float3 albedo=distantMoon.SampleLevel(linearS,uv,lod).rgb;
   float mu=dot(n,sun.xyz);
   float lit=sun.w<0?0:pow(saturate(mu),.78);
   if(kind>=1&&kind<=3){
      // Surface atlas alpha stores 12 metres per step. Central differences
      // use the same interpolated survey as the streamed elevation pages.
      float2 t=exp2(clamp(lod,0,7))/float2(w,height);
      uv.y=clamp(uv.y,1.5*t.y,1-1.5*t.y);
      float ew=distantMoon.SampleLevel(linearS,uv+float2(t.x,0),lod).a-distantMoon.SampleLevel(linearS,uv-float2(t.x,0),lod).a;
      float ns=distantMoon.SampleLevel(linearS,uv-float2(0,t.y),lod).a-distantMoon.SampleLevel(linearS,uv+float2(0,t.y),lod).a;
      float3 east=cross(float3(0,s,c),n);
      float parallel=max(.12,length(east));
      east/=parallel;
      float3 grade=ew*east/parallel+ns*cross(n,east);
      float slope=clamp(1-12*3060*dot(grade,sun.xyz)/(12.56637*R*t.x),.52,1.55);
      albedo=lerp(float3(.115,.059,.031),float3(.61,.365,.184),saturate(1.45*albedo.r))*slope;
      float distantLit=sun.w<0?0:pow(saturate(mu),.65);
      lit=lerp(max(0.,(titanDaylight()-.018)/1.45),distantLit,smoothstep(12000,65000,d));
   }
   float3 indirect=.018;
   [branch]if(kind==0||kind==5||kind==6)indirect=satelliteFill(ray*d+eyeOffset(),n,n,.018);
   color=albedo*(indirect+1.45*lit);
   // Rotate from the observer basis into the body frame before sampling.
   // The origin must not move with a streamed page or either stereo eye.
   [branch]if(d<175000){
     float l=sin(site.z),m=cos(site.z);
     float u=n.y*c-n.z*s;
     float3 fixedPos=R*float3(u*m-n.x*l,u*l+n.x*m,n.y*s+n.z*c);
     float2 q=float2(dot(fixedPos,float3(.81,.43,-.37)),dot(fixedPos,float3(-.17,.82,.63)));
     bool enc=kind==0&&lighting[224].z==7;
     q*=enc?.00052:.00086;
     float warp=frost(q*.36)+.27*frost(q*1.1);
     float detail=frost(q*3.2+warp)-.5;
     float3 tint=albedo;
     if(kind==0){
        if(enc){
           float fissure=abs(frost(q*float2(.55,3)+warp*.45)-.5);
           tint*=float3(.91,1,1.1)*(1-.31*(1-smoothstep(.01,.105,fissure))+.19*detail);
        }else{
           float seam=abs(frost(q*.43+warp*.17)-.5);
           tint=lerp(tint,tint*float3(.73,.43,.32),1-smoothstep(.005,.028,seam));
           tint*=1+.23*detail+.19*(1-smoothstep(.003,.016,abs(seam-.041)));
        }
     }else if(kind>=1&&kind<=3){
        // Break up the infrared map between survey texels with nested,
        // body-fixed drainage and sediment patterns. Filter at grazing angles.
        float2 basin=q*.095;
        float2 bend=float2(frost(basin),frost(basin+31.73))-.5;
        float2 folded=q*.42+2.1*bend+.32*warp;
        float ridge=frost(folded)+.32*frost(folded*2.57)+.11*detail;
        // Broad sediment variation with broken tributaries, avoiding
        // closed contour lines around every noise maximum.
        float drainage=abs(ridge-.61);
        float strength=(1-smoothstep(48000,157000,d))*smoothstep(.38,.83,warp);
        float bank=frost(folded*1.6+float2(.11,.08))-frost(folded*1.6-float2(.11,.08));
        tint*=1+.40*(ridge-.66)+.22*(warp-.635)-.22*(1-smoothstep(.012,.13,drainage))*strength
                 +.62*bank+.32*detail*(1-smoothstep(15000,72000,d));
     }else tint*=1+.29*detail;
     color=lerp(tint*(indirect+1.45*lit),color,smoothstep(26000,175000,d));
   }
   return color;
}
float3 iceColor(Vertex i){
 float2 p=i.local;
 float range=length(i.pos);
 float footprint=1+30*smoothstep(180,2500,range)+36*smoothstep(3500,15000,range);
 float2 dx=float2(footprint,0);
 float slopeX=(iceHeight(p+dx)-iceHeight(p-dx))/footprint;
 float slopeZ=(iceHeight(p+dx.yx)-iceHeight(p-dx.yx))/footprint;
 float2 st=siteCoord(p);
 float stain=roadLight.SampleLevel(linearS,(clamp(st,-2047,2047)+2048.5)/4096,0);
 if(roamingSurface())stain=lerp(stain,.36+.16*frost(float2(st.x+.37*st.y,st.y-.37*st.x)*.005),smoothstep(1200,1950,max(abs(st.x),abs(st.y))));
 float2 uv=float2(st.x+.36*st.y,st.y-.36*st.x);
 float span=geologySpan(st);
 Geology geo=geology(st,span);
 float ridge=abs(frost(uv*float2(.6,2.6)+.7*frost(st*.85))-.5);
 float cracks=(1-smoothstep(.012,.09,span))*(1-smoothstep(.007,.038,ridge))*(1-smoothstep(12,48,range));
 float3 n=geoNormal(normalize(float3(-slopeX,2,-slopeZ)),geo,.78);
 float3 dirt=lighting[224].z==7?float3(.095,.21,.31):float3(.33,.111,.049);
 float3 albedo=lerp(float3(.77,.86,.96),dirt,smoothstep(.12,.72,stain));
 // Ice worn smooth in fractures and frost on the gentler flanks.
 float fresh=smoothstep(.77,1,n.y+.32*geo.province-.19*stain);
 albedo=lerp(albedo,float3(.81,.91,1.),.22*fresh);
 albedo*=(.91+.23*geo.province+.24*geo.chips+.39*geo.grain)*(1-.34*cracks);
 if(lighting[2].z>0 && range<34){
    if(i.recess>0){
       n=normalize(i.unit);
       albedo*=weatheredStone(i,n)*(.69+.23*(i.recess-1));
    }else albedo*=stoneLight(p,n,false);
 }
 siteGrain(i,albedo,n,lerp(.46,.21,fresh)*(1-.65*cracks));
 float shadow=sun.y>0 && sun.w>=0?lerp(siteVisibility(p,i.height),1,smoothstep(1400,2000,range)):0;
 float3 halfDir=normalize(sun.xyz-normalize(i.pos));
 float spec=pow(saturate(dot(halfDir,n)),lerp(78.,28.,fresh))*lerp(.32,.075,fresh);
 float3 pointM=i.pos+eyeOffset();
 float3 light=satelliteFill(pointM,float3(0,1,0),n,float3(.066,.093,.14)*(.6+.4*n.y));
 [branch]if(lighting[0].x>0)light+=artificial(pointM,n);
 shadow*=objectVisibility(i.pos+eyeOffset(),n);
 float3 color=albedo*light+shadow*(albedo*1.64+spec)*saturate(dot(n,sun.xyz));
 // Soft highlight rolloff keeps bright frost ridges visible in daylight.
 float peak=max(color.r,max(color.g,color.b));
 color*=1/(1+.76*max(0.,peak-.72));
 if(range>1300){
    float4 site=lighting[ridgeBase+2];
    float2 delta=p-lighting[225].xz;
    float3 radial=normalize(float3(delta.x,site.x+i.height,delta.y));
    float3 mapped=bodySurface(radial,normalize(i.pos),range,site,site.x);
    color=lerp(color,mapped*(.72+.58*saturate(dot(n,sun.xyz))),.83*smoothstep(1300,5400,range));
 }
 return geysers(color,normalize(i.pos),range);
}
// The same site-centred tangent basis is used for the ground and orbital shell.
// Compute the quadratic in metres without subtracting two squared planet radii.
#include "space/venus.hlsli"
#include "space/pele.hlsli"
float3 siteBackdrop(float3 ray){
 float kind=lighting[224].w;
 if(kind>=1&&kind<=3&&lighting[airBase+12].y==0)return titanSky(ray);
 float4 site=lighting[ridgeBase+2];
 float3 cam=lighting[225].xyz+eyeOffset();
 float h=max(.1,cam.y-site.w);
 float R=site.x;
 [branch]if(kind<0 && mercurySurveyEnabled())
    return mercuryBackdrop(ray,site,cam,mercurySky(ray));
 [branch]if(kind==4)return venusSky(ray,sun.xyz,site.yz,venusAltitude(),h,mercurySky(ray));
 float3 eye=float3(eyeOffset().x,R+h,eyeOffset().z);
 float b=dot(ray,eye);
 float disc=b*b-h*(2*R+h)-dot(eye.xz,eye.xz);
 float3 color;
 [branch]if(disc>0&&b<0){
   float d=(h*(2*R+h)+dot(eye.xz,eye.xz))/(-b+sqrt(disc));
   float3 n=normalize(eye+d*ray);
   color=bodySurface(n,ray,d,site,R);
   [branch]if(kind==5)color=pelePlume(color,ray,d);
 }else if(kind<0)color=mercurySky(ray);
 else if(kind==5)color=pelePlume(systemSky(ray),ray,1e6);
 else color=geysers(systemSky(ray),ray,1e6);
 return color;
}
float3 ioGround(Vertex i){
 float2 p=i.local;
 float2 dx=float2(clamp(length(i.pos)*.007,1.,55.),0);
 float3 n=normalize(float3(iceHeight(p-dx)-iceHeight(p+dx),2*dx.x,iceHeight(p-dx.yx)-iceHeight(p+dx.yx)));
 float2 st=siteCoord(p);
 float stain=roadLight.SampleLevel(linearS,(clamp(st,-2047,2047)+2048.5)/4096,0);
 if(roamingSurface())stain=lerp(stain,.33+.3*frost(st*.014),smoothstep(1200,1950,max(abs(st.x),abs(st.y))));
 float d=length(i.pos);
 float span=geologySpan(st);
 Geology geo=geology(st,span);
 n=geoNormal(n,geo,1.15);
 // Broad folded sulfur seams. Fade the stratum where its angular
 // frequency exceeds the pixel footprint on steep slopes.
 float layer=i.height*1.6+geo.province*4+geo.chips*1.8;
 float bands=sin(layer)*(1-smoothstep(.7,2.8,fwidth(layer)));
 float3 albedo=lerp(float3(.047,.03,.037),lerp(float3(.76,.40,.078),float3(.95,.87,.56),smoothstep(.5,.92,stain)),smoothstep(.11,.52,stain));
 float basalt=1-smoothstep(.1,.49,stain+.13*geo.province);
 albedo*=.87+.26*geo.province+.30*geo.chips+.43*geo.grain+.10*bands;
 albedo*=lerp(float3(1.03,.96,.86),float3(.91,.84,.93),basalt);
 if(lighting[2].z>0 && d<34){
    if(i.recess>0){
       n=normalize(i.unit);
       albedo*=weatheredStone(i,n)*(.62+.36*(i.recess-1));
    }else albedo*=stoneLight(p,n,false);
 }
 siteGrain(i,albedo,n,.56+.29*basalt);
 float direct=sun.w<0||sun.y<=0?0:saturate(dot(n,sun.xyz))*siteVisibility(p,i.height)*objectVisibility(i.pos+eyeOffset(),n);
 float3 fill=satelliteFill(i.pos+eyeOffset(),float3(0,1,0),n,.047);
 float3 color=albedo*(fill+1.57*direct);
 color+=albedo*artificial(i.pos+eyeOffset(),n);
 color=peleLava(color,st,i.height,n,span);
 return pelePlume(color,normalize(i.pos),d);
}
float3 siteGround(Vertex i){
 float k=lighting[224].w;
 bool titan=k>=1&&k<=3;
 if(titan&&lighting[airBase+12].y==0)return titanGround(i);
 float extent=length(i.local-lighting[225].xz);
 float alt=lighting[225].y-lighting[ridgeBase+2].w;
 float blend=max(smoothstep(16500,30600,extent),smoothstep(6800,26000,alt));
 if(k<0 && lighting[221].w==-1)blend=smoothstep(6800,26000,alt);
 float3 farColor=0;
 [branch]if(blend>0)farColor=siteBackdrop(normalize(i.pos));
 [branch]if(blend>=1)return farColor;
 float3 local;
 [branch]if(titan)local=titanGround(i);
 else if(k<0)local=mercuryGround(i);
 else if(k==6){
   float4 site=lighting[ridgeBase+2];
   float2 q=i.local-lighting[225].xz;
   float3 radial=normalize(float3(q.x,site.x+i.height,q.y));
   float3 ray=normalize(i.pos);
   float d=length(i.pos);
   float2 e=float2(clamp(.009*d,3,64),0);
   float2 p=i.local;
   float3 n=normalize(float3(iceHeight(p-e)-iceHeight(p+e),2*e.x,iceHeight(p-e.yx)-iceHeight(p+e.yx)));
   float3 map=bodySurface(radial,ray,d,site,site.x);
   // Colour comes from the current moon. Satellite relief is independent
   // of photographic brightness, which may contain baked illumination.
   float bodyId=lighting[224].z+lighting[224].y;
   float3 regolith=bodyId==5?float3(.27,.24,.22):bodyId==6?float3(.126,.104,.09):
     bodyId==8?float3(.49,.475,.45):bodyId==10?float3(.58,.62,.67):
     bodyId==11?float3(.41,.44,.49):float3(.44,.425,.41);
   float2 ll=float2(frac(.5+site.z/6.2831853),.5-site.y/3.14159265);
   regolith*=.78+.54*distantMoon.SampleLevel(linearS,ll,2).rgb;
   if(i.recess>0){
      n=normalize(i.unit);
      if(dot(n,ray)>0)n=-n;
      regolith*=weatheredStone(i,n)*(.5+.14*(i.recess-1));
   }
   float2 st=siteCoord(p);
   float span=geologySpan(st);
   Geology geo=geology(st,span);
   regolith=frostDeposit(bodyId,regolith,n,geo,st,span);
   if(i.recess==0)n=geoNormal(n,geo,.84);
   siteGrain(i,regolith,n,.45);
   if(i.recess==0&&d<34){
      regolith*=stoneLight(p,n,false);
   }
   float visible=sun.w<0||dot(sun.xyz,radial)<=0?0:objectVisibility(i.pos+eyeOffset(),n)*siteVisibility(p,i.height);
   float beam=visible*saturate(dot(n,sun.xyz));
   float3 fill=satelliteFill(i.pos+eyeOffset(),radial,n,.043);
   local=regolith*(fill+1.6*beam+artificial(i.pos+eyeOffset(),n));
   local=lerp(local,map*(.66+.73*beam),.85*smoothstep(120,6500,d));
 }else if(k==4)local=venusGround(i);
 else if(k==5)local=ioGround(i);
 else local=iceColor(i);
 return lerp(local,farColor,blend);
}
#ifdef EARTH_SHARED
#include "terrain/earth_tiles.hlsli"
#endif
float4 psTerrain(Vertex i):SV_Target{
 [branch]if(lighting[228].w==44)return display(siteGround(i));
 float3 ray=normalize(i.pos);
 float3 distant=0;
 float transition=smoothstep(5*radius,12*radius,geo.z);
 [branch]if(transition>0)
   distant=globe(ray,int(patch.z)-1,max(length(ddx(ray)),length(ddy(ray))),0).rgb;
 float3 n;
 if(patch.z>1){
   if(patch.z==3 && aerialOrigin.x!=0){
      float2 p=i.local*.998868;
      if((abs(p.x)<3.22 && abs(p.y-25)<10.26) ||
         (abs(abs(p.x)-72)<3.22 && abs(p.y)<10.26))discard;
   }
   // Opening in the regolith under the sealed ground-floor stair shaft.
   if(patch.z==2 && aerialOrigin.x!=0 && ((abs(i.local.x)<2.21 && abs(i.local.y-1)<4.02) || stationCut(i.local)))discard;
   float3 surface=normalize(i.pos+float3(0,radius+geo.z,0));
   // Compute normals from the source elevation footprint to avoid visible
   // per-triangle steps in these lower-resolution elevation products.
   float eyeLon=geo.x+(geo.z<90000?(cellFraction&65535)/1073741824.:0);
   float2 ll=float2(eyeLon,0)+degrees(float2(atan2(i.unit.x,i.unit.y),atan2(i.unit.z,length(i.unit.xy))));
   float stepDeg=aerialOrigin.x==0?1./16:lerp(lerp(1./40,1./240,weight(planetUV(ll))),1./sitePPD(),weight(siteUV(ll)));
   float2 delta=float2(stepDeg,0);
   float sx=planetHeight(ll+delta)-planetHeight(ll-delta);
   float sy=planetHeight(ll+delta.yx)-planetHeight(ll-delta.yx);
   float3 east=normalize(cross(surface,float3(0,sin(radians(geo.y)),cos(radians(geo.y)))+float3(.000001,0,0)));
   float3 north=cross(east,surface);
   n=normalize(surface-(east*sx/max(.002,length(i.unit.xy))+north*sy)*(32767./(2*radius*radians(stepDeg))));
   // Use the rendered relief for near-field lighting, including the survey blend.
   float3 facet=cross(ddx(i.pos),ddy(i.pos));
   float2 duv=abs(deltaSurveyUV(ll)-.5);
   float extent=length(i.local-lighting[225].xz);
   float influence=1-smoothstep(2900,3072,extent);
   if(patch.z==3)influence=max(influence,1-smoothstep(.47,.495,max(duv.x,duv.y)));
   influence*=1-smoothstep(350,1700,length(i.pos));
   if(influence>0 && dot(facet,facet)>1e-18){
      facet=normalize(facet)*sign(dot(facet,surface));
      n=normalize(lerp(n,facet,influence));
   }
   float solar=dot(surface,sun.xyz);
   float day=planetDay(solar);
   float level=saturate(.5+i.height/15000.);
   float3 albedo=patch.z==2?lerp(float3(.14,.14,.15),float3(.65,.64,.62),level):
       lerp(float3(.24,.068,.031),float3(.75,.32,.12),level);
   albedo=orbitalColor(ll,i.local,albedo);
   // Stable surface variation over the graded pads, filtered out with distance.
   float range=length(i.pos);
   [branch] if(range<4200)albedo*=1+.32*soilDetail(mul(float2x2(.8,-.6,.6,.8),i.local)*.07,range*.075)+.45*soilDetail(i.local,range);
   albedo=geologicalGround(albedo,i.local,range,(uint)lighting[2].z);
   // Thin bedding exposed on steep Martian slopes. Filter in height space.
   float bedWidth=fwidth(i.height);
   float exposed=smoothstep(.012,.064,1-dot(n,surface));
   if(patch.z!=2){
      float phase=i.height*3.6+.45*sin(i.local.x*.032+i.local.y*.017);
      float bands=cos(phase)*(1-smoothstep(.24,.86,bedWidth));
      albedo*=lerp(float3(1,1,1),float3(1.13,1.06,.94)+.14*bands,exposed);
   }else{
      albedo*=1-.21*exposed;
      // The survey defines the crater profile. Add filtered ejecta and
      // regolith relief only in the fixed local chart, before tire tracks.
      float span=geologySpan(i.local);
      [branch]if(aerialOrigin.x!=0 && range<2200){
         Geology soil=geology(i.local,span);
         float blend=(1-smoothstep(600,2200,range))*influence;
         float2 slope=soil.slope*blend*.58;
         n=normalize(n-east*slope.x-north*slope.y);
         albedo*=lerp(1,regolithVariation(soil,0),.6*blend);
      }
   }
   // Resolve stony regolith only when the projected footprint supports it.
   float footprint=max(length(ddx(i.local)),length(ddy(i.local)));
   [branch] if(influence>0 && range<35 && footprint<.08 && (lighting[2].z==1 || lighting[2].z==2) && hasGroundScans()){
      float amount=(1-smoothstep(12.,35.,range))*(1-smoothstep(.016,.08,footprint))*influence;
      scannedFloor(albedo,n,east,north,i.local/3.1,ddx(i.local)/3.1,ddy(i.local)/3.1,2,amount);
   }
   // Outside survey coverage the fixed tangent origin can be thousands of
   // kilometres away. Use the split global chart for sub-metre precision.
   [branch]if(range<36 && lighting[2].z>0){
      float fill=lighting[2].z<=2?1-influence:.6;
      float polar=smoothstep(60.,65.,abs(geo.y));
      // Integer repeats per 64 cells, approximately 2.7 m per texture.
      float2 period=patch.z==2?float2(1.5,44./24.):float2(3.,87./24.);
      if(polar<1 && fill>0)
         mineralGrain(albedo,n,floorCells(i.deltaLL)*period,range,fill*(1-polar),east,north);
      if(polar>0 && fill>0){
         float4 chart=bodies[4];
         float2x2 axes=float2x2(chart.z,-chart.w*sign(geo.y),chart.w,chart.z*sign(geo.y));
         float2 metres=(i.pos+eyeOffset()).xz*(radius/(radius+i.height));
         mineralGrain(albedo,n,chart.xy+mul(axes,metres),range,fill*polar,
                      east*axes[0].x+north*axes[0].y,east*axes[1].x+north*axes[1].y);
      }
   }
   [branch] if(range<65 && footprint<.14){
     float2 uv=mul(float2x2(.8,-.6,.6,.8),i.local);
     float3 variation=0;
     [unroll] for(int layer=0;layer<3;layer++){
        float pitch=layer==0?.29:layer==1?.091:.028;
        float2 p=uv/pitch;
        int2 cell=(int2)floor(p);
        uint seed=asuint(cell.x)*73856093u^asuint(cell.y)*19349663u;
        float2 q=frac(p)-.5+.56*(float2(rand01(seed+3),rand01(seed+4))-.5);
        float size=.045+.16*rand01(seed+7);
        float2 stone=q/size;
        float fade=(1-smoothstep(.055,.48,footprint/pitch))*(1-smoothstep(36,65,range));
        float weight=fade*(1-smoothstep(.42,1,dot(stone,stone)))*step(.43,rand01(seed+1));
        variation+=weight*float3(stone*.72,rand01(seed+2)-.62);
        uv=mul(float2x2(.6,.8,-.8,.6),uv);
     }
     albedo*=1+variation.z*.72;
     n=normalize(n+east*variation.x+north*variation.y);
   }
   float4 track=lighting[treadBase];
   float2 coord=track.xy+(i.pos+eyeOffset()).xz*20;
   [branch] if(track.z>0 && all(abs(coord-256)<232)){
     float amount=treadDepth(coord)*(1-smoothstep(168,232,max(abs(coord.x-256),abs(coord.y-256))));
     albedo*=1-.42*amount;
     n=normalize(n+.17*amount*(east*(treadDepth(coord+float2(1,0))-amount)+north*(treadDepth(coord+float2(0,1))-amount)));
   }
   float ambient=planetFill(solar);
   float3 indirect=day*ambient;
   if(range<5000)indirect=lerp(diffuseEnvironment(n,day,day*ambient),indirect,smoothstep(2000,5000,range));
   float3 lit=albedo*(indirect+day*.95*saturate(dot(n,sun.xyz))*visibility(i.pos+eyeOffset(),n)+artificial(i.pos+eyeOffset(),n));
   // Light falling on the apron is independent of optical bloom.
   [branch] if(patch.z==2 && abs(i.local.x)<12 && abs(i.local.y+25)<15){
      float2 p=float2(abs(i.local.x),i.local.y);
      float2 d=p-float2(2.56,clamp(round((p.y+19)*.5),-8.,0.)*2-19);
      float2 door=p-float2(0,-18);
      lit+=albedo*(float3(.015,.23,.32)*exp(-2.6*dot(d,d))+
         float3(.43,.36,.27)*exp(-.064*dot(door,door)));
   }
   if(patch.z==3)lit=marsAir(lit*(1-.34*lighting[irisBase+3].z),range,day,i.height,-dot(surface,ray),dot(ray,sun.xyz));
   return display(lerp(lit,distant,transition));
 }
 // Interpolate directions across the pole instead of discontinuous longitudes.
 float eyeLon=geo.x+(geo.z<90000?(cellFraction&65535)/1073741824.:0);
 float2 ll=float2(eyeLon,0)+degrees(float2(atan2(i.unit.x,i.unit.y),atan2(i.unit.z,length(i.unit.xy))));
 float2 uv=(ll+float2(180,-90))/float2(360,-180);
 float2 dx=ddx(uv), dy=ddy(uv);
 dx.x-=round(dx.x);dy.x-=round(dy.x);
 ll.x-=360*floor((ll.x+180)/360);
 float2 l=localUV(ll);
 float2 region=(ll-float2(-113.25,41.5))/float2(2.25,-1.75);
 float2 w=(ll-float2(-122,50))/float2(20,-20);
 // Keep the coarser imagery registered with the aerial layer through
 // the airport feather zone. Reconstructing absolute longitude in FP32
 // would round the underlying imagery to roughly 64 cm increments here.
 float2 high=(ll-float2(-111.999,40.811))/float2(.116,-.060);
 if(abs(geo.x+111.94)<=1.5 && abs(geo.y-40.78)<=1.5){
   // Return to the globe projection before the far grid starts bending.
   float nearWeight=1-smoothstep(40000,80000,length(i.pos));
   float2 fromAirport=i.local*float2(.116,-.060);
   l=lerp(l,(float2(.501,-.189)+fromAirport)/float2(1.25,-.95),nearWeight);
   region=lerp(region,(float2(1.251,-.689)+fromAirport)/float2(2.25,-1.75),nearWeight);
   w=lerp(w,(float2(10.001,-9.189)+fromAirport)/float2(20,-20),nearWeight);
   high=lerp(high,i.local,nearWeight);
 }
 float3 c=earth.SampleGrad(linearS,uv,dx,dy).rgb;
 c=composite(c,west,w,4800,.14,3);
 c=composite(c,basin,region,4096,.17,3.2);
 c=composite(c,photo,l,float2(12288,10240),.105,2.5);
 float airportFeather=1-smoothstep(.033,.05,max(abs(ll.x+111.979),abs(ll.y-40.786)));
 c=composite(c,aerial,high,float2(16384,11264),lerp(.155,.032,airportFeather),4);
 // Same angular extent as KSLC. Offset in the split-precision local frame.
 float2 pvu=high-float2(.253/.116,.555/.060);
 c=composite(c,provo,pvu,float2(16384,11264),.10,4);
 float3 surface=normalize(i.pos+float3(0,radius+geo.z,0));
 float day=smoothstep(-.12,.16,dot(surface,sun.xyz));
 float3 page=terrainIslandPage(ll,i.deltaLL);
 float2 groundDx=ddx(i.deltaLL), groundDy=ddy(i.deltaLL);
 float footprint=max(length(groundDx),length(groundDy));
 float3 coast=0;
 [branch] if(page.z>0){
   float lod=log2(max(1.,footprint*12000));
   coast=islandPaint(page,lod);
   float valid=smoothstep(.001,.009,max(coast.g,max(coast.r,coast.b)));
   c=lerp(c,coast,valid*(1-smoothstep(5.,8.,lod)));
   [branch] if(geo.z<14000 && length(i.pos)<18000){
     [unroll]for(int j=0;j<7;j++){
       float2 span=float2(j==1?.0625:.044,-.044);
       precise float2 offset=(geo.xy-airportCenters[j])+i.deltaLL;
       float2 tex=offset/span+.5;
       float2 edge=min(tex,1-tex);
       float fade=smoothstep(.012,.22,min(edge.x,edge.y));
       [branch] if(fade>0){
         float detailLOD=log2(max(1.,footprint*(8192/.044)));
         uint aw,ah,slices;
         islandAir.GetDimensions(aw,ah,slices);
         float bias=log2(float(aw)/8192);
         float3 rgb=islandAir.SampleLevel(linearS,float3(tex,j),max(0.,detailLOD+bias)).rgb;
         // Match broad tones across imagery vintages as the local layer tapers.
         float3 average=islandAir.SampleLevel(linearS,float3(tex,j),7+bias).rgb;
         float blend=fade*(1-smoothstep(3.,6.,detailLOD));
         float3 balance=clamp((islandPaint(page,3)+.025)/(average+.025),.45,1.85);
         rgb*=lerp(balance,1.,blend);
         c=lerp(c,rgb,blend*smoothstep(.0003,.004,max(rgb.r,max(rgb.g,rgb.b))));
       }
     }
   }
 }
#ifdef EARTH_SHARED
 c=earthTileColor(c,ll,high,airportFeather);
#endif
 n=earthNormal(ll,uv,l,i.unit,page);
 // Forest litter is below paving and street decals. Use the same wet
 // surface, airport and latitude exclusions as close vegetation.
 [branch]if(lighting[2].z>=2 && i.recess<.04 && i.water.x<.01 &&
            length(i.pos)<44 && !airportSite(ll))
 {
    float range=length(i.pos);
    // Filter the vegetation classification too. Tiny changes in the aerial
    // colour must not switch the entire ground scan and its normal per pixel.
    float green=c.g-max(c.r*1.18,c.b*1.35);
    float band=max(.002,c.g*.09);
    float leafy=smoothstep(-band,band,green)*smoothstep(.004,.008,c.g)*
                (1-smoothstep(.33,.39,c.g))*(1-smoothstep(3050,3150,i.height))*
                (1-smoothstep(59.5,60.5,abs(ll.y)));
    // Unknown land keeps its local colour. Reduce relief on bright snow/ice.
    float strength=lerp(.84,.4,smoothstep(.38,.76,min(c.r,min(c.g,c.b))));
    strength=lerp(strength,1.,smoothstep(.015,.17,(c.r-c.b)/max(.015,c.g)));
    float polar=smoothstep(60.,65.,abs(geo.y));
    float amount=(1-smoothstep(13.,44.,range))*(1-smoothstep(.02,.13,footprint*111320.));
    if(hasGroundScans()){
        bool tropical=abs(ll.y)<24 && i.height<1200;
        [branch]if(amount>0 && polar<1){
            float3 litter=c,leafNormal=n;
            float2 scale=float2(3.75,5.);
            [branch]if(leafy<1)scannedFloor(c,n,float3(1,0,0),float3(0,0,1),floorCells(i.deltaLL)*scale,
                     groundDx*16384.*scale,groundDy*16384.*scale,2,amount*strength*(1-polar));
            [branch]if(leafy>0){
                scale=tropical?float2(2.,2.25):float2(2.75,3.5);
                scannedFloor(litter,leafNormal,float3(1,0,0),float3(0,0,1),floorCells(i.deltaLL)*scale,
                     groundDx*16384.*scale,groundDy*16384.*scale,tropical?1:0,amount*(1-polar));
                c=lerp(c,litter,leafy);
                n=normalize(lerp(n,leafNormal,leafy));
            }
        }
        [branch]if(polar>0 && amount>0){
           float4 chart=bodies[4];
           float2x2 axes=float2x2(chart.z,-chart.w*sign(geo.y),chart.w,chart.z*sign(geo.y));
           float2 metres=(i.pos+eyeOffset()).xz*(radius/(radius+i.height));
           float2 p=(chart.xy+mul(axes,metres))*.375;
           scannedFloor(c,n,float3(axes[0].x,0,axes[0].y),float3(axes[1].x,0,axes[1].y),
                        p,mul(axes,groundDx*111320.)*.375,mul(axes,groundDy*111320.)*.375,2,amount*strength*polar);
        }
    }else{
        float3 soil=c,litter=c;
        [branch]if(leafy<1)soil*=1+amount*soilDetail(floorCells(i.deltaLL)*6.8,range);
        [branch]if(leafy>0)litter=floraFloor(c,i.deltaLL,range,footprint*111320.);
        c=lerp(soil,litter,leafy);
    }
 }
 // Survey imagery can contain the old waterline under trees. Transition
 // through a vegetated upper bank into gravel at the actual water level.
 float4 river=riverSample(geo.xy,i.deltaLL);
 float channel=channelWeight(i.deltaLL,river);
 float riverWeight=river.w*(1-smoothstep(12000.,18000.,length(i.pos)));
 [branch]if(riverWeight>0 && river.y>-18.){
    float2 anchor=floorCells(i.deltaLL);
    precise float2 bankOffset=(geo.xy-riverGrid.xy)+i.deltaLL;
    bankOffset.x-=360*round(bankOffset.x/360);
    float grain=soilDetail(bankOffset*riverGrid.zw*2.,length(i.pos));
    float rise=i.height-river.x;
    float upper=smoothstep(.5,3.8,rise+grain*1.45);
    float3 gravel=lerp(float3(.225,.196,.157),float3(.102,.119,.054),upper);
    gravel*=(.61+.39*smoothstep(.02,.85,rise))*(1+grain);
    float bank=riverWeight*smoothstep(-18.,-5.,river.y);
    float3 rockNormal=n;
    [branch]if(hasGroundScans() && length(i.pos)<190 && lighting[2].z>=1){
        float2 scale=float2(.75,1.);
        scannedFloor(gravel,rockNormal,float3(1,0,0),float3(0,0,1),anchor*scale,
                     groundDx*16384.*scale,groundDy*16384.*scale,2,1-smoothstep(55.,190.,length(i.pos)));
    }
    c=lerp(c,gravel,bank);
    n=normalize(lerp(n,rockNormal,bank));
 }
 // Snow below the separate pavement finishes. Water is composited above
 // lit ground using the resolved shoreline coverage below.
 PavingState paving=(PavingState)0;
 [branch]if(lighting[seasonBase+2].y>0 && i.recess<.04)
   seasonGround(ll,i.height,surface,n,footprint*111320.,c,paving);
 float4 pavementWet=0;
 if(i.recess<.04 && !(channel>.5 && river.y>0)){
   float streetDistance=length(i.pos);
   if(day>.01 && i.water.x<.99 && streetDistance<12500)
     visualStreet(i.deltaLL,groundDx,groundDy,streetDistance,day,c,paving.asphalt,pavementWet);
   roadMaterial(i.deltaLL,groundDx,groundDy,streetDistance,0,paving.concrete,c,n,paving.asphalt,pavementWet);
 }
 else c=lerp(c,float3(.124,.108,.082),smoothstep(.04,1,i.recess));
 float pavementSpec=runwayMaterial(i.deltaLL,groundDx,groundDy,length(i.pos),-ray,paving.concrete,c,n,paving.runway,pavementWet);
 float diffuse=saturate(dot(n,sun.xyz));
 // Anchor the fine texture to the same split coordinates as the aerial imagery.
 if(lighting[2].z>0 && weight(l)>.99 && length(i.pos)<400 &&
    (abs(ll.x+111.979)>.029 || abs(ll.y-40.786)>.033)){
   float dirt=smoothstep(.08,.28,c.r-c.b);
   float plants=smoothstep(.005,.03,c.g-c.r);
   c*=1+max(dirt,plants)*soilDetail(i.local*float2(9800,6660),length(i.pos));
 }
 float3 receiver=i.pos+eyeOffset();
 float solarAngle=dot(surface,sun.xyz);
 float3 indirect=earthFill(receiver,n,solarAngle,day);
 // Differentiate before the shoreline branch. Suppress unresolved wave bands
 // at grazing angles instead of letting them shimmer in the distance.
 float2 footprintX=ddx(i.pos.xz), footprintY=ddy(i.pos.xz);
 // Distant terrain triangles span many lake cells. Reconstruct the shore
 // on the fixed atlas grid, independent of the camera-centred radial mesh.
 float lakeBlend=smoothstep(18000.,45000.,geo.z);
 float resolvedLake=0;
 // Resolve connected water directly even at low altitude. A vertex
 // interpolant can span a causeway or thin strip of exposed salt.
 bool saltView=all(l>-.25) && l.x<.49 && l.y<.38;
 [branch]if(lakeBlend>0 || saltView){
   float2 delta=ll-patch.xy;
   delta.x-=360*round(delta.x/360);
   float2 d=delta*float2(240,-240)/2048+.5;
   bool fine=saltView || localLake(ll);
   bool otherLake=false;
   float2 grid=all(d>=0)&&all(d<1)?float2(240,-240):float2(15,-15);
   float2 f=frac(ll*grid-.5);
   [unroll]for(int k=0;k<4;k++){
     float2 corner=float2(k&1,k>>1);
     float2 offset=(corner-f)/grid;
     float2 weights=lerp(1-f,f,corner);
     // Utah has much finer elevation thresholds. Integrate over the pixel.
     if(fine){
       offset=((corner.x-.5)*dx+(corner.y-.5)*dy)*(saltView?float2(360,-180):float2(180,-90));
       weights=.5;
     }
     float2 sampleLL=ll+offset;
     float2 sampleUV=uv+offset/float2(360,-180);
     float2 sd=d+offset*float2(240,-240)/2048;
     float2 sl=localUV(sampleLL);
     float h=baseDEM.SampleLevel(linearS,sampleUV,0)*32767;
     h=lerp(h,detail.SampleLevel(linearS,sd,0)*32767,weight(sd));
     h=lerp(h,saltDEM.SampleLevel(linearS,sl,0)*4095.875,weight(sl));
     h=regionalHeight(sampleLL,h);
     uint sampleId;
     resolvedLake+=weights.x*weights.y*waterColumn(sampleLL,sampleUV,sd,h,sampleId).z;
     if(sampleId && sampleId!=67)otherLake=true;
   }
   saltView=saltView && !otherLake && i.bankRise==0;
   // Keep ocean coverage and fade out the vertex-based inland mask.
   if((saltView || lakeBlend>0) && (resolvedLake>0 || i.water.y>0)){
     float state=i.water.z/max(.001,i.water.x);
     i.water.xy=lerp(i.water.xy,resolvedLake.xx,saltView?1.:lakeBlend);
     i.water.z=state*i.water.x;
   }
 }
 [branch]if(riverWeight>0){
   float width=clamp(footprint*65000.,.18,4.);
   float coverage=smoothstep(-width,width,river.y);
   float state=i.water.z/max(.001,i.water.x);
   i.water.xy=lerp(i.water.xy,coverage.xx,riverWeight);
   // Fully cover the bed with lake water before the overlay fades out.
   // Fading both layers together would reveal a band of gravel offshore.
   i.water.xy*=1-channel*(1-smoothstep(26.,48.,river.y));
   i.water.z=state*i.water.x;
 }
 // Share one cloud column. Wet films need the same direct beam as water,
 // including low sun where the diffuse terrain shadow fades out.
 bool wetFilmVisible=pavementWet.x>0;
 float3 filmNormal=wetFilmVisible?wetPavementNormal(n,pavementWet):surface;
 float2 clouds=cloudTransmission(receiver,i.water.x>0||wetFilmVisible,dot(reflect(ray,filmNormal),sun.xyz));
 float ridge=ridgeVisibility(receiver);
 float3 groundBeam=solarBeam(solarAngle,i.height)*(objectVisibility(receiver,n)*ridge);
 float3 directSun=groundBeam*clouds.x;
 c=c*(indirect+artificial(receiver,n)+directSun*diffuse)+directSun*pavementSpec;
 c+=wetPavementLight(receiver,filmNormal,-ray,pavementWet,groundBeam*clouds.y,day,clouds.y);
 [branch]if(i.water.x>0){
   float2 location=(i.pos+eyeOffset()).xz;
   float range=length(i.pos);
   float lake=saturate(i.water.y/max(.001,i.water.x));
   float2 slope=0;
   float peaks=0;
   float state=clamp(i.water.z/max(.001,i.water.x),0.,4.);
   int bands=1+(int)lighting[197].w;
   float aerialMix=smoothstep(55.,650.,range);
   float2 metric=float2(rcp(max(.15,cos(radians(geo.y)))),1);
   float2 metres=location*metric,dxM=footprintX*metric,dyM=footprintY*metric;
   float2 broad=0,mid=0;
   // Keep animated slopes independent across all seven scales.
   [branch]if(range<90000){
     float2 longField=waveField(lighting[210],metres,dxM,dyM,0);
     broad=waveField(lighting[209],metres,dxM,dyM,waterBend(lighting[210],metres));
     mid=waveField(lighting[208],metres,dxM,dyM,waterBend(lighting[209],metres));
     float2 groups=mid+.54*broad.yx;
     if(bands>1)groups+=.32*longField;
     float strength=(.032+.174*state)*lerp(1.,.64,lake);
     slope=groups*strength*lerp(.11,.76,aerialMix)*(1-smoothstep(4000.,29000.,range));
   }
   [branch]if(range<1800){
     [unroll]for(int k=0;k<5;k++){
       float4 wave=lighting[199+k];
       float footprint=max(abs(dot(footprintX,wave.xy)),abs(dot(footprintY,wave.xy)));
       float visible=1-smoothstep(.55,2.6,footprint);
       float s,cs;
       sincos(dot(location,wave.xy)+wave.z,s,cs);
       float gain=(lake>0?waveGain(state):i.water.w/max(.001,i.water.x))*lerp(1.,.33,lake)*visible;
       slope+=gain*wave.w*wave.xy*cs*(1-.94*aerialMix)*(1-smoothstep(700.,1800.,range));
       peaks+=s*gain;
     }
   }
   float2 chop=0,wind=0;
   [branch]if(range<9000){
     chop=waveField(lighting[207],metres,dxM,dyM,waterBend(lighting[208],metres));
     slope+=chop*(.035+.19*state)*lerp(1.,.75,lake)*(1-smoothstep(2500.,9000.,range));
   }
   float2 windBend=waterBend(lighting[207],metres);
   [loop]for(int j=0;j<bands;j++){
     float4 tile=lighting[204+j];
     if(max(dot(dxM,dxM),dot(dyM,dyM))*tile.z*tile.z>.15)break;
     wind+=waveField(tile,metres,dxM,dyM,windBend)*(j==0?1.:j==1?.76:.52);
   }
   wind*=lerp(1.,.76,lake)*(.053+.26*state);
   slope+=wind;
   // Advect small ripples along mapped channels. Crossfade two staggered
   // phases so varying directions never stretch the texture indefinitely.
   [branch]if(riverWeight>0 && riverMotion.x>0 && range<800){
      float2 drift=riverDrift(i.deltaLL);
      float strength=saturate(length(drift)*1.5)*riverWeight*
                     smoothstep(0.,.7,river.y)*(1-smoothstep(180.,800.,range));
      [branch]if(strength>0){
         float2 phase=frac(riverMotion.y+float2(0,.5));
         float4 ripple=lighting[206];
         float2 advection=drift*metric*6.;
         float2 a=waveField(ripple,metres-advection*phase.x,dxM,dyM,windBend);
         float2 b=waveField(ripple,metres-advection*phase.y,dxM,dyM,windBend);
         slope+=lerp(a,b,abs(2*phase.x-1))*.12*strength;
      }
   }
   float3 waterN=normalize(surface-float3(slope.x,0,slope.y));
   float3 reflected=reflect(ray,waterN);
   float cosine=saturate(dot(waterN,-ray));
   float fresnel=.0204+.9796*pow(1-cosine,5);
   float3 skyRay=normalize(float3(reflected.x,max(.001,reflected.y),reflected.z));
   // Dim the concentrated aureole behind cloud, retaining the diffuse
   // sunset and a softer glow from light scattered around the obstruction.
   float sunGlow=lerp(1.,.45+.55*clouds.y,1-smoothstep(.07,.18,solarAngle));
   float3 skyLight=sky(skyRay,true,false,sunGlow);
   // Small waves still drive glints and Fresnel. A pixel covers many
   // ripple normals at grazing angles, so use their mean for the cloud image.
   float span=max(length(footprintX),length(footprintY));
   float blur=smoothstep(1.,35.,span);
   float3 meanN=normalize(lerp(waterN,surface,lerp(.28,.98,blur)));
   skyLight=waterCloudReflection(receiver,reflect(ray,meanN),surface,
       skyLight,state,blur);
   // The disc and glitter share the water-to-sun path.
   float localShadow=objectVisibility(receiver,waterN)*ridge;
   float shadow=localShadow*clouds.x;
   float beam=localShadow*clouds.y;
   [branch]if(dot(skyRay,sun.xyz)>.99996){
     skyLight+=solarDisc(skyRay,exp(-max(geo.z,0)/10500.))*beam*smoothstep(-.005,.005,solarAngle);
   }
   float3 deep=lerp(float3(.003,.034,.063),float3(.012,.066,.068),lake);
   [branch]if(riverWeight>0){
     float3 shallows=lerp(float3(.145,.164,.122),float3(.024,.155,.146),smoothstep(0.,1.4,river.z));
     deep=lerp(deep,shallows,riverWeight*(1-smoothstep(1.4,6.,river.z)));
   }
   if(lake>0 && weight(l)>.99){
     // Fade the regional depth tint before its rectangular DEM boundary is visible.
     float shore=(1-saturate(i.water.w))*(1-lakeBlend);
     deep=lerp(deep,float3(.081,.186,.139),shore*shore);
   }
   // Preserve visible reef shallows below the moving specular layer.
   if(page.z>0 && lake==0){
     float lagoon=smoothstep(.015,.18,min(coast.g,coast.b)-coast.r);
     deep=lerp(deep,clamp(coast,float3(.003,.04,.055),float3(.09,.42,.44)),lagoon);
   }
   float sunUp=saturate(dot(surface,sun.xyz));
   float rough=.00042+.0018*state+.004*smoothstep(100.,2000.,range);
   float highlight=exp((saturate(dot(reflected,sun.xyz))-1)/rough)*(.003/rough);
   float3 waterColor=lerp(deep*day*(.2+.8*sunUp*shadow),skyLight,fresnel);
   waterColor+=beam*day*smoothstep(0,.06,sunUp)*highlight*float3(1,.91,.74);
   // Breaking crests need both a wave group and local steepness. Fade the
   // fine foam toward a coverage estimate as individual breakers shrink.
   float foam=0;
   [branch]if(lighting[196].w>=0 && state>1.5 && range<20000){
     float crest=peaks*.115+chop.x*2.75-chop.y*.85+mid.y*.74;
     float froth=length(wind)+max(0.,wind.x)*.55;
     float breaker=smoothstep(1.24-.14*state,1.59-.14*state,crest+froth);
     float coverage=smoothstep(.22,.85,mid.y*2.5+broad.x*1.3+chop.x*2.)*.07*(state-1);
     foam=smoothstep(1.5,2.,state)*lerp(breaker,coverage,smoothstep(300.,1650.,range))*
          (1-smoothstep(4500.,20000.,range))*lerp(1.,.42,lake);
   }
   // Bow waves and turbulent stern wash reuse the animated surface spectrum.
   [loop]for(int ship=0;ship<4;ship++){
     float4 hull=lighting[230+ship*2];
     if(hull.z<=0)break;
     float4 pose=lighting[229+ship*2];
     float2 rel=location-pose.xy;
     float aft=-dot(rel,pose.zw),side=abs(dot(rel,float2(-pose.w,pose.z)));
     float bow=aft+.5*hull.x,stern=aft-.45*hull.x;
     if(bow<0||stern>6*hull.x||side>hull.y+.4*bow)continue;
     float noise=saturate(.5+mid.y*1.3+broad.x*.8+wind.x*.55+chop.y*.6);
     float width=hull.y*.52+.09*max(0,stern);
     float wash=smoothstep(-.1*hull.x,.04*hull.x,stern)*(1-smoothstep(.35,1.15,side/width));
     float edge=abs(side-min(.48*hull.y,.38*bow)-.19*bow+mid.x*hull.y*.24);
     float fan=1-smoothstep(0.,.23*hull.y+.025*bow,edge);
     float strength=smoothstep(.5,11.,hull.z)*smoothstep(0.,.1*hull.x,bow)*exp(-max(0.,stern)*.55/hull.x);
     foam=max(foam,strength*max(wash,fan)*(.25+.75*noise));
   }
   waterColor=lerp(waterColor,day*float3(.63,.75,.77)*(.25+.75*shadow),foam);
   float coverage=localLake(ll)?smoothstep(.32,.68,i.water.x):smoothstep(.08,.88,i.water.x);
   coverage*=1-smoothstep(.1,1.,i.bankRise);
   if(saltView)coverage=resolvedLake;
   else if(resolvedLake>0)coverage=lerp(coverage,resolvedLake,lakeBlend);
   c=lerp(c,waterColor,coverage);
 }
 float path=length(i.pos);
 c*=lerp(1,smoothstep(-.09,.01,dot(surface,sun.xyz)),smoothstep(18000,70000,geo.z));
 c+=cityLights(uv,dx,dy,ll,dot(surface,sun.xyz),path,i.water.x,i.deltaLL);
 return display(lerp(earthAir(c,path,i.height,ray,dot(surface,sun.xyz),day),distant,transition));
}

SkyV vsSky(uint i:SV_VertexID){
 float2 uv=float2((i<<1)&2,i&2);
 SkyV o;o.clip=float4(2*uv-1,0,1);
 float2 a=lerp(frustum.xz,frustum.yw,uv);
 o.dir=forwardAxis.xyz+a.x*rightAxis.xyz+a.y*upAxis.xyz;
 return o;
}
float4 psSky(SkyV i):SV_Target{
 if(frustum.x>frustum.y)return float4(.025,.035,.055,1);
 float3 ray=normalize(i.dir);
 if(lighting[228].w==44){
    if(lighting[224].w<0 && lighting[221].w==-1){
       float blend=smoothstep(6800,26000,lighting[225].y-lighting[ridgeBase+2].w);
       if(blend==0)return display(mercurySky(ray));
       return display(lerp(mercurySky(ray),siteBackdrop(ray),blend));
    }
    return display(siteBackdrop(ray));
 }
 if(lighting[228].w==43)return display(systemSky(ray));
 if(lighting[228].w==42){
    if(lighting[212].w==1)return display(venusAtlas(ray));
    return display(atlasSky(ray));
 }
 return display(sky(ray,false));
}


// Reverse-Z. Reconstruct relative positions with the per-eye asymmetric frustum.
float3 relativeSample(int2 pixel,int2 offset,float3 centerRay,float2 pitch,float depth){
 float z=.08/max(sceneDepth.Load(int3(pixel+offset,0)),1e-6);
 return centerRay*(z-depth)+float3(offset*pitch*z,0);
}
float3 shortEdge(float3 a,float3 b){
 return abs(a.z)<abs(b.z)?a:-b;
}
float psOcclusion(SkyV i):SV_Target{
 int2 p=int2(i.clip.xy);
 float z=.08/max(sceneDepth.Load(int3(p,0)),1e-6);
 [branch] if(z>=120)return 0;
 uint w,h;
 sceneDepth.GetDimensions(w,h);
 float2 pitch=(frustum.yz-frustum.xw)/float2(w,h);
 float3 ray=float3(frustum.xw+i.clip.xy*pitch,1);
 // Pick the neighbor on the same surface at depth breaks.
 float3 a=shortEdge(relativeSample(p,int2(1,0),ray,pitch,z),relativeSample(p,int2(-1,0),ray,pitch,z));
 float3 b=shortEdge(relativeSample(p,int2(0,1),ray,pitch,z),relativeSample(p,int2(0,-1),ray,pitch,z));
 float3 n=normalize(cross(a,b));
 if(dot(n,ray)>0)n=-n;
 float reach=clamp(.15*z,.06,1.6);
 float2 screenRadius=min(56.,reach/(z*abs(pitch)));
 // Interleaved gradient noise rotates a golden-angle spiral per pixel.
 // No frame index or history, so a stationary camera stays stable.
 float phase=frac(52.9829189*frac(dot(float2(p),float2(.06711056,.00583715))));
 float2 dir;
 sincos(6.2831853*phase,dir.y,dir.x);
 float occ=0;
 int count=lighting[2].w>1?16:8;
 [loop]for(int k=0;k<count;k++){
   float fraction=(k+.5)/count;
   int2 delta=int2(round(dir*screenRadius*(.045+.88*fraction*fraction)));
   dir=dir*-.73736888+float2(-dir.y,dir.x)*.67549029;
   float3 v=relativeSample(p,delta,ray,pitch,z);
   float d2=dot(v,v);
   float horizon=saturate((dot(n,v)-.003*reach)*rsqrt(max(d2,1e-9))-.055);
   float falloff=saturate(1-d2/(reach*reach));
   occ+=horizon*falloff*falloff;
 }
 return min(.37,1.45*occ/count)*(1-smoothstep(70.,120.,z));
}

Texture2D<float> rawAO:register(t48);
float4 psFilterAO(SkyV i):SV_Target{
 int2 p=int2(i.clip.xy);
 float center=sceneDepth.Load(int3(p,0));
 [branch] if(center<=.08/120.)return 1;
 // Relative reverse-depth difference rejects sky, silhouettes and distant layers.
 // Center weight is always one, including at image borders.
 float sum=0,weight=0;
 [unroll]for(int y=-2;y<=2;y++){
   [unroll]for(int x=-2;x<=2;x++){
     int3 q=int3(p+int2(x,y),0);
     float dz=abs(sceneDepth.Load(q)-center);
     float edge=saturate(1-32*dz/center);
     float w=edge*edge*exp2(-.36*(x*x+y*y));
     sum+=w*rawAO.Load(q);
     weight+=w;
   }
 }
 float shade=sum/weight;
 // Linear sRGB render targets blend before transfer, desktop UNORM after it.
 float factor=1-shade;
 factor*=factor;
 return float4(factor.xxx,1);
}

// Per-part origin, scaled body axes and linear albedo occupy bodies[0..4].
// Source-local point spread in emitter radii. Light skirts add to the scene
// without covering other sources or writing depth. Alpha masks only the core.
float4 luminous(float2 uv,float coreRadius,float3 tint,float strength,float halo){
 float q=dot(uv,uv);
 clip(1-q);
 float r2=q/(coreRadius*coreRadius);
 float edge=saturate(1-q);
 float core=exp2(-1.7*r2);
 float skirt=(.36/(1+.58*r2)+.095/(1+13*q))*edge*edge;
 float3 color=display(tint).rgb;
 float energy=strength*(1.32*core+halo*skirt);
 // OpenXR can request an sRGB render target. Match the perceptual
 // falloff of a desktop UNORM target after hardware encoding.
 energy=pow(max(0,energy),2.2);
 return float4(color*energy,saturate(core*strength));
}
Texture2D<float4> paint[4128]:register(t0,space1);
struct PartV {float4 clip:SV_Position;float3 normal:NORMAL;float3 pos:POSITION;float2 uv:TEXCOORD;};
PartV vsPart(uint id:SV_VertexID){
 float3 a=bodies[1].xyz,b=bodies[2].xyz,c=bodies[3].xyz;
 uint k=id%6;
 float u=k==1||k==4||k==5?1:-1,v=k==2||k==3||k==5?1:-1;
 float3 p=bodies[0].xyz,n;
 PartV o=(PartV)0;
 o.uv=float2(u,v);
 if(bodies[0].w==6){
   o.pos=p+a*u+b*v;
   o.clip=projectObject(o.pos);
   return o;
 }
 if(bodies[0].w==4){
   if(bodies[6].w>0){
     c=normalize(cross(a,b))*length(a)*bodies[6].z;
     uint face=id/6;
     float signFace=(face&1)?1:-1;
     float3 axis=face<2?a:face<4?b:c;
     float3 d=face<2?b:face<4?c:a;
     float3 e=face<2?c:face<4?a:b;
     o.pos=p+axis*signFace+d*u+e*v;
     o.normal=normalize(axis)*signFace;
     o.clip=projectObject(o.pos);
     return o;
   }
   o.pos=p+a*u+b*v;
   o.normal=normalize(cross(a,b));
   o.clip=projectObject(o.pos);
   return o;
 }
 if(bodies[0].w==3){
   o.clip=float4(p.xy+a.xy*u+b.xy*v,0,1);
   return o;
 }
 if(bodies[0].w==2){
   uint j=3+3*(uint)bodies[4].x;
   bool independent=bodies[4].w>0;
   float4 light=independent?float4(p,bodies[4].w):lighting[j];
   p=light.w==0?-lighting[j+1].xyz*100000:light.xyz;
   o.pos=p;
   float d=max(.001,length(p-eyeOffset()));
   float physical=bodies[4].y*(light.w==0?100000:1);
   float core=max(physical,d*.0011);
   float extent=core*3.5+d*.009;
   if(bodies[2].y>0)extent=max(core*2,min(d*.21,(core*5+d*.034)*bodies[2].y));
   o.normal.x=core/extent;
   // Visible source radiance is independent of the projected beam's near falloff.
   float4 axis=independent?bodies[3]:lighting[j+1];
   float cone=independent?axis.w:(bodies[4].z>=0?bodies[4].z:axis.w);
   float gain=light.w==0?1:pow(saturate(1-d*d/(light.w*light.w)),2);
   if(independent && bodies[4].z>0){
      float2 pixels=lighting[airBase+11].yz/max(.001,float2(frustum.y-frustum.x,frustum.w-frustum.z));
      float span=bodies[4].z*max(pixels.x,pixels.y)/max(.08,dot(p-eyeOffset(),forwardAxis.xyz));
      gain*=1-smoothstep(1.5,5.5,span);
      if(patch.z==1 || patch.z==3)
         gain*=exp(-d*exp(-max(0,geo.z)/9500)*(patch.z==1?.000055:.00009));
   }
   if(cone>=0 || (independent && cone>-.9999))gain*=smoothstep(cone,lerp(cone,1,.25),dot(axis.xyz,(eyeOffset()-p)/d));
   o.normal.y=gain;
   o.normal.z=saturate(physical/core);
   o.clip=projectObject(p+(u*rightAxis.xyz+v*upAxis.xyz)*extent);
   if(gain<=0)o.clip=float4(0,0,0,-1);
   return o;
 }
 if(bodies[0].w==5){
   // Eight irregular faces, a tilted upper ring and a broken crown.
   uint side=id/9,corner=id%9;
   bool next=corner==1 || corner==4 || corner==5 || corner==7;
   float t=((side+(next?1:0))%8)*pi*.25;
   float2 dir=float2(cos(t),sin(t));
   float phase=length(a)*17+length(c)*13;
   float wobble=1+.18*sin(3*t+phase)+.065*sin(5*t-phase);
   float3 radial=(dir.x*a+dir.y*b)*wobble;
   bool baseRing=corner==0 || corner==1 || corner==4;
   p+=corner==8 ? .93*c+.23*a*sin(phase)+.21*b*cos(phase) : baseRing ? radial-.75*c :
      radial*(.64+.19*cos(3*t+phase))+c*(.5+.2*dir.x+.15*sin(3*t+phase));
   n=normalize(radial+.65*c);
 }else if(bodies[0].w<=0){
   uint face=id/6;
   float signFace=(face&1)?1:-1;
   float3 axis=face<2?a:face<4?b:c;
   float3 d=face<2?b:face<4?c:a;
   float3 e=face<2?c:face<4?a:b;
   p+=axis*signFace+d*u+e*v;
   n=normalize(axis)*signFace;
 }else{
   uint segment=id/12,j=id%12;
   float t=(segment+(j<6?(u>0?1:0):(j%3==2?1:0)))*pi/8;
   float3 rim=a*cos(t)+c*sin(t);
   if(j<6){p+=rim+b*v;n=normalize(rim);}
   else{
     float side=j<9?-1:1;
     p+=b*side+(j%3==0?0:rim); n=normalize(b)*side;
   }
 }
 o.clip=projectObject(p);
 o.pos=p;
 o.normal=n;
 return o;
}
float3 bumpNormal(float3 p,float3 n,float h){
 float3 x=ddx(p),y=ddy(p),a=cross(y,n),b=cross(n,x);
 float det=dot(x,a);
 if(abs(det)>1e-14)n=normalize(n-(ddx(h)*a+ddy(h)*b)/det);
 return n;
}
Texture2D<float4> scenery[8]:register(t34);
float4 sceneryPaint(PartV i){
 if(bodies[0].w<0){
   uint slot=(uint)(-bodies[0].w)-1;
   return scenery[slot].Sample(linearS,.5+.5*i.uv);
 }
 return 1;
}

// Five visibility taps per vertex, independent of halo pixel area. Test the
// physical emitter rather than the halo perimeter against reverse-Z depth.
float opticalVisibility(float4 center,float apparentRadius){
 if(center.w<=.08)return 0;
 uint width,height;
 sceneDepth.GetDimensions(width,height);
 float2 size=float2(width,height);
 float2 pixel=(center.xy/center.w*float2(.5,-.5)+.5)*size;
 float footprint=clamp(.55*apparentRadius*height/(frustum.w-frustum.z),.6,6);
 float sum=0;
 [unroll]for(int k=0;k<5;k++){
   float2 p=pixel+float2((k==1)-(int)(k==2),(k==3)-(int)(k==4))*footprint;
   if(all(p>=0)&&all(p<size))
     sum+=sceneDepth.Load(int3(p,0))<=center.z/center.w*1.002+.00000001?1:0;
 }
 return sum*.2;
}
PartV vsGlare(uint id:SV_VertexID){
 PartV o=(PartV)0;
 float4 center;
 float angular;
 if(bodies[4].x<0){
   uint k=id%6;
   o.uv=float2(k==1||k==4||k==5?1:-1,k==2||k==3||k==5?1:-1);
   angular=.00465*max(.001,lighting[226].w);
   float3 p=eyeOffset()+sun.xyz*10000000;
   center=projectObject(p);
   center.z=0;
   // Scatter narrows more slowly than the source. Keep depth samples
   // on the physical disc and shrink the rasterized quad in deep space.
   float scale=sqrt(saturate(angular/.00465));
   float extent=.265*scale;
   o.clip=projectObject(p+10000000*extent*(o.uv.x*rightAxis.xyz+o.uv.y*upAxis.xyz));
   float visible=orbitalSun(geo.z);
   if(lighting[228].w==43)visible=1;
   if(lighting[228].w==44){
     float4 site=lighting[ridgeBase+2];
     float h=max(.1,lighting[225].y+eyeOffset().y-site.w);
     float dip=sqrt(saturate(h*(2*site.x+h)/((site.x+h)*(site.x+h))));
     visible=smoothstep(-angular,angular,sun.y+dip);
   }
   float core=max(angular,.00465*scale);
   o.normal=float3(core/extent,visible,scale);
 }else{
   o=vsPart(id);
   center=projectObject(o.pos);
   angular=bodies[4].y/max(.08,length(o.pos-eyeOffset()));
 }
 if(o.clip.w<=0 || o.normal.y<=0){o.clip=float4(0,0,0,-1);return o;}
 o.normal.y*=opticalVisibility(center,angular);
 // The source was visibility tested. Its veil can spill across foreground edges.
 o.clip.z=o.clip.w;
 if(o.normal.y<=0)o.clip=float4(0,0,0,-1);
 return o;
}
float4 psGlare(PartV i):SV_Target{
 float q=dot(i.uv,i.uv);
 clip(1-q);
 float core=max(.0001,i.normal.x);
 float r2=q/(core*core);
 float edge=(1-q)*(1-q);
 float2 a=i.uv*rsqrt(max(q,1e-8));
 float ray=1-abs(4*a.x*a.y*(a.x*a.x-a.y*a.y));
 ray=saturate(ray);ray*=ray;ray*=ray;ray*=ray;
 bool solar=bodies[4].x<0;
 float3 rgb=bodies[1].rgb;
 float peak=max(rgb.r,max(rgb.g,rgb.b));
 float night=1-smoothstep(-.12,.18,sun.y);
 float low=(1-smoothstep(-.015,.21,sun.y))*exp(-max(0,geo.z)/10500);
 if(solar && (lighting[228].w>=43 || patch.z==2))low=0;
 float3 tint=solar?lerp(float3(1,.97,.91),float3(1,.52,.24),low):rgb/max(.0001,peak);
 float strength=i.normal.y*(solar?1-.48*low:i.normal.z*peak/(peak+1));
 float4 controls=bodies[2];
 float bloom=solar?1:controls.x*lerp(.32,1.28,night)*min(1.7,.55+.055*sqrt(peak));
 float inner=solar?1.38/(1+.36*r2):.48/(1+.52*r2);
 float outer=solar?.46/(1+.011*r2):.095/(1+.052*r2);
 float veil=solar?.28*i.normal.z/(1+5*q):controls.z*lerp(.012,.125,night)/(1+11*q);
 float streak=(solar?.22:controls.w*night)*ray/(1+.035*r2);
 float hot=solar?0:exp2(-1.7*r2);
 float scatter=edge*(bloom*(inner+outer)+veil+streak);
 float alpha=saturate(strength*(hot+veil*edge*.85));
 float3 col=display(tint).rgb;
 float energy=strength*(1.36*hot+scatter);
 {energy=pow(max(0,energy),2.2);alpha=pow(alpha,2.2);}
 return float4(col*energy,alpha);
}
void psPartShadow(PartV i){clip(sceneryPaint(i).a-.25);}
// Projected fraction of a blade spacing during the shutter interval.
float bladeCoverage(float2 uv,float r,float chord,float blades,float arc,float aa){
 float width=min(.86,chord*blades/(2*pi*max(r,.14)));
 if(arc>=.6)return width;
 float phase=atan2(uv.y,uv.x+1e-8)*blades/(2*pi);
 float dist=abs(frac(phase+.5)-.5);
 float halfSum=.5*(width+arc), plateau=min(width,arc);
 float cover=(clamp(halfSum-dist,0,plateau)+clamp(halfSum-1+dist,0,plateau))/arc;
 return lerp(cover,width,max(smoothstep(.14,.60,arc),saturate(aa*blades/max(.1,r))));
}
float4 rotorPaint(PartV i){
 float blades=round(bodies[1].w);
 float pitch=(bodies[1].w-blades)*(2*pi);
 float arc=max(.001,bodies[3].w);
 float3 a=bodies[1].xyz,b=bodies[2].xyz;
 float radiusInv=rsqrt(dot(a,a));
 float3 n=normalize(cross(a,b));
 float3 ray=normalize(i.pos-eyeOffset());
 float view=abs(dot(n,ray));
 float4 volume=bodies[6];
 float4 rotor=bodies[5];
 float2 uv=i.uv;
 float aa=max(.001,length(fwidth(i.pos))*radiusInv*.5);
 float coverage=0, tipWeight=0;
 [branch] if(volume.w>0){
   // Intersect the viewing ray with the finite shaft-aligned cylinder.
   // In GPU coordinates the body-to-world swizzle reverses handedness.
   float3x3 basis=float3x3(a*radiusInv,b*radiusInv,-n);
   float3 o=mul(basis,eyeOffset()-bodies[0].xyz)*radiusInv;
   float3 d=mul(basis,ray);
   bool inside=max(abs(o.x),abs(o.y))<1 && abs(o.z)<volume.z;
   clip((inside?1:-1)*dot(i.normal,ray));
   float k=max(dot(d.xy,d.xy),1e-9);
   float h=dot(o.xy,d.xy);
   float disc=h*h-k*(dot(o.xy,o.xy)-1);
   clip(disc);
   float dz=abs(d.z)<1e-7?1e-7:d.z;
   float nearZ=-o.z/dz-volume.z/abs(dz),farZ=-o.z/dz+volume.z/abs(dz);
   float start=max(0,max(nearZ,(-h-sqrt(disc))/k));
   float endT=min(farZ,(-h+sqrt(disc))/k);
   // Stop at the nearest opaque surface in this eye, including the hub.
   float depthSample=sceneDepth.Load(int3(i.clip.xy,0));
   float forwardZ=.08/max(1.e-9,depthSample);
   float stopT=forwardZ*radiusInv/max(1e-6,dot(ray,forwardAxis.xyz));
   if(frustum.x<=frustum.y)endT=min(endT,stopT);
   clip(endT-start);
   // Integrate normalized parabolic density. Use extra taps for grazing
   // views, then light once at a representative point on the swept blade.
   int taps=view>.45?8:(view>.12?16:32);
   float ds=(endT-start)/taps;
   float sum=0, weightedT=0, tilt=0;
   [loop]for(int j=0;j<taps;j++){
     float t=start+(j+.5)*ds;
     float3 p=o+d*t;
     float r=length(p.xy);
     float2 dir=p.xy/max(.001,r);
     float row=volume.y+dot(dir,rotor.xy);
     float4 profile=paint[(uint)volume.x].SampleLevel(linearS,float2(clamp(r,.008,.992),row),0);
     profile.x+=rotor.z*max(0,r-rotor.w);
     float halfDepth=max(.0005,profile.y);
     float z=(p.z-profile.x)/halfDepth;
     float density=.75*saturate(1-z*z)/halfDepth;
     float weight=ds*density*bladeCoverage(p.xy,r,profile.z,blades,arc,aa);
     // A grazing ray sees the blade's edge, not its full planform.
     float across=dot(d.xy,float2(-dir.y,dir.x));
     float projected=abs(d.z*cos(profile.w)-across*sin(profile.w));
     weight*=clamp((projected+.065)/(abs(cos(profile.w))+.065),.06,3.);
     weight*=smoothstep(.12,.15,r)*(1-smoothstep(.985,1.,r));
     // Integrate front to back so distant tips cannot paint over the roots.
     weight=(1-sum)*(1-exp(-weight));
     sum+=weight;
     weightedT+=t*weight;
     tilt+=profile.w*weight;
     tipWeight+=smoothstep(.91,.95,r)*weight;
   }
   float inv=rcp(max(sum,1e-7));
   float sampleT=sum>1e-7?weightedT*inv:clamp(-o.z/dz,start,endT);
   uv=o.xy+d.xy*sampleT;
   i.pos=eyeOffset()+ray*(sampleT/radiusInv);
   pitch=lerp(pitch,tilt*inv,volume.w);
   tipWeight*=inv;
   coverage=sum;
   if(volume.w<1){
     float2 flatUV=o.xy-d.xy*(o.z/dz);
     float r=length(flatUV);
     float flatCover=bladeCoverage(flatUV,r,bodies[2].w,blades,arc,aa)*rsqrt(max(.18,view));
     flatCover*=smoothstep(.115-aa,.155+aa,r)*(1-smoothstep(.98-aa,1+aa,r));
     if(-o.z/dz>stopT)flatCover=0;
     coverage=lerp(flatCover,coverage,volume.w);
     tipWeight=lerp(smoothstep(.91-aa,.95+aa,r),tipWeight,volume.w);
     uv=lerp(flatUV,uv,volume.w);
   }
 }else{
   float r=length(uv);
   coverage=bladeCoverage(uv,r,bodies[2].w,blades,arc,aa)*rsqrt(max(.18,view));
   coverage*=smoothstep(.115-aa,.155+aa,r)*(1-smoothstep(.98-aa,1+aa,r));
   tipWeight=smoothstep(.91-aa,.95+aa,r);
 }
 float contrast=1+1.15*(1-smoothstep(.04,.15,bodies[2].w));
 float opacity=saturate(contrast*coverage)*bodies[4].w;
 clip(opacity-.0005);
 float3 paintColor=lerp(bodies[4].rgb,bodies[3].rgb,tipWeight);
 float3 tangent=normalize(b*uv.x-a*uv.y+a*1e-7);
 float3 blade=n*cos(pitch)+tangent*sin(pitch);
 if(dot(ray,blade)>0)blade=-blade;
 float direct;
 float3 lit=surfaceLight(i.pos,blade,paintColor,direct);
 // Broad reflection from painted blades, masked by the same vehicle
 // and cloud shadows as diffuse sunlight. Coverage integrates the glint.
 float3 reflected=reflect(ray,blade);
 float glint=saturate(dot(reflected,sun.xyz));
 glint*=glint; glint*=glint; glint*=glint; glint*=glint;
 float fresnel=1-saturate(-dot(ray,blade));
 lit+=direct*glint*glint*(.38+1.1*fresnel*fresnel)*smoothstep(0,.12,-dot(ray,blade));

 return float4(display(objectAir(lit,i.pos)).rgb,opacity);
}
#include "vehicles/raceta_display.hlsli"
Texture2D<float4> carViews[6]:register(t79);
float3 surveyPixel(int2 p){
 p=clamp(p,0,int2(511,319));
 uint packed=asuint(lighting[treadBase+4097+p.y*128+(p.x>>2)])[p.x&3];
 return float3((packed>>16)&255,(packed>>8)&255,packed&255)/255.;
}
float4 psPart(PartV i):SV_Target{
 if(bodies[0].w==6){
   float2 p=(i.uv*float2(.5,-.5)+.5)*float2(512,320)-.5;
   if(bodies[3].w>0)return rcHud(i.pos);
   // Docking lens, status strip and survey display share the world-space quad.
   if(bodies[3].w==-2)return display(bodies[4].rgb);
   if(bodies[3].w==-3)p.y=(p.y+.5)*.25-.5;
   [branch] if(bodies[3].w==-1 && p.y>=79.5){
      int2 at=clamp((int2)(p+.5),int2(0,80),int2(511,319));
      uint pixel=asuint(lighting[treadBase+4097+at.y*128+(at.x>>2)])[at.x&3];
      if(pixel==0){
         float2 uv=(p+float2(.5,-79.5))/float2(512,240);
         if(bodies[3].x<0)uv.x=1-uv.x;
         return float4(carViews[5].SampleLevel(linearS,clamp(uv,.003,.997),0).rgb,1);
      }
   }
   int2 q=(int2)floor(p);float2 t=frac(p);
   float3 ink=lerp(lerp(surveyPixel(q),surveyPixel(q+int2(1,0)),t.x),
                   lerp(surveyPixel(q+int2(0,1)),surveyPixel(q+1),t.x),t.y);
   return display(ink*ink*lerp(.38,.87,smoothstep(-.06,.25,sun.y)));
 }
 if(bodies[0].w==4)return rotorPaint(i);
 if(bodies[0].w==3)return float4(patch.w>0?bodies[4].rgb:pow(saturate(bodies[4].rgb),1/2.2),bodies[4].w);
 if(bodies[0].w==2){
   uint j=3+3*(uint)bodies[4].x;
   float3 rgb=max(0,bodies[1].rgb);
   float peak=max(max(rgb.r,rgb.g),rgb.b);
   float power=peak/(peak+1)*i.normal.y*i.normal.z;
   float night=1-smoothstep(-.12,.18,sun.y);
   float bloom=lerp(.42,1.3,night)*min(2.,.55+.06*sqrt(peak));
   return luminous(i.uv,i.normal.x,rgb/max(.0001,peak),power,bloom);
 }
 float3 n=normalize(i.normal);
 if(bodies[0].w==5){
   float3 face=normalize(cross(ddx(i.pos),ddy(i.pos)));
   n=normalize(lerp(n,face*sign(dot(face,n)),.84));
 }
 float4 tex=sceneryPaint(i);
 float3 c=bodies[4].rgb*tex.rgb;
 if(bodies[0].w==5){
    float3 local=i.pos-bodies[0].xyz;
    float2 plane=float2(local.x+.39*local.y,local.z-.72*local.y);
    float range=length(i.pos);
    c*=1+.56*soilDetail(plane*4,range*2)+.32*soilDetail(plane*29,range*6);
    c*=.76+.24*saturate(local.y/max(.01,length(bodies[3].xyz)));
    // Colour the original collidable survey boulders with the same material
    // as the adjacent fragments. Leave the collision silhouette unchanged.
    uint material=(uint)lighting[2].z;
    if(material!=0){
       float seed=frac(length(bodies[1].xyz)*17+length(bodies[3].xyz)*13);
       float2 bed=float2(local.x+.54*local.z,local.y+.12*local.z);
       c=lerp(c,geologyColor(seed,material,bed,n,range),.42);
    }
 }
 if(bodies[4].a==1)clip(tex.a-.25);
 if(bodies[0].w<0 && bodies[3].w!=0)n=bumpNormal(i.pos,n,dot(tex.rgb,float3(.2126,.7152,.0722))*bodies[3].w);
 if(bodies[2].w>0){
   float u=i.uv.x*bodies[2].w*.5;
   float rib=cos(2*pi*u)*(1-smoothstep(.1,.5,fwidth(u)));
   n=bumpNormal(i.pos,n,bodies[3].w*rib);
   c*=1+.12*rib;
 }
 float direct;
 float4 output=display(objectAir(surfaceLight(i.pos,n,c,direct,normalize(i.normal))+c*bodies[1].w,i.pos));
 output.a=bodies[4].a<1?bodies[4].a*tex.a:1;
 return output;
}



TextureCube<float4> localScenery:register(t89);
TextureCube<float4> localInterior:register(t98);
// Geometry over a transparent background. Filter coverage with RGB to keep
// distant silhouettes clean against the existing procedural atmosphere.
float3 sceneryReflection(float3 r,float3 fallback,float spread,float3 pos){
 if(lighting[irisBase+3].x==0)return fallback;
 float3 offset=pos-lighting[1].xyz;
 float fade=1-smoothstep(lighting[1].w,lighting[1].w+12,length(offset));
 if(fade<=0)return fallback;
 // At parking height, intersect downward rays with the local ground plane.
 // This keeps nearby pavement markings aligned across the windshield and doors.
 float height=geo.w+lighting[1].y;
 if(r.y<-.025 && height>.15 && height<25){
   float3 hit=offset+r*(max(.05,height+offset.y)/(-r.y));
   float weight=smoothstep(.025,.16,-r.y)*(1-smoothstep(12.,25.,height));
   r=normalize(lerp(r,normalize(hit),weight));
 }
 float4 sampleColor=localScenery.SampleLevel(linearS,r,0);
 if(spread>0){
   float3 a=normalize(cross(r,abs(r.y)<.95?float3(0,1,0):float3(1,0,0)));
   float3 b=cross(r,a)*spread;
   a*=spread;
   sampleColor=(2*sampleColor+localScenery.SampleLevel(linearS,r+a,0)+localScenery.SampleLevel(linearS,r-a,0)
               +localScenery.SampleLevel(linearS,r+b,0)+localScenery.SampleLevel(linearS,r-b,0))/6;
 }
 return lerp(fallback,sampleColor.rgb+fallback*(1-saturate(sampleColor.a)),fade);
}
struct MeshV {
 float4 clip:SV_Position;
 float3 normal:NORMAL;
 float2 uv:TEXCOORD;
 float4 color:COLOR;
 float3 pos:POSITION;
};
MeshV vsMesh(float3 pos:POSITION,float3 normal:NORMAL,float2 uv:TEXCOORD,float4 color:COLOR){
 float3x3 basis=float3x3(bodies[1].xyz,bodies[2].xyz,bodies[3].xyz);
 MeshV o;
 o.pos=bodies[0].xyz+mul(pos,basis);
 o.clip=projectObject(o.pos);
 // Apply inverse transpose of wing shear before ordinary scaling.
 if(bodies[1].w==-8192){
   float2 shear=float2(dot(basis[0],basis[2]),dot(basis[1],basis[2]))/dot(basis[2],basis[2]);
   normal.xy-=shear*normal.z;
   basis[0]-=shear.x*basis[2];
   basis[1]-=shear.y*basis[2];
 }
 o.normal=mul(normal/float3(dot(basis[0],basis[0]),dot(basis[1],basis[1]),dot(basis[2],basis[2])),basis);
 o.uv=uv+bodies[4].xy;
 o.color=color;
 return o;
}
#include "terrain/station_finish.hlsli"
void psShadow(MeshV i){
 uint code=(uint)round(max(0,i.color.a));
 if(i.color.a>=0 && (code&8192)==0 && (code&127)<32)
   clip(paint[NonUniformResourceIndex((uint)bodies[3].w+(code&31)+((code>>15)<<5))].SampleGrad(linearS,frac(i.uv),ddx(i.uv),ddy(i.uv)).a-.25);
}
// Invert the UV Jacobian. Its determinant sign preserves mirrored UV islands.
// Use the transformed position so animated parts and nonuniform scales track the surface.
float3 mappedNormal(float3 n,float3 px,float3 py,float2 dx,float2 dy,float2 xy,float strength){
 float det=dx.x*dy.y-dy.x*dx.y;
 float3 t=(px*dy.y-py*dx.y)*sign(det);
 float3 b=(py*dx.x-px*dy.x)*sign(det);
 t-=n*dot(t,n);
 if(dot(t,t)<1e-24 || dot(b,b)<1e-24)return n;
 t=normalize(t);
 float3 side=cross(n,t);
 side*=sign(dot(side,b));
 float z=sqrt(max(.0001,1-dot(xy,xy)));
 return normalize(n*z+strength*(t*xy.x+side*xy.y));
}
#include "effects/optics.hlsli"
#include "vehicles/cabin.hlsli"
// Shared by ship and visiting meshes. The volume moves with the hull.
static const uint hangarBase=cab+7;
float4 hangarSlice(uint k,float2 f){
 return lerp(lerp(lighting[k],lighting[k+1],f.x),lerp(lighting[k+133],lighting[k+134],f.x),f.y);
}
static const uint islandBase=hangarBase+5+133*27*9, plotBase=islandBase+31*32*39;
// A 3-D field supports multiple surfaces above the same XY position.
static const uint hullBase=plotBase+19+5*640*400/4,hullEnd=hullBase+48*144*36;
float hullPair(uint k,uint j,float u){
 float4 t=lighting[k];
 return lerp(t[j],j==3?lighting[k+1].x:t[(j+1)&3],u);
}
float hullPlane(uint k,uint j,float2 f){
 return lerp(hullPair(k,j,f.x),hullPair(k+48,j,f.x),f.y);
}
float3 hullWash(float3 pos,float3 normal,float3 albedo){
 float gain=lighting[cab+5].w;
 if(gain<=0)return 0;
 float3 pointLocal=cabPos(pos);
 float3 uv=(pointLocal+float3(16,14.4,3.6))*5;
 if(any(uv<0)||any(uv>=float3(191,143,35)))return 0;
 uint3 a=uint3(uv);float3 f=frac(uv);
 uint k=hullBase+(a.x>>2)+48*(a.y+144*a.z);
 float irradiance=lerp(hullPlane(k,a.x&3,f.xy),hullPlane(k+48*144,a.x&3,f.xy),f.z);
 float side=abs(pointLocal.y);
 float3 N=toCab(normal);N.y*=sign(pointLocal.y);
 float3 L=normalize(float3(-6.5,9.2,1.4)-float3(pointLocal.x,side,pointLocal.z));
 irradiance*=lerp(1,.055+.86*saturate(dot(N,L)),smoothstep(8.3,9.35,side));
 return gain*float3(.51,.79,1)*(.06+albedo)*1.65*irradiance;
}
float4 islandSlice(uint k,float2 f){
 return lerp(lerp(lighting[k],lighting[k+1],f.x),lerp(lighting[k+31],lighting[k+32],f.x),f.y);
}
float3 navPixel(uint2 p){
 uint v=asuint(lighting[plotBase+19+p.y*160+p.x/4])[p.x%4];
 float3 srgb=float3(v>>16&255,v>>8&255,v&255)/255.;
 return srgb*srgb;
}
float3 shipNav(float2 uv,uint page){
 [branch]if(lighting[plotBase+18].y<.5)return .009.xxx;
 float2 p=clamp(uv*float2(640,400)-.5,0,float2(638.999,398.999));
 uint2 t=uint2(p)+uint2(0,page*400);
 float2 f=frac(p);
 float3 c=lerp(lerp(navPixel(t),navPixel(t+uint2(1,0)),f.x),
               lerp(navPixel(t+uint2(0,1)),navPixel(t+1),f.x),f.y);
 float day=smoothstep(-.09,.17,sun.y);
 return c*lighting[plotBase+17].x*lerp(float3(.37,.24,.17),1.28.xxx,day);
}
// Compact range readout in the upper corners of the port repeater.
float scopeNumber(float2 p,int value,int decimals){
 if(p.x>=3 && p.x<4 && p.y>=4 && p.y<5)return 1;
 if(p.x>=4)p.x-=1;
 int slot=int(floor(p.x/4));
 if(slot<0 || slot>decimals || p.y<0 || p.y>=5)return 0;
 int digit=(value/(slot==decimals?1:slot==decimals-1?10:slot==decimals-2?100:1000))%10;
 const uint masks[10]={31599,11415,29671,29647,23497,31183,31215,29257,31727,31695};
 int x=int(floor(p.x))-4*slot;
 if(x<0 || x>2)return 0;
 return (masks[digit]>>(14-int(p.y)*3-x))&1;
}
float3 shipTraffic(float2 uv){
 float2 p=(uv-.5)*float2(2,-2);
 float r=length(p),w=max(.003,fwidth(r));
 float4 data=lighting[plotBase];
 float angle=atan2(p.x,p.y);
 float ring=bar(repeatDist(r,.23),.003,w);
 float spoke=bar(min(abs(p.x),abs(p.y)),.002,w);
 float tick=bar(sin(angle*18)*r,.079,w*18)*smoothstep(.86,.89,r);
 float north=bar(sin(angle+data.z)*r,.012,w)*step(.78,r)*step(0,cos(angle+data.z));
 float trail=exp(-13*frac(data.y/6-angle/6.2831853));
 float3 ink=float3(.12,.95,.68)*(.32*ring+.23*spoke+.55*tick+.29*trail);
 ink+=float3(1,.53,.13)*(north+bar(r,.016,w));
 [loop]for(int i=0;i<(int)data.x;i++){
    float4 contact=lighting[plotBase+1+i];
    float2 d=p-contact.xy*(.92/data.w),v=contact.zw*(.92*6/data.w);
    float lineDist=length(d-v*saturate(dot(d,v)/max(.00001,dot(v,v))));
    ink+=float3(.63,1,.28)*(bar(length(d),.021,w)+.6*bar(lineDist,.004,w));
 }
 float2 cell=uv*86-2;
 int range=data.w<900?25:data.w<3000?100:400;
 float digits=scopeNumber(cell,range,2)+scopeNumber(cell-float2(66,0),(range*10+2)/4,3);
 return (.007.xxx+float3(0,.023,.025)+ink*bar(r,.94,w)+float3(.47,.98,.78)*digits)*(.29+.71*smoothstep(-.08,.19,sun.y))*lighting[plotBase+17].x;
}
float3 hangarLight(float3 pos,float3 normal,inout float3 lamp,float3 ray,float3 orm,out float3 gloss){
 gloss=0;
 float4 origin=lighting[hangarBase];
 [branch]if(origin.w==0)return 0;
 float3x3 axes=float3x3(lighting[hangarBase+1].xyz,lighting[hangarBase+2].xyz,lighting[hangarBase+3].xyz);
 float3 p=mul(axes,pos-origin.xyz);
 float3 q=float3(-p.y,p.x,p.z)-float3(9.14,-9,10.4604)*3.87096;
 bool gallery=q.z>=-18.22 && q.z< -15.24 && q.x> -20.6 && q.x<.34 && q.y< -5.44 && (q.y> -6.85 || (q.x< -19.13 && q.y> -9.8));
 bool trunk=q.x>.23 && q.x<3.3 && q.y< -5.29 && q.y> -11.56 && q.z> -18.2 && q.z<5.07;
 bool ladder=q.x> -23.52 && q.x< -20.48 && q.y< -8.25 && q.y> -14.48 && q.z> -30.71 && q.z< -15.78;
 bool room=q.y> -5.36 && q.y<1.56 && q.x> -1.61 && q.x<6.14 && q.z> -15.18 && q.z< -3.21;
 bool lookout=q.z> -6.09 && q.z< -3.34 && q.x< -1.55 && q.x> -5.58 && q.y> -2.43 && q.y<1.94 && length(float2(min(q.x+3.36,0),q.y+.26))<2.26;
 bool watch=lookout || (q.y> -5.36 && q.y<2.68 && ((q.z>2.65 && q.z<5.08 && q.x> -5.24 && q.x<3.31) || (q.z> -2.73 && q.z< -.27 && q.x> -4.77 && q.x<8.93)));
 bool aft=q.y< -5.36 && q.y> -26.31 && q.x> (q.y< -21.68?1.06:q.y< -18.58?-1.01:-1.66) && q.x<6.09 && q.z> -15.18 && q.z<5.07 && !trunk;
 watch=watch || (aft && q.x>.085 && q.x<3.355 && q.y< -13.44 && q.y> -19.27 && (q.z> -2.73 || (q.z> -12.16 && q.z< -9.72)));
 [branch]if(gallery||trunk||ladder||room||watch||aft){
    float day=smoothstep(-.08,.18,sun.y);
    float mode=lighting[plotBase+17].y;
    float white=watch?(mode==0?day:step(1.5,mode)):1;
    float3 tint=lerp(float3(.65,.042,.014),float3(.92,.965,1),white);
    lamp*=tint;
    float2 span=gallery?float2(3,1.4):float2(2.84,1.85);
    float2 dist=(frac((q.xy+float2(.68,.82))/span+.5)-.5)*span;
    if(aft)dist=(frac((q.xy+float2(1.1,.24))/float2(2.83,3.03)+.5)-.5)*float2(2.83,3.03);
    return tint*(.19+.38*exp2(-dot(dist,dist))+.15*mul(axes,normal).z+(watch?.28*day:0));
 }
 [branch]if(p.z>24){
    bool bridge=q.y> -5.3 && q.z>-.12;
    // Keep the original roof lip and the underside of the bridge out of the light grid.
    float rake=saturate((q.z-1.343)/1.0552);
    // Port aft chamfer joins (-4.771,-.486) to (-3.136,-2.117).
    float left=max(-4.78-.48*rake,-5.28-q.y-.96*rake);
    if(q.y< -2.12-.59*rake)left=-1.79;
    float right=q.y< -2.34?10.92:8.95+.47*rake;
    if(bridge ? (q.z<-.01 || q.z>2.41 || q.x<left || q.x>right || q.y>2.71+.7*rake ||
                 q.y+abs(q.x-2.08)>8.9+.99*rake)
              : (q.y> -5.25 || q.y< -11.56 || q.x< -2.15 || q.x>3.31 || q.z< -15.26 || q.z>2.39))return 0;
    float3 u=clamp((q+float3(5,12,16))*2,0,float3(29.999,30.999,37.999));
    uint3 j=uint3(u);
    float3 f=frac(u);
    uint k=islandBase+j.x+31*(j.y+32*j.z);
    float4 pool=lerp(islandSlice(k,f.xy),islandSlice(k+31*32,f.xy),f.z);
    float day=smoothstep(-.08,.18,sun.y);
    float3 tint=lighting[hangarBase+4].rgb;
    if(bridge){
       float2 setting=lighting[plotBase+17].xy;
       float white=setting.y==0?day:step(1.5,setting.y);
       tint=lerp(float3(.51,.036,.012),tint,white);
       lamp*=q.z>2.18?lerp(float3(.56,.028,.009),1,white):setting.x*lerp(float3(.65,.48,.35),1,day);
       // Shielded amber task light under the overhead repeater.
       float3 d=q-float3(.22,.39,1.14);
       tint+=float3(.58,.32,.11)*exp2(-1.6*dot(d,d))*(1-day)*setting.x;
       float edge=exp2(-4*abs(q.z-.08))*exp2(-3*abs(q.y+5.14));
       tint+=float3(.8,.068,.01)*edge*(1-day);
    }
    float contact=1;
    if(bridge && abs(q.z)<.025){
       float2 desk=max(0,abs(q.xy-float2(.21,.35))-float2(.60,.345));
       float seat=length(float2(min(abs(q.x-3.5),abs(q.x-7.3)),q.y-.36))-.32;
       float2 aft=max(0,float2(min(abs(q.x+.52),abs(q.x-4.14)),abs(q.y+4.76))-float2(1.16,.44));
       contact=.17+.83*smoothstep(0,.38,min(min(seat,length(desk)),length(aft)));
    }
    float3 N=mul(axes,normal);
    float3 light=tint*(.15+.19*saturate(pool.w)+min(1.5,max(0,dot(pool.xyz,N))));
    [branch]if(bridge){
       // Indirect sky from three window banks. Both eyes use the same ship-space field.
       float3 n=float3(-N.y,N.x,N.z);
       float3 edgeDist=max(0,float3(2.692-q.y,q.x+4.771,8.932-q.x));
       float3 sky=exp2(-.38*edgeDist)*saturate(.65+.38*float3(n.y,-n.x,n.x)+.2*n.z);
       float3 bounce=float3(.64,.82,1.05)*(.26+.86*dot(sky,1.xxx))+.18;
       float3 S=mul(axes,sun.xyz);
       float3 d=float3(-S.y,S.x,S.z);
       // Project the solar ray through the nearest bank and its vertical dividers.
       float3 slope=float3(.664,.449,.447);
       float3 windows=max(0,edgeDist+slope*(q.z-1.343))/max(.001,float3(d.y,-d.x,d.x)-slope*d.z);
       float t=min(windows.x,min(windows.y,windows.z));
       float3 at=q+d*t;
       float h=saturate((at.z-1.343)/1.0552);
       float post=windows.x==t?(at.x+4.0757+.3634*h)*11/(12.311+.728*h):
                  (windows.y==t?(at.y+.486+.264*h)*3/(2.41+.617*h):(at.y+2.341)*4/(4.262+.357*h));
       float sunPatch=smoothstep(1.34,1.45,at.z)*(1-smoothstep(2.28,2.4,at.z))*smoothstep(.01,.105,abs(frac(post+.5)-.5));
       float2 task=float2(min(abs(q.x+.19),abs(q.x-4.57)),q.y+4.7);
       float desk=exp2(-7*dot(task,task)-9*abs(q.z-1.04));
       light+=day*(bounce+float3(1,.89,.72)*sunPatch*saturate(dot(d,n))*1.45);
       light+=float3(1,.8,.52)*desk*.78*lighting[plotBase+17].x;
       float3 R=mul(axes,reflect(ray,normal));
       float band=exp2(-9*abs(R.z-.15))*saturate(.5+R.x);
       float grazing=pow(1-saturate(dot(-ray,normal)),4);
       gloss=day*float3(.73,.88,1)*(.16+band)*(1-orm.g)*(.024+.14*grazing+.39*orm.b)*contact;
       if(abs(q.z)<.025){
          float view=smoothstep(.11,.3,R.z)*(1-smoothstep(.43,.67,R.z));
          gloss+=float3(.08,.11,.15)*view*day*contact*(1-orm.g)*saturate(R.x+.5);
       }
    }
    return light*contact;
 }
 float3 edge=min(p-float3(-150,-26,9),float3(114,26,21)-p);
 [branch]if(any(edge<=0))return 0;
 float3 u=min((p+float3(150,26,-9))/float3(2,2,1.5),float3(131.999,25.999,7.999));
 uint3 j=uint3(u);
 float3 f=frac(u);
 uint k=hangarBase+5+j.x+133*(j.y+27*j.z);
 float4 light=lerp(hangarSlice(k,f.xy),hangarSlice(k+133*27,f.xy),f.z);
 float fade=smoothstep(0,4,min(edge.x,edge.y))*smoothstep(0,.75,edge.z);
 float direct=max(0,dot(light.xyz,mul(axes,normal)));
 float bounce=.14+.16*min(1,light.w);
 float contact=1;
 if(p.z<9.88 && abs(p.y)>13){
    float3 stations=p.y>0?float3(-76,-44,14):float3(-69,-39,23.5);
    float3 d=abs(p.x-stations);
    float2 outside=max(0,float2(min(d.x,min(d.y,d.z)),abs(abs(p.y)-14.91))-float2(2.19,.58));
    contact=.23+.77*smoothstep(0,.68,length(outside));
 }
 return lighting[hangarBase+4].rgb*fade*contact*(bounce+min(direct,3.5));
}
// RecoveryTile is an eight-metre square in ship space, independent of atlas seams.
float3 recoverySurface(float3 atlas,float2 uv,float2 dx,float2 dy,inout float3 orm,bool lift,bool hazard){
 float2 p=uv*float2(8,-8);
 float2 q=float2(p.x+22.95+.1512*p.y,p.y-.1512*p.x);
 float2 a=dx*float2(8,-8),b=dy*float2(8,-8);
 float2 du=float2(a.x+.1512*a.y,a.y-.1512*a.x);
 float2 dv=float2(b.x+.1512*b.y,b.y-.1512*b.x);
 float2 fw=max(.001,abs(du)+abs(dv));
 float weather=pavementMap(p,a,b,float2(.029,.014)).g-.5;
 float4 grain=pavementMap(p,a,b,float2(.51,.51))-.5;
 float x=abs(q.x+.024*grain.g+.013*grain.r);
 float wear=weather*.45+grain.g*.22+grain.r*.42;
 float patchiness=.045*(frac(floor(p.x*.5)*.618)-.5)*(1-smoothstep(.3,2,fw.x));
 float3 base=float3(.105,.114,.124)*(1+wear+patchiness);
 [branch]if(lift){
    // Diagonal painted edge, filtered by pixel footprint to limit VR shimmer.
    if(hazard){
       float f=(p.x-p.y)/.78;
       float footprint=(abs(a.x-a.y)+abs(b.x-b.y))/.78;
       float width=clamp(.5*footprint,.004,.24);
       float gold=smoothstep(.25-width,.25+width,abs(frac(f)-.5));
       gold=lerp(gold,.5,smoothstep(.32,1.,footprint));
       float3 stripe=lerp(float3(.57,.036,.012),float3(.97,.59,.036),gold);
       base=lerp(base,stripe,saturate(.82+wear*.42));
       orm.g-=.085;
    }else if(p.x<0){
       // Port lift 4. Reconstruct its faded guide, transverse stop and three
       // open rectangles from the original plate artwork in ship metres.
       float2 pixel=max(.001,abs(a)+abs(b));
       float guide=bar(p.x+35.75+.25*(p.y+103),.19,pixel.x+.25*pixel.y)
                   *bar(repeatDist(p.y+105.35,4.9),1.19,pixel.y);
       float stopLine=bar(p.y+106.42,.38,pixel.y)*smoothstep(30.6,31.1,-p.x);
       float r=min(abs(p.y+108.7),abs(p.y+117.2))-2.51;
       r=min(r,abs(p.y+125.05)-1.46);
       float outline=bar(max(abs(p.x+37.45)-.36,r),.067,max(pixel.x,pixel.y));
       float ink=max(.62*guide,max(.43*stopLine,.74*outline));
       base=lerp(base,float3(.74,.76,.72),ink*saturate(.75+wear+.25*grain.g));
       orm.g-=.07*ink;
    }
    base*=lerp(.16,1,smoothstep(.26,.93,orm.r));
    return lerp(base,float3(.29,.30,.31),orm.b);
 }
 float zone=(1-smoothstep(19,22,x))*(1-smoothstep(102,109,p.y));
 float4 track=pavementMap(q,du,dv,float2(.32,.005));
 float3 color=lerp(atlas*(1+wear),base,zone);
 float lanes=exp(-.66*(x-2.7)*(x-2.7))+.36*exp(-2*x*x);
 float rubber=lanes*smoothstep(-157,-102,q.y)*(1-smoothstep(-82,38,q.y))
              *saturate(.65+(track.g-.5)*1.95+(track.r-.5)*.72);
 float edge=bar(x-12.45,.19,fw.x);
 float block=bar(x-11.65,.86,fw.x)*bar(repeatDist(q.y+176,28),3.7,fw.y);
 float foul=bar(x-18.25,.17,fw.x)*bar(repeatDist(q.y,3),.92,fw.y);
 float white=max(max(edge,block),foul);
 float center=bar(x,.40,fw.x);
 float border=bar(x,.61,fw.x);
 // Lines through the four XMLArresterWire anchor pairs in deck metres.
 float4 wireOffset=p.y-p.x*float4(.142738,.148505,.146506,.146243)
                         +float4(72.1095,88.3539,104.7103,121.7794);
 float2 nearest=min(abs(wireOffset.xy),abs(wireOffset.zw));
 float wire=min(nearest.x,nearest.y);
 float tick=bar(wire,.22,fw.y)*bar(x-12.45,1.5,fw.x);
 float3 paint=lerp(float3(.82,.81,.74),float3(.99,.66,.035),center);
 paint=lerp(paint,float3(.68,.044,.016),tick);
 float chips=smoothstep(.24,.46,grain.g+.46*grain.r+.23*weather);
 float opacity=saturate(.82+weather*.38+grain.g*.32+grain.r*.24-.62*chips);
 float mark=max(max(white,center),tick)*zone;
 color=lerp(color,color*.22,max(border,bar(x-12.45,.29,fw.x))*zone);
 color=lerp(color,paint,mark*opacity);
 orm.g-=.095*mark+.13*rubber;
 color*=1-.73*rubber;
 color*=lerp(.16,1,smoothstep(.26,.93,orm.r));
 return lerp(color,float3(.29,.30,.31),orm.b);
}
float4 psMesh(MeshV i):SV_Target{
 float3 px=ddx(i.pos),py=ddy(i.pos);
 float2 dx=ddx(i.uv),dy=ddy(i.uv);
 float3 c=i.color.rgb;
 bool hasORM=i.color.a>=0 && i.color.r<=-.99;
 bool recovery=hasORM && i.color.g < -48;
 bool lift=recovery && i.color.g < -96;
 bool hazard=lift && i.color.g < -160;
 float2 detail=recovery ? i.color.gb+float2(hazard?192:lift?128:64,0) : i.uv;
 float2 tx=ddx(detail),ty=ddy(detail);
 float3 orm=float3(1,1,0);
 [branch]if(hasORM){
   uint slot=(uint)bodies[3].w+(uint)round(-i.color.r-1);
   orm=paint[NonUniformResourceIndex(slot)].SampleGrad(linearS,frac(detail),tx,ty).rgb;
   c=recovery?1:i.color.g;
 }
 float emission=0;
 float3 n=normalize(i.normal);
 float3 ray=normalize(i.pos-eyeOffset());
 if(bodies[2].w<0) return float4(.12,.52,.85,1)*(.72+.28*abs(dot(n,ray)));
 [branch]if(abs(i.color.a+46)<.25)return display(shipTraffic(i.uv));
 [branch]if(i.color.a< -46.75 && i.color.a> -51.25)return display(shipNav(i.uv,(uint)round(-47-i.color.a)));
 [branch] if(i.color.a<=-39.5 && i.color.a>=-43.5){
   uint panel=i.color.a< -42.5?1:i.color.a< -41.5?3:i.color.a< -40.5?2:0;
   float2 size=float2(panel==3?238:panel==2?732:1200,340);
   float aa=clamp(max(length(dx*size),length(dy*size)),.70,7.);
   float3 ink=0;
   if(lighting[bridgeBase-1].x>0)ink=rcInk(panel,saturate(i.uv)*size,aa);
   // Diffuse substrate, emissive pixels and a coated cover share the real mesh.
   if(dot(n,ray)>0)n=-n;
   float direct;
   float3 substrate=surfaceLight(i.pos,n,float3(.017,.024,.034),direct);
   if(cabinMesh() && patch.z==1)substrate=max(0,substrate-float3(.017,.024,.034)*earthFill(i.pos,n,sun.y,smoothstep(-.12,.16,sun.y))*smoothstep(12000,65000,geo.z+i.pos.y));
   float3 r=reflect(ray,n);
   float edge=pow(1-saturate(dot(n,-ray)),5);
   float3 F=float3(.024,.033,.047)+.55*edge;
   float day=smoothstep(-.09,.24,sun.y);
   float3 dome=lerp(float3(.12,.095,.075),float3(.45,.62,.88),smoothstep(-.08,.22,r.y));
   float3 env=cabinMesh()?cabReflection(i.pos,r,flightEnv(r,i.pos,dome*(.012+day),.012)):sceneryReflection(r,dome*(.012+day),.012,i.pos);
   if(cabinMesh())substrate=cabinLight(i.pos,n,ray,float3(.017,.024,.034),substrate,0,false);
   float sigma=.0011+.12*(dot(ddx(r),ddx(r))+dot(ddy(r),ddy(r)));
   float glint=direct*exp(-dot(r-sun.xyz,r-sun.xyz)/sigma)*.003/sigma;
   float drive=lighting[bridgeBase-1].y*(.27+.76*day+.43*direct);
   float3 glow=ink*ink*drive;
   return display((substrate+glow)*(1-F)+F*env+glint*float3(1,.94,.84));
 }
 if(bodies[4].w>0){
   float grazing=pow(1-saturate(abs(dot(ray,n))),5);
   float3 reflected=reflect(ray,n);
   if((patch.z==2 || patch.z==3) && abs(i.color.a+1.125)<.001){
      float3x3 frame=float3x3(bodies[1].xyz,bodies[2].xyz,bodies[3].xyz);
      return habitatPane(mul(frame,i.pos-bodies[0].xyz),mul(frame,n),mul(frame,ray),max(length(px),length(py)));
   }
   // Preserve the combiner coating and projected HUD, including its sky disc.
   if(bodies[4].w>.02){
     float3 env=lerp(float3(.12,.14,.15)*smoothstep(-.1,.2,sun.y),cloudReflection(reflected,sky(reflected,true)),smoothstep(-.15,.15,reflected.y));
     float4 glass=float4(display(env*float3(.68,1,.84)).rgb,min(.035,bodies[4].w)+.075*grazing);
     if(bodies[4].w>1)return opticalGlass(ray,glass);
     return glass;
   }
   // Glass-only vertex data baked by native_mesh.h. Legacy batches remain two-sided.
   int profile=i.color.a<=-20 ? int(round(-20-i.color.a)) : 1;
   float3 optics=i.color.a<=-20 ? i.color.rgb : float3(1,1,bodies[4].w);
   // A shell has opposing faces in one mesh. A single-sheet window can
   // be authored with either winding, so use the camera role for its interior.
   bool mounted=bodies[4].z<0;
   bool shell=profile==7;
   bool paired=profile==2 || profile==3 || shell;
   if(paired)clip(-dot(ray,n));
   bool gauge=profile==4, lens=profile==5;
   bool bridgePane=profile==8;
   bool occupied=mounted && !gauge && !lens && !bridgePane;
   bool inside=occupied || profile==3 || ((profile==1 || bridgePane) && dot(ray,n)>0);
   float f0=lens?.055:.04;
   float F=f0+(1-f0)*grazing;
   // Uncoated paired acrylic has two reflecting interfaces. Sum the internal
   // bounces once on the outward sheet, with absorption across the round trip.
   if((profile==2 || shell) && !inside && lighting[irisBase+3].x>0){
     float t=1-optics.z;
     F+=F*(1-F)*(1-F)*t*t/max(1e-5,1-F*F*t*t);
   }
   float day=smoothstep(-.12,.16,sun.y);
   float3 ground=lerp(float3(.16,.155,.14),float3(.065,.072,.08),saturate(-reflected.y*2))*day;
   float3 env=ground;
   // A dim cabin and broad overhead light on anti-reflective gauge covers.
   // No exterior horizon or direct solar disc across dial markings.
   if(gauge){
     // Soft upper window edge widened by the reflected pixel footprint.
     float h=reflected.y;
     float blur=.035+.5*fwidth(h);
     float window=smoothstep(-.025-blur,-.025+blur,h)*(1-smoothstep(.065,.32,h));
     float3 cabin=lerp(float3(.045,.05,.055),float3(.21,.28,.36),window);
     return float4(cabin*day,saturate(optics.x*(.018+.085*grazing)));
   }
   [branch] if(reflected.y>-.05 && !inside){
     float3 dome=cloudReflection(reflected,sky(reflected,true,false));
     env=lerp(ground,dome,smoothstep(-.05,.055,reflected.y));
   }
   if(occupied){
     // Missing rays must never substitute scenery through the fuselage.
     float3 dim=float3(.022,.025,.029)*day;
     if(cabinMesh())env=cabReflection(i.pos,reflected,dim);
     else if(bodies[4].z < -1.5){
        float4 interior=localInterior.SampleLevel(linearS,reflected,0);
        env=interior.rgb+dim*(1-saturate(interior.a));
     }else env=dim;
   }else if(cabinMesh()){
     env=flightEnv(reflected,i.pos,env,0);
     if(inside)env=cabReflection(i.pos,reflected,env);
   }else if(!inside)env=sceneryReflection(reflected,env,0,i.pos);
   // Convolve a small solar lobe with the reflected pixel footprint.
   float3 rx=ddx(reflected),ry=ddy(reflected);
   float width2=(lens?.00065:.00042)*max(.1,optics.y*optics.y);
   float variance=width2+.12*(dot(rx,rx)+dot(ry,ry));
   float3 delta=reflected-sun.xyz;
   float d2=dot(delta,delta);
   float space=smoothstep(12000,50000,geo.z+i.pos.y);
   float solar=lerp(smoothstep(0,.09,sun.y),orbitalSun(geo.z+i.pos.y),space);
   [branch] if(!inside && solar>0 && d2<16*variance){
     float beam=visibility(i.pos,n)*solar;
     float3 color=lerp(float3(1,.43,.16),float3(1,.97,.91),max(space,smoothstep(0,.24,sun.y)));
     env+=color*beam*(width2/variance)*(64*exp(-d2/variance)+3.5*exp(-.25*d2/variance));
   }
   // Bridge windows have outward normals and share one two-sided sheet.
   // Exterior tint must also work in walk, flyby and distant views without a lighting grid.
   [branch]if(bridgePane){
      float2 edge=min(i.uv,1-i.uv);
      float salt=exp2(-95*max(0,min(edge.x,edge.y)));
      optics.z+=.05*salt;
      if(inside){
         optics.x+=.32;
         optics.z+=.014*day;
      }else{
         float horizon=1-smoothstep(.01,.38,abs(reflected.y));
         float3 coat=lerp(float3(.052,.132,.188),float3(.225,.323,.38),horizon);
         float rim=exp2(-36*max(0,min(edge.x,edge.y)));
         env=lerp(env,coat*day,.68)+day*(salt+rim*.35)*float3(.24,.31,.34);
         optics.z=lerp(.065,.986,day);
         optics.x=lerp(.64,2.85,day);
      }
   }
   // Manual wet-glass preview on the forward bridge panes only.
   [branch]if(lighting[plotBase+17].z>0){
      float3x3 axes=float3x3(lighting[hangarBase+1].xyz,lighting[hangarBase+2].xyz,lighting[hangarBase+3].xyz);
      float3 q=mul(axes,i.pos-lighting[hangarBase].xyz);
      float h=(q.z-10.4604*3.87096-1.343)/1.0552;
      float width=12.311+.728*h;
      float2 pane=float2(-q.y-9.14*3.87096+4.0757+.3634*h,q.z-10.4604*3.87096);
      if(abs(q.x+9*3.87096-2.6917-.701*h)<.015 && pane.x>0 && pane.x<width && h>0 && h<1){
         float t=lighting[plotBase+18].x;
         float2 z=float2(frac(pane.x*11/width)*width/11-.24,(2.293-pane.y)*1.2);
         float angle=atan2(z.x,z.y);
         float wipe=lighting[plotBase+17].w*step(.06,angle)*step(angle,.81)*step(.36,length(z))*step(length(z),1.07);
         // Most recent outbound or return pass, in fractions of a cycle.
         float phase=lighting[plotBase+18].z/6.2831853;
         float pass=acos(clamp(1-2*(angle-.12)/.66,-1,1))/6.2831853;
         float age=min(frac(phase-pass),frac(phase+pass));
         wipe*=1-.64*smoothstep(.03,.77,age);
         float2 cell=pane*float2(39,32)+float2(0,t*.375);
         float2 jitter=frac(sin(float2(8.1,5.9)*dot(floor(cell),float2(29.2,17.3)))*258.6);
         float2 bead=(frac(cell)-.22-.56*jitter)*float2(1,1.16);
         float wet=(1-.96*wipe)*smoothstep(.17,.68,jitter.x)*(1-smoothstep(.11,.20,length(bead)));
         env+=wet*(.10+day)*max(0,.68-5*bead.y);
         optics.x+=wet*.98;
         optics.z+=wet*.36;
      }
   }
   // SRC_ALPHA blending in linear light with independent neutral absorption.
   float reflection=saturate(optics.x*(inside ? .009+.12*grazing : F));
   float alpha=reflection+(1-reflection)*optics.z;
   return float4(display(env*(reflection/max(alpha,1e-6))).rgb,alpha);
 }
 float opacity=1;
 uint code=(uint)round(max(0,i.color.a));
 uint normalId=(code>>7)&63;
 if(i.color.a>=0 && (code&8192)==0 && !lift){
   uint material=code&127;
   if(material>=64 && material<96){
     uint slot=min(5u,material-64);
     if(bodies[1].w<.5 || (((uint)bodies[2].w & (1u<<slot))==0))return float4(.014,.017,.02,1);
     float2 uv=i.uv;
     uint base=237+3*4096+33+4*slot; // GPU::mirrorBase, after weather
     float4 crop=lighting[base+3];
     if(crop.z>0){
       float3 v=mul(float3x3(lighting[base].xyz,lighting[base+1].xyz,lighting[base+2].xyz),ray);
       uv=.5+(v.xy/max(.001,v.z)-crop.xy)*crop.zw;
     }
     return float4(carViews[NonUniformResourceIndex(slot)].SampleLevel(linearS,clamp(uv,.003,.997),0).rgb,1);
   }
   float4 tex=paint[NonUniformResourceIndex((uint)bodies[3].w+(material&31)+((code>>15)<<5))].SampleGrad(linearS,frac(i.uv),dx,dy);
   if(material>=32)emission=tex.a*(material>=96?1:bodies[0].w);else if(bodies[4].w<0)opacity=tex.a;else clip(tex.a-.25);
   c*=tex.rgb;
 }
 [branch]if(recovery)c=recoverySurface(c,detail,tx,ty,orm,lift,hazard);
 float strength=lighting[198].w;
 [branch]if(normalId>0 && strength>0){
   uint index=(uint)bodies[3].w+96+normalId-1;
   float2 xy=paint[NonUniformResourceIndex(index)].SampleGrad(linearS,frac(detail),tx,ty).rg*2-1;
   n=mappedNormal(n,px,py,tx,ty,xy,strength);
 }
 // Retain explicit luminance relief on materials without a normal map.
 else if(bodies[4].z!=0){
   float h=dot(c,float3(.2126,.7152,.0722))*bodies[4].z;
   n=bumpNormal(i.pos,n,h);
 }
 float direct;
 float3 lampRGB=emission;
 float3 shipSpec=0,shipFill=0;
 bool shell=hasORM && !recovery && i.color.b<0;
 [branch]if(!shell)shipFill=hangarLight(i.pos,n,lampRGB,ray,orm,shipSpec);
 // Normal maps shade the surface but do not change its shadow-map depth.
 float3 lit=surfaceLight(i.pos,n,c,direct,normalize(i.normal))+c*(lampRGB+shipFill);
 [branch]if(recovery && !lift && sun.y<.10){
    float2 p=detail*float2(8,-8);
    float x=abs(p.x+22.95+.1512*p.y);
    float dy=repeatDist(p.y+187,5);
    float end=smoothstep(-190,-187,p.y)*(1-smoothstep(103,106,p.y));
    float2 d=float2(x,x-12.45);
    float2 spill=exp2(-1.9*(d*d+dy*dy))*end*(1-smoothstep(-.09,.10,sun.y));
    lit+=c*(float3(.92,.42,.055)*spill.x+float3(.59,.69,.88)*spill.y);
 }
 [branch]if(hasORM){
    float rough=clamp(orm.g,.22,1.);
    float3 f0=lerp(.04.xxx,c,orm.b);
    float3 h=normalize(sun.xyz-ray);
    float power=clamp(2/pow(rough,4)-2,2,320);
    float highlight=pow(saturate(dot(n,h)),power)*(power+2)*.125;
    float3 fresnel=f0+(1-f0)*pow(1-saturate(dot(-ray,h)),5);
    float3 diffuse=max(0,lit-c*direct)*orm.r+c*direct;
    lit=diffuse*(1-orm.b*.72)+fresnel*highlight*direct+shipSpec*orm.r;
 }
 if(cabinMesh() && patch.z==1){
    // Retain direct light and local lamps, fade only diffuse skylight in vacuum.
    float vacuum=smoothstep(12000,65000,geo.z+i.pos.y);
    if(vacuum>0){
       float3 fill=earthFill(i.pos,n,sun.y,smoothstep(-.12,.16,sun.y));
       float3 bounce=float3(.027,.048,.078)*saturate(.4-.6*n.y)*smoothstep(-.12,.16,sun.y);
       lit=max(0,lit+c*(bounce-fill)*vacuum);
    }
 }
 // Jezero timber, basalt and warm reflected light in station coordinates.
 if(patch.z==3 && i.color.a< -11.5 && i.color.a> -16.5){
   float3 rel=i.pos-bodies[0].xyz;
   float3 p=float3(dot(rel,bodies[1].xyz),dot(rel,bodies[2].xyz),dot(rel,bodies[3].xyz));
   float3 N=float3(dot(n,bodies[1].xyz),dot(n,bodies[2].xyz),dot(n,bodies[3].xyz));
   float fp=max(length(px),length(py));
   float3 tint=float3(1,.81,.64);
   bool tunnel=p.z<-.02 || (abs(p.x)<3.1 && p.y>15 && p.y<43 && p.z<4.6)
             || (abs(abs(p.x)-72)<3.1 && abs(p.y)<10 && p.z<4.6);
   if(i.color.a< -14.5 && i.color.a> -15.5){
      float bed=p.z*13+.85*sin(.85*p.x+.51*p.y)+.54*sin(p.x*3-p.y*4)+.28*sin(p.x*8+p.z*12+p.y*5);
      float fissure=smoothstep(.77,.99,sin(bed*.46+sin(dot(p,float3(7,5,8)))*.33));
      // Anchor the rock grain in three projections. Filter the fine chips at grazing angles.
      float2 wallUV=float2(p.x+p.y*.87,p.z+.23*p.y-.16*p.x);
      float grain=soilDetail(wallUV*8,fp*4200)+.54*soilDetail(p.xz*49+p.y*float2(35,-17),fp*24000);
      float chips=soilDetail(float2(p.x-.49*p.y,p.z+.13*p.x)*2.2,fp*1200);
      bed+=chips*2.4;
      float strata=1+(.12*sin(bed)-.25*fissure)*(1-smoothstep(.03,.13,fp))+.89*grain+.41*chips;
      strata*=.86+.32*dot(N,normalize(float3(.76,.42,.3)));
      float along=p.y>42.65?abs(p.x)-2:p.y-(abs(p.x)<5?15:-10);
      float glow=pow(saturate(.5+.5*cos(along*1.04719755)),3);
      float h=p.z+6.86;
      if(p.y<42.65)h=p.z-.14+clamp(along*.25,0.,7.);
      lit=c*strata*(float3(.19,.197,.225)+float3(.88,.58,.31)*glow/(1+1.63*(h-1.74)*(h-1.74))+.055*N.z);
   }else if(i.color.a< -12.5 && i.color.a> -13.5)lit=c*1.64;
   else{
      float3 mat=c;
      if(i.color.a< -15.5){
         float2 st=abs(N.z)>.62?p.xy:float2(p.x+p.y,p.z);
         float board=st.x*5.8;
         float seam=abs(frac(board)-.5);
         float grain=soilDetail(float2(st.x*53,st.y*3.6),fp*17200);
         mat*=1+(.062*sin(floor(board)*73.57)-.25*smoothstep(.452,.5,seam))*(1-smoothstep(.028,.12,fp))+.34*grain;
      }
      float2 q=abs(p.xy);
      bool inside=(q.x<14.79 && (p.y>=0?p.y<14.82:length(p.xy)<14.92) && p.z<10.3)||
         (abs(p.x+18)<3.1 && abs(p.y-7)<2.03 && p.z<3.16)||
         (abs(q.x-72)<13.96 && abs(p.y+26)<15.96 && p.z<10.65);
      if(i.color.a> -14.5 && fp<.055){
         float2 plaster=p.xy+p.z*float2(.71,-.65);
         mat*=1+.26*soilDetail(plaster*21,fp*10800);
      }
      float wrapLight=.26+.117*N.z+.055*N.y;
      float pool=.5+.5*cos(p.y*1.571);
      if(tunnel)lit=mat*tint*(wrapLight+.095*pool);
      else if(inside || i.color.a< -13.5){
         float H=p.z-.14;
         if(q.x<15 && p.z>5.1)H-=5;
         float wall=q.x<15?min(14.8-max(q.x,p.y),p.y<0?15-length(p.xy):16):min(14-abs(q.x-72),16-abs(p.y+26));
         float bounce=.72+.28*smoothstep(0,.85,min(max(wall,0),max(H,0))+.13);
         float falloff=.5+.5*saturate(N.z+.36);
         float2 toLamp=q.x<15?float2(q.x-4,p.y+8.65):float2(abs(q.x-72)-9.18,fmod(abs(p.y+10.57),8.)-4);
         float task=1/(1+.27*dot(toLamp,toLamp));
         float indirect=(wrapLight*.79+.053*pool+.28*task*falloff)*bounce;
         lit=lit*.83+mat*tint*indirect;
         if(N.z>.98 && abs(H)<.05){
            float ao=1;
            if(q.x<15){
               ao*=.46+.54*smoothstep(.5,1.88,length(float2(q.x-4,p.y+8.65)));
               ao*=.47+.53*smoothstep(.29,1.,abs(p.y+3.33)+max(0,min(q.x,abs(q.x-7.7))-2));
               if(p.y>0)ao*=.43+.57*smoothstep(1.95,2.94,min(length(float2(p.x-6.48,p.y-7)),length(float2(p.x+7,abs(p.y-7)-4))));
            }else if(p.x>55 && p.y> -34){
               float2 d=float2(q.x-72,fmod(abs(p.y+10.57),8.)-4);
               ao*=.54+.46*smoothstep(0,.69,length(max(abs(d-float2(sign(d.x)*11.84,-2.33))-float2(1.24,1.18),0)));
               ao*=.6+.4*smoothstep(.08,.88,abs(abs(d.x)-4.73)+max(0,.8-abs(d.y)));
            }
            lit*=ao;
         }
      }
      else lit+=mat*.028;
   }
 }
 // Station panels and luminous strips. Reconstruct the point in the local
 // pressure vessel frame so both eyes see the same indirect illumination.
 if(patch.z==2 && (i.color.a< -11.5 && i.color.a> -13.5)){
   float3 rel=i.pos-bodies[0].xyz;
   float3 site=float3(dot(rel,bodies[1].xyz),dot(rel,bodies[2].xyz),dot(rel,bodies[3].xyz));
   bool inside=(max(abs(site.x),abs(site.y))<11.97 && site.z<16.15) ||
         (abs(site.x)<2.39 && site.y<-11.8 && site.y>-18.18 && site.z<3.6);
   if(inside){
     // Put the wrap inside the structural slab, away from the top face.
     float span=frac((site.z-.10)*.25);
     float2 lampDelta=abs(site.xy)-float2(6.5,6);
     bool shaft=abs(site.x)<2.24 && site.y>-3 && site.y<5;
     float high=shaft?2.4:max(.38,3.5-4*span);
     float3 bulb=float3(-sign(site.x)*clamp(lampDelta.x,-3.,3.),high,-sign(site.y)*lampDelta.y);
     if(abs(site.x)<3.5 && site.y<0)bulb=float3(-site.x*.34,high,-7-site.y);
     float3 nn=float3(dot(n,bodies[1].xyz),dot(n,bodies[3].xyz),dot(n,bodies[2].xyz));
     float soft=saturate(dot(nn,normalize(bulb)));
     float ao=smoothstep(0,.34,4*min(span,1-span));
     float bounce=(.13+.075*span+.06*n.y+.68*soft/(1+.149*dot(bulb,bulb)));
     bounce*=lerp(.52,1,max(ao,abs(n.y)));
     if(site.y< -11.8)bounce=.34+.12*n.y;
     if(shaft)bounce=.27+.13*n.y;
     float3 cabin=c*float3(1,.95,.87)*bounce;
     lit=site.z<.12?cabin:cabin+.35*lit;
     // Machined access panels and anti-slip floor dots, filtered for stereo.
     if(abs(nn.z)>.98 && !shaft && span<.034){
        float2 mm=site.xy*1.35;
        float2 f=abs(frac(mm)-.5);
        float width=max(.002,max(length(px),length(py))*1.35);
        float seam=smoothstep(.496-width,.502+width,max(f.x,f.y));
        float2 dots=frac(mm*16)-.5;
        lit*=1-.52*seam*(1-smoothstep(.025,.15,width))-.19*(1-smoothstep(.1,.28,length(dots)))*(1-smoothstep(.008,.06,width));
     }
   }
   if(!inside){
      float2 p=site.xy;
      bool hangar=all(abs(p-float2(-110,95))<float2(29.96,23.96));
      bool annex=abs(p.x-85)<15.96 && abs(p.y)<55 && (abs(p.y)<10 || abs(p.y)>35 || abs(p.x-85)<2);
      bool plant=all(abs(p-float2(40,90))<float2(12,10)) ||
         all(abs(p-float2(230,-190))<float2(12,10)) ||
         (abs(p.y+150)<10 && min(abs(p.x),abs(p.x+90))<12);
      if(site.z<0 || (site.z<3.4 && stationCut(p/.997988)) ||
         (hangar && site.z<13.82) || ((annex||plant)&&site.z<5.83)){
         float3 normalLocal=float3(dot(n,bodies[1].xyz),dot(n,bodies[2].xyz),dot(n,bodies[3].xyz));
         float pool=.5+.5*cos((hangar||annex?p.x:p.y)*2.094);
         float base=.22+.095*normalLocal.z+.076*pool;
         lit=c*float3(.93,.97,1)*base + lit*(site.z<0?0:.28);
      }
   }
   if(!inside && abs(site.x)<13 && site.y<-12){
     float2 door=float2(site.x,site.z-3.5);
     lit+=c*float3(.38,.31,.22)*exp(-.086*dot(door,door));
     lit+=c*float3(.17,.083,.026)*exp(-.8*abs(site.z-6.78))*saturate(10-abs(site.x));
   }
   if(i.color.a< -12.5)lit=c*1.8;
 }
 if((patch.z==2 || patch.z==3) && i.color.a< -11.5 && i.color.a> -16.5 && abs(i.color.a+13)>.4){
    float3x3 frame=float3x3(bodies[1].xyz,bodies[2].xyz,bodies[3].xyz);
    lit=stationFinish(lit,c,mul(frame,i.pos-bodies[0].xyz),mul(frame,n),mul(frame,ray),
                      i.uv,max(length(px),length(py)),i.color.a);
 }
 // Opaque vehicle clearcoat. Only opted-in draws carry a finish in bodies[5].
 [branch] if(((i.color.a < -1.5 && i.color.a > -2.5) || (code&16384)!=0) && patch.z>=0){
   [branch] if(bodies[5].w==8731){
     float3 finish=bodies[5].xyz;
     float3 coatNormal=normalize(lerp(normalize(i.normal),n,.18));
     float3 reflected=reflect(ray,coatNormal);
     float edge=1-saturate(abs(dot(coatNormal,ray)));
     float F=lerp(finish.x,finish.y,edge*edge*edge*edge*edge);
     // As on exterior glazing, keep the sky and reflected scenery separate
     // from the base material. The vehicle remains fully opaque.
     float day=smoothstep(-.12,.16,sun.y);
     float3 env=lerp(float3(.16,.155,.14),float3(.065,.072,.08),saturate(-reflected.y*2))*day;
     if(reflected.y>-.05){
       float3 dome=cloudReflection(reflected,sky(reflected,true,false));
       env=lerp(env,dome,smoothstep(-.05,.055,reflected.y));
     }
     float3 coat=cabinMesh()?flightEnv(reflected,i.pos,env,finish.z):sceneryReflection(reflected,env,finish.z,i.pos);
     if(cabinMesh() && dot(irradiance(cabPos(i.pos)),1.xxxx)>.012)coat=cabReflection(i.pos,reflected,coat);
     // Broaden the sun highlight by the pixel footprint to limit shimmer.
     float3 rx=ddx(reflected),ry=ddy(reflected);
     float variance=.00042+finish.z*finish.z+.12*(dot(rx,rx)+dot(ry,ry));
     float3 delta=reflected-sun.xyz;
     float disk=exp(-dot(delta,delta)/variance)*(.00042/variance);
     lit=lerp(lit,coat+direct*disk*48,F);
   }else{
   float3 r=reflect(ray,n);
   float edge=1-saturate(abs(dot(n,ray)));
   float f=.022+.34*edge*edge*edge*edge*edge;
   float day=smoothstep(-.12,.16,sun.y);
   float3 skyColor=lerp(float3(1.12,1.06,.92),float3(.32,.46,.61),saturate(r.y*1.45));
   float3 env=lerp(float3(.09,.075,.052),skyColor,smoothstep(-.06,.07,r.y));
   float glint=saturate(dot(r,sun.xyz));
   glint*=glint; glint*=glint; glint*=glint; glint*=glint;
   glint*=glint; glint*=glint; glint*=glint;
   // Keep the broad clear layer smooth above the paint texture.
   float3 coatRay=reflect(ray,normalize(lerp(normalize(i.normal),n,.18)));
   float3 coat=cabinMesh()?flightEnv(coatRay,i.pos,env*(.012+day),.018):sceneryReflection(coatRay,env*(.012+day),.018,i.pos);
   if(cabinMesh() && dot(irradiance(cabPos(i.pos)),1.xxxx)>.012)coat=cabReflection(i.pos,coatRay,coat);
   lit=lerp(lit,coat,f)+direct*glint*glint*(.24+1.15*glint*glint);
   }
 }
 // Switched solid lamps keep their internal emission under a polished outer surface.
 if(i.color.a < -2.5 && i.color.a > -11 && patch.z>=0){
   float3 r=reflect(ray,n);
   float F=.05+.95*pow(1-saturate(abs(dot(n,ray))),5);
   float3 dome=sky(r,true,false)*smoothstep(-.06,.06,r.y);
   lit=lerp(lit,sceneryReflection(r,dome,0,i.pos),F)+direct*exp(-dot(r-sun.xyz,r-sun.xyz)/.0012);
 }
 // Per-instance solid lens emission, configured by the vehicle definition.
 [branch] if(i.color.a < -2.5 && i.color.a > -11 && bodies[2].w>=0 && patch.z>=0){
   uint slot=(uint)round(-i.color.a-3);
   uint level=((uint)bodies[2].w>>(6+2*slot))&3;
   float3 tint=c/max(.01,max(c.r,max(c.g,c.b)));
   lit+=level==3?float3(.95,.96,1):tint*(level==2?1.4:(level==1?.21:0));
 }
 [branch] if(cabinMesh()){
    bool lampMaterial=i.color.a>=0 && (code&96)==32;
    float3 p=cabPos(i.pos);
    if(lampMaterial && abs(p.y)>13.5 && p.z>2.8){
       float4 lens=lighting[hullEnd+(p.y>0?0:1)];
       // Resolve the curved cover in scene radiance. Occlusion happens
       // before the normal per-eye highlight extraction and scattering pass.
       float3 local=float3(p.x,abs(p.y),p.z);
       float3 q=(local-float3(-8.60,13.78,2.918))*float3(7,8,24);
       float diffuser=exp2(-dot(q,q));
       float3 tail=(local-float3(-8.79,13.73,2.922))*float3(15,9,23);
       float flash=exp2(-dot(tail,tail));
       float edge=pow(1-saturate(abs(dot(n,ray))),5);
       float3 reflected=reflect(ray,n);
       float3 coating=flightEnv(reflected,i.pos,sky(reflected,true,false),.006);
       float3 shell=max(0,lit-c*emission);
       float3 led=lens.rgb*(.33+.6*emission+5.2*diffuser)
                  +max(lens.r,lens.g)*.22*diffuser*diffuser;
       led+=lens.w*float3(.85,.94,1)*(.18+13*flash);
       lit=lerp(shell+led,coating,.035+.58*edge);
    }else lit=cabinLight(i.pos,n,ray,c,lit,emission,lampMaterial)+hullWash(i.pos,n,c);
 }
 // Physical cruiser diffusers are opaque depth-writing faces. Glare hands
 // over to these pixels as the aperture resolves in each eye.
 [branch] if(i.color.a<=-99.5 && i.color.a>=-163.5){
    uint bank=(uint)max(0.,bodies[2].w)>>6;
    uint fixture=(uint)round(-100-i.color.a);
    float3 r=reflect(ray,n);
    float fresnel=.045+.66*pow(1-saturate(abs(dot(n,ray))),5);
    lit=lerp(lit,flightEnv(r,i.pos,sky(r,true,false),.014),fresnel);
    if(bank>0 && bank<=8)lit+=lighting[hullEnd+2+64*(bank-1)+fixture].rgb*(1-.65*fresnel);
 }
 float4 result=display(objectAir(lit,i.pos));
 if(bodies[4].w<0)result.a=saturate(-bodies[4].w*opacity);
 return result;
}

#include "terrain/clutter.hlsli"
#include "water/river.hlsli"

#include "terrain/airfield_lights.hlsli"

#include "space/stars.hlsli"
#include "effects/particles.hlsli"
