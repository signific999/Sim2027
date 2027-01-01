#include "river_reflection.hlsli"
// RIV1 levels are independent of the terrain triangles below them.
// One 8 m cell per four survey intervals. Shore coverage still uses
// the 2 m signed distance field and the depth-tested land profile.
struct RiverVertex {
 float4 clip:SV_Position;
 float3 pos:POSITION;
 float2 delta:TEXCOORD0;
 float valid:SV_ClipDistance0;
};
RiverVertex vsRiver(uint id:SV_VertexID){
 RiverVertex o;
 float2 grid=float2(id%513,id/513)*(2047./512.);
 precise float2 offset=riverGrid.xy-geo.xy;
 offset.x-=360*round(offset.x/360);
 o.delta=offset+grid*float2(1,-1)/riverGrid.zw;
 int2 post=int2(round(grid));
 post.y+=4096+int(demBounds.w)/5;
 float h=regionalDEM.Load(int3(post,0))*(32767./16.);
 float shore=regionalDEM.Load(int3(post+int2(2048,0),0))*3276.7;
 // The landward apron of level samples lets triangles cross the bank
 // without pulling a water corner down to a zero/no-data height.
 o.valid=h>0?min(shore+14.,14.):-1e6;
 float2 fraction=float2(cellFraction&65535,cellFraction>>16)/1073741824.;
 o.pos=groundPoint(o.delta-fraction,h)-eyeOffset();
 float3 v=float3(dot(o.pos,rightAxis.xyz),dot(o.pos,upAxis.xyz),dot(o.pos,forwardAxis.xyz));
 o.clip=worldProjection(v);
 return o;
}

float4 psRiver(RiverVertex i):SV_Target{
 float4 river=riverSample(geo.xy,i.delta);
 float blend=channelWeight(i.delta,river);
 float3 receiver=i.pos+eyeOffset();
 float2 metric=float2(rcp(max(.15,cos(radians(geo.y)))),1);
 float2 metres=receiver.xz*metric;
 float2 dx=ddx(metres),dy=ddy(metres);
 float width=clamp(.5*max(length(dx),length(dy)),.08,1.);
 clip(min(blend-.001,river.y));
 float range=length(i.pos);
 float3 ray=i.pos/max(.001,range);
 float3 up=normalize(receiver+float3(0,6378137.+geo.z,0));
 float solar=dot(up,sun.xyz);
 float day=smoothstep(-.12,.16,solar);
 // Use the 48 m and 13.7 m tiles for chop. The 237 m and kilometre
 // offshore bands stretch across the entire channel at low angles.
 float2 bend=waterBend(lighting[204],metres);
 // Sheltered channels still carry current ripples when the wind drops.
 float wind=saturate(waterState(geo.xy,i.delta,0).x*.25);
 float2 slope=waveField(lighting[204],metres,dx,dy,waterBend(lighting[207],metres))*(.14+.16*wind);
 slope+=waveField(lighting[207],metres,dx,dy,0)*.08;
 [branch]if(range<800){
    float2 drift=riverMotion.x>0?riverDrift(i.delta):0;
    float2 phase=frac(riverMotion.y+float2(0,.5));
    float2 transport=drift*metric*6.;
    float2 a=waveField(lighting[206],metres-transport*phase.x,dx,dy,bend);
    float2 b=waveField(lighting[206],metres-transport*phase.y,dx,dy,bend);
    float2 ripples=lerp(a,b,abs(2*phase.x-1))*(.15+.15*saturate(length(drift)));
    float4 fine=lighting[205];
    float span=max(length(dx),length(dy))*fine.z;
    [branch]if(span<.4)
       ripples+=waveField(fine,metres,dx,dy,bend)*(.08+.22*wind)*(1-smoothstep(.15,.4,span));
    slope+=ripples*(1-smoothstep(300.,800.,range));
 }
 float3 n=normalize(up-float3(slope.x,0,slope.y));
 float3 reflected=reflect(ray,n);
 float2 clouds=cloudTransmission(receiver,true,dot(reflected,sun.xyz));
 float direct=objectVisibility(receiver,n)*ridgeVisibility(receiver);
 float3 skyRay=normalize(float3(reflected.x,max(.002,reflected.y),reflected.z));
 float3 light=sky(skyRay,true,false,clouds.y);
 // Match the lake Fresnel curve. Filter the broad cloud image separately
 // from the small wave facets responsible for individual sun glints.
 float blur=smoothstep(.5,12.,max(length(dx),length(dy)));
 float3 meanN=normalize(lerp(n,up,lerp(.28,.98,blur)));
 light=waterCloudReflection(receiver,reflect(ray,meanN),up,light,wind*2,blur);
 light=riverReflection(light,receiver,reflected,i.delta,river.y,day);
 float fresnel=.0204+.9796*pow(1-saturate(dot(n,-ray)),5);
 float3 body=lerp(float3(.067,.175,.147),float3(.008,.063,.074),smoothstep(.1,4.8,river.z));
 float3 color=lerp(body*day*(.33+.85*saturate(solar)*direct*clouds.x),light,fresnel);
 float rough=.00065+.00085*wind+.003*blur;
 float glint=exp((saturate(dot(reflected,sun.xyz))-1)/rough)*(.003/rough);
 color+=float3(1,.92,.78)*glint*direct*clouds.y*smoothstep(0,.06,solar);
 float opacity=lerp(.33,1.,smoothstep(.02,1.55,river.z));
 opacity=lerp(opacity,1.,fresnel)*smoothstep(0.,width,river.y);
 return float4(earthAir(color,range,river.x,ray,solar,day),opacity*blend);
}
