Texture2D<uint> roadPages:register(t49);
Texture2D<float4> roadData:register(t50);
Texture2D<uint> mauiRoofs:register(t53);
// Region metadata is uniform across a draw, including the mirror and VR views.
static const float4 roadHeader=roadData[uint2(0,0)];
static const float2 roadOrigin=roadHeader.yz;
static const bool islandRoads=roadOrigin.x< -140;
static const bool bigIslandRoads=roadHeader.w>1;
static const float2 roadExtent=float2(roadHeader.w,bigIslandRoads?.5625:roadHeader.w);
static const float2 roadScale=bigIslandRoads?float2(104850,110800):islandRoads?float2(roadOrigin.x< -159?103200:roadOrigin.x< -158?103700:104100,110800):float2(84900,111060);
float4 roadRecord(uint j){return roadData[uint2(j&4095,j>>12)];}
uint roadPage(float2 uv){
 if(any(uv<0)||any(uv>=roadExtent))return 0;
 return roadPages[uint2(uv*4096)];
}
float roadHeight(float2 ll,float h,out float depth){
 depth=0;
 float2 uv=ll-roadOrigin;
 uint j=roadPage(uv);
 [branch]if(j){
   uint2 v=uint2(uv*16384)&3;
   float z=roadRecord(j+1+v.y)[v.x];
   if(z>0){
     uint cut=uint(roadRecord(j).y);
     if(cut)depth=roadRecord(cut+v.y)[v.x];
     return z-depth;
   }
 }
 return h;
}
float roadHeight(float2 ll,float h){float drop;return roadHeight(ll,h,drop);}
// Distance to a finite centerline segment, including a round end cap.
float roadOffset(float2 p,float4 seg,out float2 local){
 float2 v=p-seg.xy;
 float inv=rsqrt(dot(seg.zw,seg.zw));
 float t=dot(v,seg.zw)*inv;
 local=float2(dot(v,float2(seg.w,-seg.z))*inv,t);
 return length(v-seg.zw*saturate(t*inv));
}
float roadGround(float2 uv,float raw){
 float2 cell=uv*16384;
 float2 f=frac(cell);
 float2 ll=roadOrigin+floor(cell)/16384;
 float stepLL=1./16384;
 bool upper=f.x+f.y>1;
 float a=roadHeight(ll+float2(stepLL,0),raw);
 float b=roadHeight(ll+float2(0,stepLL),raw);
 float c=roadHeight(ll+(upper?stepLL:0),raw);
 return c+(a-c)*(upper?1-f.y:f.x)+(b-c)*(upper?1-f.x:f.y);
}
// Visual streets have no grade, collision or navigation data. The original
// graded road material and runway paint are applied on top of this layer.
Texture2D<uint2> streetPages:register(t55);
uint2 streetPair(uint j){return streetPages.Load(int3(j&1023,j>>10,0));}
uint streetHeader(float2 p){
 uint2 cell=uint2(p/64.);
 uint block=streetPair((cell.y>>3)*256+(cell.x>>3)).x;
 if(!block)return 0;
 uint slot=(cell.y&7)*8+(cell.x&7);
 return streetPair(block+(slot>>1))[slot&1];
}
float4 streetLine(uint2 packed){
 float4 ends=float4(packed.x&2047,(packed.x>>11)&2047,packed.y&2047,(packed.y>>11)&2047)*.125-96;
 return float4(ends.xy,ends.zw-ends.xy);
}
bool visualStreetClear(float2 uv,float pad){
 if(any(uv<0)||any(uv>=roadExtent))return true;
 float2 p=uv*roadScale;
 uint page=streetHeader(p);
 float2 sub=frac(p/64.)*64;
 [loop]for(uint k=0;k<(page>>24);k++){
   uint2 bits=streetPair((page&0xffffff)+k);
   float4 lineSeg=streetLine(bits);
   float2 v=sub-lineSeg.xy;
   float2 diff=v-lineSeg.zw*saturate(dot(v,lineSeg.zw)/dot(lineSeg.zw,lineSeg.zw));
   float edge=((bits.x>>22)&63)*.25+pad;
   if(dot(diff,diff)<edge*edge)return false;
 }
 return true;
}
// One separating-axis test per segment instead of repeated point probes
// around the generated footprint. At most four 64 m cells intersect it.
bool streetBoxClear(float2 uv,float2 halfSize){
 if(any(uv<0)||any(uv>=roadExtent))return true;
 float2 p=uv*roadScale;
 int2 lo=int2(max(0.,floor((p-halfSize)/64.))),hi=int2(floor((p+halfSize)/64.));
 [loop]for(int y=lo.y;y<=hi.y;y++){
   [loop]for(int x=lo.x;x<=hi.x;x++){
     float2 origin=float2(x,y)*64.;
     uint page=streetHeader(origin);
     [loop]for(uint k=0;k<(page>>24);k++){
       uint2 bits=streetPair((page&0xffffff)+k);
       float4 seg=streetLine(bits);
       float2 r=halfSize+((bits.x>>22)&63)*.25;
       float2 axis=seg.zw*.5,mid=(origin-p)+seg.xy+axis;
       if(all(abs(mid)<=r+abs(axis)) &&
          abs(mid.x*axis.y-mid.y*axis.x)<=dot(r,abs(axis.yx)))return false;
     }
   }
 }
 return true;
}
void visualStreet(float2 delta,float2 gx,float2 gy,float dist,float daylight,inout float3 color){
 precise float2 uv=(geo.xy-roadOrigin)+delta;
 [branch]if(dist>=12500 || any(uv<0) || any(uv>=roadExtent))return;
 float2 p=uv*roadScale;
 uint page=streetHeader(p);
 [branch]if(!page)return;
 float2 dx=gx*roadScale,dy=gy*roadScale;
 float2 sub=frac(p/64.)*64;
 float best=100;
 float4 chosen=0;
 uint flags=0;
 [loop]for(uint k=0;k<(page>>24);k++){
   uint2 bits=streetPair((page&0xffffff)+k);
   float4 seg=streetLine(bits);
   float2 v=sub-seg.xy;
   float2 diff=v-seg.zw*saturate(dot(v,seg.zw)/dot(seg.zw,seg.zw));
   float edge=length(diff)-float((bits.x>>22)&63)*.25;
   if(edge<best){
     best=edge;chosen=seg;flags=(bits.x>>22)|((bits.y>>22)<<10);
   }
 }
 [branch]if(best>4.9 || !flags)return;
 [branch]if(airportSite(geo.xy+delta))return;
 float2 axis=normalize(chosen.zw),right=float2(axis.y,-axis.x);
 float fw=max(.025,abs(dot(dx,right))+abs(dot(dy,right)));
 float halfWidth=(flags&63)*.25;
 uint kind=(flags>>10)&3;
 bool residential=kind==2;
 float range=kind==3?12500.:kind==1?10500.:8500.;
 float fade=(1-smoothstep(range*.62,range,dist))*(1-smoothstep(halfWidth*1.45,halfWidth*4.5,fw));
 [branch]if(fade<=0)return;
 float aa=clamp(.5*fw,.04,4.75);
 float road=1-smoothstep(-aa,aa,best);
 float near=1-smoothstep(270,750,dist);
 float shoulder=residential?1.75:kind==1?1.25:.55;
 float outer=1-smoothstep(shoulder-aa,shoulder+aa,best);
 float3 asphalt=residential?float3(.126,.125,.12):float3(.09,.094,.10);
 float3 verge=kind==3?float3(.165,.15,.13):float3(.33,.31,.275);
 [branch]if(dist<1450){
   float grain=pavementMap(p,dx,dy,.046).g-.5;
   asphalt*=1+grain*.44;
   verge*=1+grain*.32;
   [branch]if(near>0){
     float2 rel=sub-chosen.xy;
     float x=dot(rel,right),u=dot(rel,axis)+(flags>>12)*.0625;
     float along=max(.025,abs(dot(dx,axis))+abs(dot(dy,axis)));
     float textureDetail=pavementMap(p,dx,dy,.58).g-.5;
     asphalt*=1+near*.37*textureDetail;
     if(kind==1 || kind==3){
       float lanes=max(1.,float((flags>>6)&7));
       float side=max(1.,halfWidth-.95);
       float stripe=bar(abs(x)-side,.09,fw);
       float div=bar(repeatDist(x+side,2*side/lanes),.076,fw)*bar(repeatDist(u,12),1.5,along);
       float single=(flags&512)?bar(x+side,.09,fw):bar(abs(x)-.13,.064,fw);
       float ink=near*.74*saturate(1-fw*.48);
       asphalt=lerp(asphalt,float3(.8,.78,.71),ink*max(stripe,div*step(abs(x),side)));
       asphalt=lerp(asphalt,float3(.92,.54,.08),ink*single);
     }
     if(residential || kind==1){
       float curb=bar(best-.13,.105,fw);
       float seam=bar(repeatDist(u,1.65),.018,along);
       verge*=1+near*(.26*curb-.21*seam-.21*bar(best-.29,.042,fw));
       asphalt*=1-.32*near*bar(best+.14,.13,fw);
     }
   }
 }
 float3 painted=asphalt*road+verge*max(0.,outer-road);
 color+=fade*smoothstep(.01,.45,daylight)*(painted-color*outer);
}

bool roadClearance(float2 ll,float pad){
 float2 uv=ll-roadOrigin;

 uint j=roadPage(uv);
 [branch]if(!j)return false;
 uint count=uint(roadRecord(j).x);
 [loop]for(uint k=0;k<count;k++){
   float2 local;
   if(roadOffset(uv*roadScale,roadRecord(j+5+k*2),local)<roadRecord(j+6+k*2).x+pad)return true;
 }
 return false;
}
void roadMaterial(float2 delta,float2 gx,float2 gy,float dist,float deck,inout float3 color,inout float3 normal){
 [branch]if(dist>6000)return;
 precise float2 uv=(geo.xy-roadOrigin)+delta;
 uint j=roadPage(uv);
 [branch]if(!j)return;
 uint count=uint(roadRecord(j).x);
 float2 p=uv*roadScale,dx=gx*roadScale,dy=gy*roadScale;
 float best=100,crossing=100;
 float2 local=0,axis=0;
 float4 info=0;
 [loop]for(uint k=0;k<count;k++){
   float4 seg=roadRecord(j+5+2*k),style=roadRecord(j+6+2*k);
   if(deck>6){
     if(abs(dot(normalize(seg.zw),float2(cos(deck-10),sin(deck-10))))<.94)continue;
     if(style.w>=4)style.w-=4;
   }else if(style.w>=4)continue;
   float2 q;
   float d=roadOffset(p,seg,q)-style.x;
   float2 dir=normalize(seg.zw);
   bool other=abs(dot(axis,dir))<.78;
   if(d<best){
     if(other)crossing=min(best,crossing);
     best=d;info=style;axis=dir;local=q;
   }else if(other)crossing=min(d,crossing);
 }
 [branch]if(best>2)return;
 float quality=roadRecord(0).x;
 float reach=(quality==0?850:quality==1?2000:3500)*(info.y!=0?1.65:1);
 float fade=1-smoothstep(.55*reach,reach,dist);
 if(fade<=0)return;
 float2 right=float2(axis.y,-axis.x);
 float fw=clamp(abs(dot(dx,right))+abs(dot(dy,right)),.015,2);
 float coverage=1-smoothstep(-fw*.5,.18+.5*fw,best);
 float3 base=lerp(float3(.117,.118,.122),float3(.32,.306,.282),info.w);
 float weather=pavementMap(p,dx,dy,.046).g-.5;
 if(info.w==2){
   base=float3(.30,.235,.19)*(1+weather*.95);
   info.y=0;
 }else base*=1+weather*.53;
 [branch]if(quality>=1 && dist<420){
   float4 grit=pavementMap(p,dx,dy,.58);
   float detail=1-smoothstep(160,420,dist);
   base*=1+(grit.g-.5)*.48*detail;
   if(quality==2 && dist<90)base*=1+(pavementMap(p,dx,dy,2.5).g-.5)*.62*(1-smoothstep(30,90,dist));
 }
 float lanes=abs(info.y);
 if(lanes>0){
   float x=local.x,edge=info.x-.95;
   float laneWidth=2*edge/lanes;
   float u=local.y+info.z;
   float lineDist=repeatDist(x+edge,laneWidth);
   float across=clamp(abs(dot(dx,axis))+abs(dot(dy,axis)),.04,8);
   float dashed=bar(repeatDist(u,12),1.5,across)*bar(lineDist,.075,fw);
   float white=max(bar(abs(x)-edge,.085,fw),dashed*saturate((edge-abs(x)-.2)/fw));
   if(info.y<0 && abs(x)<.5)white=0;
   float yellow=info.y>0?bar(x+edge,.09,fw):bar(abs(x)-.13,.064,fw);
   float paint=smoothstep(-1,.45,crossing)*(.84+weather*.25);
   float tire=repeatDist(lineDist-laneWidth*.5,laneWidth);
   base*=1-.12*bar(tire-.8,.23,fw+.18);
   base=lerp(base,float3(.86,.84,.77),white*paint);
   base=lerp(base,float3(.95,.55,.042),yellow*paint);
 }
 uint walk=uint(roadRecord(j).z);
 [branch]if(walk && dist<450){
   float4 stripe=roadRecord(walk);
   float2 lateral=float2(stripe.w,-stripe.z);
   float s=dot(p-stripe.xy,stripe.zw),t=dot(p-stripe.xy,lateral);
   float along=max(.015,abs(dot(dx,stripe.zw))+abs(dot(dy,stripe.zw)));
   float transverse=max(.015,abs(dot(dx,lateral))+abs(dot(dy,lateral)));
   float zebra=bar(s,1.65,along)*bar(repeatDist(t,.98),.25,transverse);
   float stop=bar(s+3.6,.23,along);
   if(info.y<0 && local.x<0)stop=bar(s-3.6,.23,along);
   float pigment=max(zebra,stop)*bar(t,min(13.,info.x),transverse)*coverage;
   base=lerp(base,float3(.88,.86,.77),pigment*(.82+weather*.22));
 }
 float shoulder=1-smoothstep(0,1.55,best);
 color=lerp(color,lerp(float3(.19,.168,.14)*(1+weather),base,coverage),fade*max(coverage,shoulder*.85));
 normal=normalize(lerp(normal,float3(0,1,0),fade*coverage*.92));
}
