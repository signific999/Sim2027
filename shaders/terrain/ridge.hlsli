// Sun-aligned rows run downhill from the sunward edge. Subtracting the
// light ray makes the highest upstream intercept a parallel prefix maximum.
Texture2D<float2> ridgeMap : register(t85);
RWTexture2D<float2> ridgeOutput : register(u2);
static const uint ridgeBase=237+3*4096+33+24+6;
groupshared float2 prefixRidge[512];
float2 higherRidge(float2 a,float2 b){return a.x>b.x?a:b;}
float ridgeDEM(float2 ll){
 ll.x-=360*floor((ll.x+180)/360);
 [branch]if(patch.z!=1){
    float h=planetHeight(ll,true)*32767;
    return aerialOrigin.x!=0?explorationHeight(ll,h):h;
 }
 float2 delta=ll-patch.xy;
 delta.x-=360*round(delta.x/360);
 float2 d=delta*float2(240,-240)/2048+.5;
 float2 l=localUV(ll);
 float h=baseDEM.SampleLevel(linearS,(ll+float2(180,-90))/float2(360,-180),0)*32767;
 h=lerp(h,detail.SampleLevel(linearS,d,0)*32767,weight(d));
 h=lerp(h,saltDEM.SampleLevel(linearS,l,0)*4095.875,weight(l));
 return regionalHeight(ll,islandHeight(islandPage(ll),h));
}
[numthreads(256,1,1)]
void csRidge(uint lane:SV_GroupIndex,uint3 group:SV_GroupID){
 float4 axis=lighting[ridgeBase]; // downhill EN, slope, enabled
 float4 origin=lighting[ridgeBase+1]; // anchor lon/lat, degrees per metre
 float2 best=float2(-1e8,0), samples[4];
 // Three stacked 1024-square maps cover 8, 32 and 128 km.
 uint level=group.x/1024;
 float stepM=7.8125*(1u<<(level*2));
 if(axis.w==2)stepM=level==0?1:6;
 float y=(group.x%1024-511.5)*stepM;
 [unroll]for(uint j=0;j<4;j++){
   float x=(lane*4+j-511.5)*stepM;
   float2 en=x*axis.xy+y*float2(-axis.y,axis.x);
   // Second order inverse tangent-plane projection for distant ridges.
   float bend=lighting[ridgeBase+2].z*en.x;
   float2 ll=origin.xy+(en+float2(en.y,-.5*en.x)*bend)*origin.zw;
   float h;
   [branch]if(axis.w==2){
      float2 at=en+(level==0?origin.xy:float2(0,0));
      h=iceHeight(at);
      if(lighting[224].w>=1 && lighting[224].w<=3)h=titanContact(at,h);
      if(max(abs(at.x),abs(at.y))>2047)h=-1e8;
   }
   else if(patch.z==1)h=ridgeDEM(ll)-dot(en,en)/12742000.;
   else{
      // Inverse orthographic projection on the local sphere. Resolve
      // elevation before projecting, important in deep crater basins.
      float R=radius+ridgeDEM(ll);
      float vertical=sqrt(R*R-dot(en,en));
      float s,c;
      sincos(radians(origin.y),s,c);
      float horizontal=vertical*c-en.y*s;
      float delta=dot(en,en)/(R+vertical);
      float correction=en.x*en.x/max(.01,length(float2(horizontal,en.x))+horizontal);
      ll=origin.xy+degrees(float2(atan2(en.x,horizontal),atan2(en.y-s*correction,vertical+c*correction)));
      h=ridgeDEM(ll)-delta;
   }
   samples[j]=float2(h+x*axis.z,x);
   best=higherRidge(best,samples[j]);
 }
 prefixRidge[lane]=best;
 GroupMemoryBarrierWithGroupSync();
 uint src=0;
 [unroll]for(uint stride=1;stride<256;stride*=2){
   if(lane>=stride)best=higherRidge(prefixRidge[src+lane-stride],best);
   src=256-src;
   prefixRidge[src+lane]=best;
   GroupMemoryBarrierWithGroupSync();
 }
 best=prefixRidge[max(1u,lane)-1];
 if(lane==0)best=float2(-1e8,0);
 [unroll]for(uint k=0;k<4;k++){
   float x=samples[k].y;
   ridgeOutput[uint2(lane*4+k,group.x)]=float2(max(-20000.,best.x-x*axis.z),x-best.y);
   best=higherRidge(best,samples[k]);
 }
}
float ridgeShade(float2 q,float level,float height,float slope,float bias){
 float edge=max(abs(q.x),abs(q.y));
 [branch]if(edge>=.49)return 0;
 float2 uv=float2(q.x+.5,(q.y+.5+level)/3);
 float2 hit=ridgeMap.SampleLevel(linearS,uv,0);
 // Solar angular radius projected onto a vertical receiver.
 float width=max(bias*.5,hit.y*.00465*(patch.z==1?1:max(.1,lighting[226].w))*(1+slope*slope));
 return smoothstep(-width,width,hit.x-height-bias)*(1-smoothstep(.38,.49,edge));
}
// The outer square spans the entire rotated 4096 m site. Keep remote
// blockers in the inner map, but reject nearby coarse self-intersections.
float siteShade(float2 q,float h,float stepM,float level,float spread){
 float2 uv=(q/stepM+512)/float2(1024,3072);
 uv.y+=level/3;
 float2 hit=ridgeMap.SampleLevel(linearS,uv,0);
 float width=.10*stepM+spread*max(0,hit.y);
 float blocked=1-smoothstep(-width,width, h-hit.x+.16*stepM);
 return 1-blocked*smoothstep(.5,2,hit.y/stepM);
}
float siteVisibility(float2 p,float h){
 float4 axis=lighting[ridgeBase];
 if(axis.w!=2)return 1;
 float2 side=float2(-axis.y,axis.x);
 float2 q=float2(dot(p,axis.xy),dot(p,side));
 float spread=lighting[224].w>0&&lighting[224].w<=4?.055:.002;
 // Only the central 4096 metres contain valid local shadow casters.
 float extent=max(abs(p.x),abs(p.y));
 if(extent>=2046)return 1;
 float shade=lerp(siteShade(q,h,6,1,spread),1,smoothstep(1664,2046,extent));
 float2 delta=p-lighting[ridgeBase+1].xy;
 q=float2(dot(delta,axis.xy),dot(delta,side));
 float r=max(abs(q.x),abs(q.y));
 [branch]if(r<508)shade=min(shade,lerp(siteShade(q,h,1,0,spread),1,smoothstep(420,508,r)));
 return shade;
}
float ridgeVisibility(float3 p){
 if(lighting[228].w==44){
   float3 loc=lighting[225].xyz+p+eyeOffset();
   return siteVisibility(loc.xz,loc.y);
 }
 float4 axis=lighting[ridgeBase];
 [branch]if(axis.w==0)return 1;
 float4 offset=lighting[ridgeBase+2];
 float2 en=p.xz+offset.xy;
 float2 q=float2(dot(en,axis.xy),dot(en,float2(-axis.y,axis.x)));
 float height=p.y+geo.z-(dot(offset.xy,offset.xy)+2*dot(offset.xy,p.xz))/(2*radius);
 // Retain remote casters inside the finer grids. Higher bias limits
 // false self-shadowing where the coarse grid straddles a cliff.
 float shade=ridgeShade(q/128000,2,height,axis.z,24);
 shade=max(shade,ridgeShade(q/32000,1,height,axis.z,6));
 shade=max(shade,ridgeShade(q/8000,0,height,axis.z,2));
 return 1-shade*axis.w;
}
