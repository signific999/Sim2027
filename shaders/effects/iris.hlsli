// Scene radiance remains linear until the final display pass.
Texture2D<float4> hdrScene:register(t86);
Texture2D<float> eyeEV:register(t87);
Texture2D<float2> valley:register(t88);
RWTexture2D<float> nextEV:register(u3);
RWTexture2D<float2> valleyOut:register(u4);
static const uint irisBase=ridgeBase+3;
groupshared uint bins[64];

// Meter the rendered disc after clouds and cockpit glass. Direction alone
// would close the iris even with the sun behind a ridge or canopy frame.
float solarGlareEV(uint w,uint h){
 float z=dot(sun.xyz,forwardAxis.xyz);
 if(z<=.94)return 0;
 float2 tangent=float2(dot(sun.xyz,rightAxis.xyz),dot(sun.xyz,upAxis.xyz))/z;
 float2 span=frustum.yw-frustum.xz;
 float2 uv=(tangent-frustum.xz)/span;
 uv.y=1-uv.y;
 float2 r=.00465*max(.1,lighting[226].w)*.55/span;
 float energy=0;
 [unroll]for(int i=0;i<5;i++){
    float2 p=uv+r*float2((i==1)-(int)(i==2),(i==3)-(int)(i==4));
    if(all(p>=0) && all(p<1)){
       float3 c=hdrScene.Load(int3(int2(p*float2(w,h)),0)).rgb;
       energy+=.2*smoothstep(1.15,2.15,dot(c,float3(.3,.6,.1)));
    }
 }
 // Full response inside five degrees, none beyond twenty.
 return energy*smoothstep(.94,.9962,z);
}

// One group samples 64x64 locations. Trim both tails so glints, the
// solar disc and black cockpit edges do not drive adaptation.
[numthreads(16,16,1)]
void csMeter(uint lane:SV_GroupIndex,uint3 id:SV_GroupThreadID){
 float4 control=lighting[irisBase]; // seconds, compensation, reset, lock
 if(lane<64)bins[lane]=0;
 GroupMemoryBarrierWithGroupSync();
 uint w,h;hdrScene.GetDimensions(w,h);
 for(uint j=0;j<16;j++){
   float2 uv=(id.xy+16*uint2(j%4,j/4)+.5)/64;
   float3 rgb=hdrScene.Load(int3(int2(uv*float2(w,h)),0)).rgb;
   float lum=dot(rgb,float3(.2126,.7152,.0722));
   uint b=uint(clamp((log2(max(lum,.000244))+12)*4,0,63));
   float2 q=uv-.5;
   InterlockedAdd(bins[b],1+uint(7*saturate(1-4*dot(q,q))));
 }
 GroupMemoryBarrierWithGroupSync();
 if(lane==0){
   float total=0;
   for(int k=0;k<64;k++)total+=bins[k];
   float sum=0,cdf=0;
   for(int i=0;i<64;i++){
     float counts=max(0,min(cdf+bins[i],total*.90)-max(cdf,total*.15));
     sum+=counts*((i+.5)*.25-12);
     cdf+=bins[i];
   }
   float mean=sum/max(1,total*.75);
   // Keep night dark. At dawn let the eye recover part of the loss.
   float day=smoothstep(-.13,.17,sun.y);
   float metered=clamp(lerp(-6.6,-3.25,day)-mean,-3.,lerp(.45,2.6,day));
   // Anchor ordinary views to daylight, preserving the existing night
   // response. A turn toward open sky should still look bright.
   float daylight=smoothstep(-.10,.005,sun.y);
   float referenceEV=lerp(1.36,.22,smoothstep(.035,.43,sun.y));
   float ordinary=referenceEV+clamp((metered-referenceEV)*.25,-.44,.38);
   float glare=solarGlareEV(w,h);
   float goal=clamp(lerp(metered,ordinary,daylight)-2.15*glare,-3.,3.);
   float old=control.z>0?goal:nextEV[uint2(0,0)];
   // Gentle ordinary changes, fast contraction for direct glare, then
   // several seconds of recovery on returning to a darker panel.
   float tau=goal<old?lerp(1.65,.38,glare):lerp(1.8,3.1,smoothstep(.25,1.25,goal-old));
   float gain=1-exp(-control.x/tau);
   nextEV[uint2(0,0)]=control.w>0?old:lerp(old,goal,gain);
 }
}
// Per-eye bloom from resolved, visible radiance. Unlit signs and occluded
// sources contribute nothing. Do this before the display shoulder and HUD.
SamplerState bloomClamp:register(s4);
Texture2D<float4> haloNear:register(t90);
Texture2D<float4> haloMid:register(t91);
Texture2D<float4> haloFar:register(t92);
RWTexture2D<float4> writeNear:register(u5);
RWTexture2D<float4> writeMid:register(u6);
RWTexture2D<float4> writeFar:register(u7);
[numthreads(8,8,1)]
void csHighlight(uint3 id:SV_DispatchThreadID){
 uint2 size;hdrScene.GetDimensions(size.x,size.y);
 if(any(id.xy*2>=size))return;
 float3 glow=0;
 float floorEV=lerp(.48,1.14,smoothstep(-.08,.24,sun.y));
 [unroll]for(uint j=0;j<2;j++)[unroll]for(uint i=0;i<2;i++){
   float3 c=max(0,hdrScene.Load(int3(min(size-1,2*id.xy+uint2(i,j)),0)).rgb);
   float peak=max(c.r,max(c.g,c.b));
   float k=smoothstep(.65*floorEV,1.4*floorEV,peak);
   glow+=c*(.25*k*min(1,5/max(.001,peak)));
 }
 writeNear[id.xy]=float4(glow,1);
}
// Gather four bilinear footprints at each reduction, then diffuse across
// neighbours on reconstruction. Separate textures avoid cross-eye history.
float3 spread(Texture2D<float4> tex,float2 uv,float2 stepUV){
 return .25*(tex.SampleLevel(bloomClamp,uv+stepUV,0).rgb+tex.SampleLevel(bloomClamp,uv-stepUV,0).rgb+
   tex.SampleLevel(bloomClamp,uv+float2(stepUV.x,-stepUV.y),0).rgb+
   tex.SampleLevel(bloomClamp,uv+float2(-stepUV.x,stepUV.y),0).rgb);
}
[numthreads(8,8,1)]
void csScatter(uint3 id:SV_DispatchThreadID){
 uint2 s;haloNear.GetDimensions(s.x,s.y);
 if(any(id.xy*4>=s))return;
 writeMid[id.xy]=float4(spread(haloNear,(id.xy*4+2.)/s,1./s),1);
}
[numthreads(8,8,1)]
void csVeil(uint3 id:SV_DispatchThreadID){
 uint2 s;haloMid.GetDimensions(s.x,s.y);
 if(any(id.xy*4>=s))return;
 writeFar[id.xy]=float4(spread(haloMid,(id.xy*4+2.)/s,1./s),1);
}
float3 halo(Texture2D<float4> tex,float2 p,float scale){
 uint2 size;tex.GetDimensions(size.x,size.y);
 float2 uv=p/(size*scale);
 // Cubic reconstruction avoids square halos on isolated subpixel lamps.
 float2 lo,hi,w;
 cubicPairs(uv*size,1.,lo,hi,w);
 lo/=size;hi/=size;
 return lerp(lerp(tex.SampleLevel(bloomClamp,hi,0).rgb,tex.SampleLevel(bloomClamp,float2(lo.x,hi.y),0).rgb,w.x),
             lerp(tex.SampleLevel(bloomClamp,float2(hi.x,lo.y),0).rgb,tex.SampleLevel(bloomClamp,lo,0).rgb,w.x),w.y);
}
// A terrain-locked cold pool, sampled before tone mapping. Opaque depth
// terminates each sight line, including cockpit surfaces and foreground peaks.
Texture2D<float4> basinField:register(t93);

// Integral of saturate(x) along a segment. Exact for a linear height
// profile, so a thin deck is not missed by a steep descending ray.
float layerFraction(float a,float b){
 float lo=min(a,b),hi=max(a,b);
 float start=saturate(lo),end=saturate(hi);
 float area=.5*(end*end-start*start)+max(0,hi-max(lo,1));
 return hi-lo<.001?saturate(.5*(a+b)):saturate(area/max(.001,hi-lo));
}
#include "../atmosphere/atmosphere.hlsli"
Texture2D<float4> runwayLight:register(t96);
// Editor preview for bodies without the Earth weather volume. Intersect
// a body-fixed cloud shell, respecting intervening mountains and buildings.
float frost(float2 p);
float3 previewDeck(float3 c,float2 pixel){
 if(frustum.x>=frustum.y)return c;
 uint w,h;sceneDepth.GetDimensions(w,h);
 float3 v=rayForAir(pixel,float2(w,h));
 float3 ray=normalize(v);
 bool orbit=lighting[228].w==43;
 bool titan=orbit||lighting[228].w==44;
 float R=titan?2574730:3396190;
 float shell=R+(titan?19500:13500);
 float3 eye=orbit?-lighting[217].xyz*71492000:
    float3(0,R+(titan?lighting[225].y:geo.z),0);
 float b=dot(eye,ray);
 float discriminant=b*b-dot(eye,eye)+shell*shell;
 if(discriminant<=0)return c;
 float t=-b+(length(eye)<shell?1:-1)*sqrt(discriminant);
 float z=sceneDepth.Load(int3(int2(pixel),0));
 if(t<=0||t*z>.08*length(v))return c;
 // Do not look through the planet at the opposite side of the shell.
 if(length(eye)<shell&&b<0&&dot(eye,eye)-b*b<R*R)return c;
 float3 normal=normalize(eye+t*ray);
 float3 pole=lighting[223].xyz;
 float lat=radians(geo.y),lon=radians(geo.x);
 float3 fixedDir;
 if(titan){
    float3 prime=lighting[211].xyz-lighting[217].xyz;
    prime=normalize(prime-pole*dot(prime,pole));
    fixedDir=float3(dot(normal,prime),dot(normal,cross(prime,pole)),dot(normal,pole));
 }else{
    float a=normal.y*cos(lat)-normal.z*sin(lat);
    fixedDir=float3(a*cos(lon)-normal.x*sin(lon),a*sin(lon)+normal.x*cos(lon),normal.y*sin(lat)+normal.z*cos(lat));
 }
 float2 p=float2(fixedDir.x+.39*fixedDir.z,fixedDir.y-.68*fixedDir.z)*float2(92,175);
 float shape=.53*frost(p)+.28*frost(p*2.6)+.13*frost(p*6.3)+.06*frost(p*16);
 float amount=smoothstep(.39,.67,shape)*(titan?.68:.44);
 float day=.05+.95*smoothstep(-.12,.45,dot(normal,sun.xyz));
 return lerp(c,day*(titan?float3(1,.77,.49):float3(.86,.85,.84)),amount);
}
#include "../vehicles/raceta_svs.hlsli"
float4 psTone(float4 pos:SV_Position):SV_Target{
 float3 c=max(0,hdrScene.Load(int3(int2(pos.xy),0)).rgb);
 [branch] if(lighting[irisBase+3].y>0){
    float3 scatter=.075*halo(haloNear,pos.xy,2)+.105*halo(haloMid,pos.xy,8)+.070*halo(haloFar,pos.xy,32);
    c+=scatter*lerp(1.12,.39,smoothstep(-.1,.28,sun.y));
 }
 float4 control=lighting[irisBase];
 // With clouds, air was already composited in linear HDR before glass.
 if(lighting[airBase+12].x==0){
    float4 air=backgroundAir(pos.xy);
    c=c*air.a+air.rgb;
 }
 [branch]if(lighting[airBase+12].z>0)c=previewDeck(c,pos.xy);
 [branch]if(lighting[airBase+11].x>0)c+=runwayLight.Load(int3(int2(pos.xy),0)).rgb;
 // Negative modes: -1 clamp, -2 fixed simulator EV, -3 GlobeDemo.
 if(control.z==-3){
   c=1-exp(-c*2*exp2(control.y));
 }else if(control.z!=-1){
   float ev=control.y;
   if(control.z>=0)ev+=eyeEV.Load(int3(0,0,0));
   c*=exp2(ev);
   // Linear midtones, smooth shoulder, gentle desaturation at extreme peaks.
   float peak=max(c.x,max(c.y,c.z));
   float excess=max(0,peak-.58);
   c*=1-excess/max(.0001,peak)*(excess/(excess+.42));
   c=lerp(c,1,.6*smoothstep(2,12,peak));
 }
 [branch]if(lighting[airBase+13].x>0)c=svsOverlay(c,pos.xy);
 c=saturate(c);
 return float4(patch.w>0?c:pow(c,1/2.2),1);
}

// Horizon integral for an upward-facing receiver. Store the terrain
// elevation as well so airborne objects regain unobstructed skylight.
[numthreads(8,8,1)]
void csValley(uint3 id:SV_DispatchThreadID){
 float4 origin=lighting[irisBase+1];
 float2 ll=origin.xy+((id.xy+.5)-128)*62.5*origin.zw;
 float h=ridgeDEM(ll),openSky=0;
 [loop]for(int i=0;i<8;i++){
   float a=i*pi*.25;
   float2 dir=float2(cos(a),sin(a))*origin.zw;
   float slope=0;
   [loop]for(float d=62.5;d<=8000;d*=2)
      slope=max(slope,(ridgeDEM(ll+d*dir)-h)/d-d/12742000.);
   openSky+=1/(1+slope*slope);
 }
 valleyOut[id.xy]=float2(openSky/8,h);
}
// Reuse the eye-local 16 km terrain cache, shared between stereo views.
// Fade to open sky before the farthest lookup reaches the cache boundary.
float roadSkyVisibility(float3 p,float3 reflected){
 float4 offset=lighting[irisBase+2];
 float2 q=(p.xz+offset.xy)/16000;
 float edge=max(abs(q.x),abs(q.y));
 [branch]if(offset.z==0 || edge>=.20 || reflected.y>.8)return 1;
 float2 dir=reflected.xz*rsqrt(max(.001,dot(reflected.xz,reflected.xz)));
 float slope=0;
 [unroll]for(int j=0;j<3;j++){
   float d=j==0?350:j==1?1250:4500;
   float h=valley.SampleLevel(linearS,.5+q+dir*(d/16000),0).y;
   slope=max(slope,(h-geo.z-p.y)/d);
 }
 float horizon=slope*rsqrt(1+slope*slope);
 float occlusion=smoothstep(.015,.11,horizon)*(1-smoothstep(-.11,.11,reflected.y-horizon));
 return 1-occlusion*(1-smoothstep(.12,.20,edge))*(1-smoothstep(.6,.8,reflected.y));
}
float skyAccess(float3 p){
 float4 offset=lighting[irisBase+2];
 float2 q=(p.xz+offset.xy)/16000;
 float edge=max(abs(q.x),abs(q.y));
 [branch]if(offset.z==0 || edge>=.49)return 1;
 float2 v=valley.SampleLevel(linearS,.5+q,0);
 float weight=(1-smoothstep(.36,.49,edge))*(1-smoothstep(30,800,p.y+geo.z-v.y));
 return lerp(1,max(.28,v.x*v.x),weight);
}
// Approximate the increased optical path near the horizon, allowing
// less attenuation at higher elevations. Incidence is applied separately.
float3 solarBeam(float solar,float height){
 float air=exp(-max(0,height)/8500);
 float path=air*max(0,rcp(max(.045,solar+.045))-1);
 return 1.47*smoothstep(-.008,.018,solar)*exp(-float3(.037,.085,.162)*path);
}
