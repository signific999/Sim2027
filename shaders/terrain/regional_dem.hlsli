// GPU::seasonBase + 3. The Shared survey worker publishes these two
// constants and the texture together. An empty longitude extent disables it.
Texture2D<float> regionalDEM:register(t105);
static const float4 demBounds=lighting[913095];
static const float4 demWindow=lighting[913096];
static const float4 riverGrid=lighting[913097];
static const float2 riverMotion=lighting[913098].xy;
float2 riverDrift(float2 delta){
 precise float2 offset=(geo.xy-riverGrid.xy)+delta;
 offset.x-=360*round(offset.x/360);
 // One flow post at the centre of each 4x4 block. A repeated bottom
 // row keeps linear filtering continuous at all three horizontal folds.
 float2 p=clamp((offset*riverGrid.zw*float2(1,-1)-1.5)*.25,0.,511.);
 float strip=floor(p.y/128.);
 float2 uv=p+.5+float2(strip*512.,riverMotion.x-strip*128.);
 float2 inv=float2(1./4096,demWindow.w);
 return 327.67*float2(regionalDEM.SampleLevel(linearS,uv*inv,0),
                      regionalDEM.SampleLevel(linearS,(uv+float2(2048,0))*inv,0));
}
float4 riverQuad(int2 a){
 return float4(regionalDEM.Load(int3(a,0)),regionalDEM.Load(int3(a+int2(1,0),0)),
               regionalDEM.Load(int3(a+int2(0,1),0)),regionalDEM.Load(int3(a+1,0)));
}
// RIV1 shares the survey texture and its publication fence. Coordinates
// refer to grid centres. Keep the camera-relative low bits for shore pixels.
float4 riverSample(float2 ll,float2 delta){
 [branch]if(riverGrid.z==0)return 0;
 precise float2 offset=(ll-riverGrid.xy)+delta;
 offset.x-=360*round(offset.x/360);
 float2 p=offset*riverGrid.zw*float2(1,-1);
 float2 edge=min(p,2047-p);
 float margin=min(edge.x,edge.y);
 [branch]if(margin<=0)return 0;
 int row=4096+int(demBounds.w)/5;
 int2 a=int2(p)+int2(0,row);
 float4 levels=riverQuad(a);
 [branch]if(any(levels<=0))return 0;
 float2 f=frac(p);
 float4 w=float4(1-f.x,f.x,1-f.x,f.x)*float4(1-f.y,1-f.y,f.y,f.y);
 float level=dot(w,levels)*(32767./16.);
 float4 shore=riverQuad(a+int2(2048,0))*3276.7;
 float4 values=riverQuad(a+(p.y>=1024 ? int2(2048,1024) : int2(0,2048)))*327.67;
 float distanceM=dot(w,shore);
 // As on CPU, dry mask percentages never mix with depth in metres.
 // Normalize wet depth by wet distance to meet the exact zero contour.
 float4 dry=w*step(shore,0.);
 float4 wet=w-dry;
 float depth=distanceM>0 ? dot(wet,values)*distanceM/max(.0001,dot(wet,shore))
                          : dot(dry,values)/max(.0001,dot(dry,float4(1,1,1,1)));
 return float4(level,distanceM,depth,smoothstep(0.,32.,margin));
}
// Full-weight bed. Callers apply the patch fade to their own parent
// (ground, water or the coarse survey). Preserve protected approaches.
float riverBedHeight(float h,float4 river){
 if(river.w<=0)return h;
 if(river.y>0)return river.x-max(.02,river.z);
 float bank=saturate(-river.z)*smoothstep(-16.,-4.,river.y);
 return lerp(h,river.x-river.y*.27,bank);
}
float2 demGrid(float2 ll){
 float2 d=ll-demBounds.xy;
 d.x-=360*round(d.x/360);
 return d*float2(1,-1)*demWindow.z;
}
float demMargin(float2 p){
 float2 e=min(p,demBounds.zw-1-p);
 return min(e.x,e.y);
}
float nearSurvey(float2 p){
 float2 q=abs(p-demWindow.xy-2047.5);
 return 1-smoothstep(1600.,2046.,max(q.x,q.y));
}
// The 4096-square fine window sits directly above the filtered overview.
// Its centres are posts, the overview centres are 5x5 block midpoints.
float demRead(float2 p,float fine){
 float2 inv=float2(1./4096,demWindow.w);
 float h=0;
 [branch]if(fine<1){
   float2 uv=clamp((p+.5)/5,.5,demBounds.zw/5-.5)+float2(0,4096);
   h=regionalDEM.SampleLevel(linearS,uv*inv,0);
 }
 [branch]if(fine>0){
   float2 uv=clamp(p-demWindow.xy+.5,.5,4095.5);
   h=lerp(h,regionalDEM.SampleLevel(linearS,uv*inv,0),fine);
 }
 return h*(32767./6.);
}
float regionalHeight(float2 ll,float parent){
 [branch]if(!demBounds.z)return parent;
 float2 p=demGrid(ll);
 float e=demMargin(p);
 [branch]if(e<=0)return parent;
 return lerp(parent,demRead(p,nearSurvey(p)),smoothstep(0.,160.,e));
}
float2 regionalSlope(float2 ll,float2 parent){
 [branch]if(!demBounds.z)return parent;
 float2 p=demGrid(ll);
 float e=demMargin(p);
 [branch]if(e<=0)return parent;
 float fine=nearSurvey(p);
 float2 dx=float2(1,0),dy=dx.yx;
 float2 g=float2(demRead(p+dx,fine)-demRead(p-dx,fine),
                 demRead(p-dy,fine)-demRead(p+dy,fine))*(.5*demWindow.z);
 return lerp(parent,g,smoothstep(0.,160.,e));
}
bool dryRoadBank(float2 ll);
bool regionalWater(float2 ll,float h,inout uint id,out float3 result){
 result=float3(h,0,0);
 [branch]if(!demBounds.z)return false;
 float2 p=demGrid(ll);
 [branch]if(demMargin(p)<160)return false;
 int2 cell=nearSurvey(p)>.5?int2(p-demWindow.xy+.5):int2((p+.5)/5)+int2(0,4096);
 int code=int(round(regionalDEM.Load(int3(cell,0))*32767));
 float level=code/6.;
 bool wetPost=(code&1) && h<level+5;
 [branch]if(wetPost)wetPost=!dryRoadBank(ll);
 if(wetPost){
   result=float3(level,1,1);
   if(!id)id=1427689;
 }else id=0;
 float4 river=riverSample(ll,0);
 [branch]if(river.w>0){
   bool wet=river.y>0;
   result.x=lerp(result.x,wet?river.x:riverBedHeight(h,river),river.w);
   if(river.w>=.5){
     result.yz=wet?1:0;
     id=wet?(id?id:1427689):0;
   }
 }
 return true;
}
