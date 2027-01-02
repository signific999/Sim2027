// Corresponds to airfield::Catalog::upload. All distances in metres.
Texture2D<float4> strips : register(t16);
Texture2D<float4> paving : register(t17);

float2 toStrip(float2 en,float4 axis){
 return float2(dot(en,float2(axis.w,-axis.z)),dot(en,axis.zw));
}
float2 stripPosition(float2 origin,float2 offset,int j,float4 axis){
 float4 anchor=strips[int2(0,j)];
 precise float2 en=((origin-anchor.xy)+offset)*axis.xy-anchor.zw;
 return toStrip(en,axis);
}
Texture2D<uint> airportIndex:register(t21);
int airportSite(float2 ll){
 int first=int(airportIndex.Load(int3(int2((ll-float2(-180,90))*float2(4,-4)),0)));
 [branch]if(first>0){
   int count=int(strips[int2(1,0)].x);
   [loop]for(int i=first;i<=count;i++){
     float4 b=strips[int2(0,i)];
     if(all(ll>=b.xy)&&all(ll<=b.zw))return i;
   }
 }
 return 0;
}
// Cubic Hermite profile through five equally spaced elevation stations.
// Return elevation and longitudinal grade for material shading.
float2 station(float s,float len,float4 h,float last){
 float u=saturate(s/len)*4;
 float4 p=u<1?h.xxyz:u<2?h:u<3?float4(h.yzw,last):float4(h.zw,last,last);
 float t=u-min(3.,floor(u));
 float m=.5*(p.z-p.x),n=.5*(p.w-p.y),d=p.z-p.y;
 return float2(p.y+d*t*t*(3-2*t)+t*(1-t)*((1-t)*m-t*n),
               (6*t*(1-t)*d+(1-t)*(1-3*t)*m+t*(3*t-2)*n)*4/len);
}
// Box-filtered coverage in runway coordinates. Thin lines retain their
// integrated brightness even when projected to less than a pixel.
float bar(float x,float halfSize,float fw){
 return saturate((halfSize+.5*fw-abs(x))/fw)*min(1.,2*halfSize/fw);
}
float repeatDist(float x,float spacing){
 return abs(frac(x/spacing+.5)-.5)*spacing;
}
float glyph(int key,float2 p,float2 fw){
 float2 uv=p/float2(6.1,-18.29)+.5;
 if(any(abs(uv-.5)>.56))return 0;
 float2 cell=float2(key%4,key/4);
 float lod=clamp(log2(max(fw.x*18.36,fw.y*6.12)),0.,3.);
 return paving.SampleLevel(anisotropicS,(cell+.0625+.875*uv)*.25,lod).a;
}
float runwayPaint(float2 pos,float2 fw,float4 r,float4 ends,float4 paint,float style){
 bool reverseEnd=pos.y>.5*(r.x+ends.y-ends.z);
 float x=reverseEnd?-pos.x:pos.x,ax=abs(x);
 float s=reverseEnd?r.x-pos.y-ends.z:pos.y-ends.y;
 if(style<0){
   return bar(ax-abs(s-24)*.45,1.05,fw.x+.45*fw.y)*bar(s-24,12,fw.y);
 }
 int code=int(reverseEnd?paint.y:paint.x);
 style=reverseEnd?floor(style/4):fmod(style,4);
 float edge=bar(ax-r.y+.46,.46,fw.x);
 if(s<0){
   float y=frac((-s-5)/30)*30;
   float arrow=bar(ax-y*.42,.36,fw.x+.42*fw.y)*bar(y-3,3,fw.y);
   if(s>-16)return max(edge,bar(abs(abs(ax-10)-5)-(-s-4)*.31,.38,fw.x+.31*fw.y)*bar(s+9,5,fw.y));
   if(s<-(reverseEnd?ends.z:ends.y)+6)return edge;
   return max(edge,max(arrow,bar(x,.23,fw.x)*bar(y-10,9,fw.y)));
 }
 float mark=style>1?0:edge;
 // 100, 150 and 200 ft runways have 8, 12 and 16 threshold stripes.
 float pairs=r.y<18?4:r.y<26?6:8;
 float spacing=(r.y-1.05)/pairs;
 float threshold=bar(repeatDist(ax-spacing,spacing),spacing*.25,fw.x)
               *bar(ax-(pairs+1)*.5*spacing,(pairs*.5-.06)*spacing,fw.x);
 if(style<=1)mark=max(mark,threshold*bar(s-27.43,22.86,fw.y));
 if(style<=1)mark=max(mark,bar(s-1.5,1.5,fw.y));

 int side=code/100;
 float digits=style>1?25.:side>0?91.44:68.58;
 if(side>0)mark=max(mark,glyph(9+side,float2(x,s-64),fw));
 if(code%100>=10)mark=max(mark,glyph((code/10)%10,float2(x+4.57,s-digits),fw));
 mark=max(mark,glyph(code%10,float2(code%100>=10?x-4.57:x,s-digits),fw));
 float dash=bar(repeatDist(s-digits-39.62,60.96),18.29,fw.y);
 if(s>digits+16)mark=max(mark,bar(x,.457,fw.x)*lerp(dash,.6,smoothstep(20,60,fw.y)));
 // Paired aiming blocks and groups of 3, 2, 1 touchdown-zone bars.
 if(style>1)return mark;
 mark=max(mark,bar(ax-min(14.63,r.y*.63),min(4.57,r.y*.2),fw.x)*bar(s-327.66,22.86,fw.y));
 if(style>0)return mark;
 int group=int(round((s-11.43)/152.4));
 if(group>=1 && group<=6 && group!=2 && group*152.4<(r.x-ends.y-ends.z)*.5-250){
   int count=group==1?3:group<=4?2:1;
   float lines=bar(ax-12.19,.457,fw.x);
   if(count>=2)lines=max(lines,bar(ax-13.72,.457,fw.x));
   if(count>=3)lines=max(lines,bar(ax-15.25,.457,fw.x));
   mark=max(mark,lines*bar(s-11.43-group*152.4,11.43,fw.y));
 }
 return mark;
}

float4 pavementMap(float2 p,float2 dx,float2 dy,float2 scale){
 return paving.SampleGrad(anisotropicS,p*scale,dx*scale,dy*scale);
}
// Apply snow after paint and rubber. Cleared lanes retain the normal wet
// response, shoulders stay unplowed. Variation reuses filtered paving samples.
// Override coverage already includes treatment. Preserve inherited weather
// on the surrounding ground and blend through the pavement's edge mask.
float4 airportFinish(float3 base,float2 conditions,float clearedArea,float grain,float tracks,float4 layer,float mask){
 float snow=lerp(conditions.x*(1-lighting[seasonBase+2].z*clearedArea),layer.x,mask);
 float ice=layer.z*mask;
 float3 color=lerp(base,base*.65+float3(.09,.12,.15),ice*.65);
 snow=saturate(snow+snow*(1-snow)*grain*1.6)*(1-.68*tracks);
 return float4(lerp(color,snowTint*(.94+.16*grain-.17*tracks),snow),snow);
}
float4 pavementFinish(float3 base,float2 conditions,float clearedArea,float grain,float tracks){
 return airportFinish(base,conditions,clearedArea,grain,tracks,0,0);
}
// Strength, smoothness and two tangent slopes. All grain is mip-filtered
// in road coordinates. Pooling smooths the aggregate, paint has its own lobe.
float4 wetFilm(float amount,float snow,float grain,float2 grit,float tracks,float paint){
 float aggregate=grit.x-grit.y*.48;
 float pool=smoothstep(.62,1,amount)*smoothstep(.10,.37,.085*tracks-.72*grain-.31*aggregate);
 float gloss=saturate(.57*amount+.24*pool+.12*tracks-.20*grain-.94*aggregate);
 gloss=lerp(gloss,saturate(.77*amount-.38*aggregate),paint);
 float relief=(1-.48*pool)*(1-.57*paint);
 float gain=clamp(1-2.8*aggregate*relief,.22,2.1);
 return float4(amount*(1-snow)*gain,gloss,grit*(.23*relief));
}
// Analytic sky dome, without tracing the scene or sampling the cloud volume.
// Direct light is shadowed separately. Stretch the solar glint along the
// reflection plane and vary roughness over the aggregate and shallow pools.
float roadSkyVisibility(float3 p,float3 reflected);
float3 wetPavementNormal(float3 n,float4 film){
 return normalize(n+float3(film.z,0,film.w));
}
float3 wetPavementLight(float3 p,float3 n,float3 viewDir,float4 film,float3 beam,float day,float transmission){
 [branch]if(film.x<=0)return 0;
 float3 r=reflect(-viewDir,n);
 float facing=saturate(dot(n,viewDir));
 float grazing=1-facing;
 float fresnel=.025+.58*grazing*grazing*grazing*grazing*grazing;
 float3 horizon=lerp(float3(.92,.43,.23),float3(.64,.77,.91),smoothstep(.01,.32,sun.y));
 float3 dome=lerp(horizon,float3(.085,.28,.58),smoothstep(0,.68,r.y));
 dome=lerp(float3(.46,.49,.53),dome,saturate(transmission));
 // The valley map represents terrain only. Blur the horizon over the
 // water film, retaining a small amount of light from reflected ground.
 dome*=lerp(.105,1,roadSkyVisibility(p,r));
 float gloss=film.y;
 float sheen=film.x*(.15+.85*gloss*gloss);
 float3 across=cross(n,viewDir);
 across*=rsqrt(max(.001,dot(across,across)));
 float side=dot(across,sun.xyz);
 float error=max(0,1-dot(r,sun.xyz))+side*side*1.65;
 float glint=exp2(-error*lerp(42,360,gloss*gloss));
 return sheen*(dome*day*fresnel+beam*glint*(.47+1.15*gloss));
}
#include "taxiway.hlsli"
float gradedHeight(float2 ll,float h){
 int site=airportSite(ll);
 [branch]if(site>0){
   h=taxiHeight(site,ll,h);
   int2 span=int2(strips[int2(1,site)].xy);
   bool crossing=strips[int2(5,site)].x>0;
   [loop]for(int k=0;k<span.y;k++){
     int j=span.x+(crossing?span.y-1-k:k);
     float4 a=strips[int2(1,j)],r=strips[int2(2,j)];
     float2 p=stripPosition(ll,0,j,a);
     float x=abs(p.x),u=min(x,r.y);
     float2 pads=strips[int2(6,j)].zw;
     float d=max(x-r.y-r.z,max(-p.y-pads.x,p.y-r.x-pads.y));
     if(d<50){
       float z=station(p.y,r.x,strips[int2(3,j)],strips[int2(4,j)].x).x;
       z-=r.w*(u*u/r.y+2*(x-u));
       h=lerp(z,h,smoothstep(7,50,d));
       if(!crossing && d<=7)break;
     }
   }
 }
 return h;
}

float runwayMaterial(float2 delta,float2 gx,float2 gy,float dist,float3 viewDir,float2 taxiState,
                     inout float3 color,inout float3 normal,float2 conditions,inout float4 wet){
 if(dist>18000)return 0;
 int site=airportSite(geo.xy+delta);
 [branch]if(site==0)return 0;
 int2 span=int2(strips[int2(1,site)].xy);
 int quality=int(strips[int2(1,0)].y);
 // Match Ground::Airport::match. Only scan additional slots over airport
 // pixels with multiple active overrides. A site outranks the wildcard.
 int ruleBase=seasonBase+7;
 float4 control=lighting[ruleBase];
 int count=(int)control.x;
 [branch]if(count>1 && control.y!=site){
   [loop]for(int n=1;n<count;++n){
     int slot=seasonBase+7+3*n;
     float4 candidate=lighting[slot];
     if(candidate.y==site || candidate.y==0){
       ruleBase=slot;
       control=candidate;
       if(candidate.y==site)break;
     }
   }
 }
 bool custom=count>0 && (control.y==0 || control.y==site);
 bool taxiCustom=custom && control.z!=1;
 float4 runwayLayer=custom?lighting[ruleBase+1]:0,taxiLayer=taxiCustom && control.z==2?lighting[ruleBase+2]:runwayLayer;
 float3 taxi=taxiMaterial(site,delta,gx,gy,dist,quality,color,normal,taxiState,wet,taxiLayer,taxiCustom);
 float taxiWet=taxiCustom?taxiLayer.y:taxiState.y;
 float specular=0;
 [loop]for(int j=span.x;j<span.x+span.y;j++){
   float4 a=strips[int2(1,j)],r=strips[int2(2,j)];
   float2 p=stripPosition(geo.xy,delta,j,a);
   float endDist=min(p.y,r.x-p.y),x=abs(p.x);
   float2 pads=strips[int2(6,j)].zw;
   float d=max(x-r.y-r.z,max(-p.y-pads.x,p.y-r.x-pads.y));
   if(d>=50)continue;
   float4 ends=strips[int2(4,j)],paint=strips[int2(5,j)],opt=strips[int2(6,j)];
   float slope=endDist>=0?station(p.y,r.x,strips[int2(3,j)],ends.x).y:0;
   float2 across=float2(a.w,-a.z);
   float2 tilt=across*2*r.w*clamp(p.x/r.y,-1.,1.)-a.zw*slope;
   float3 n=normalize(float3(tilt.x,1,tilt.y));
   normal=normalize(lerp(n,normal,smoothstep(7,50,d)));
   if(d>4)continue;
   float2 dx=toStrip(gx*a.xy,a),dy=toStrip(gy*a.xy,a);
   float2 fw=max(.0005,abs(dx)+abs(dy));
   float influence=bar(x,r.y+r.z,max(1.,min(fw.x,8)))*bar(p.y-(r.x+pads.y-pads.x)*.5,(r.x+pads.x+pads.y)*.5,max(1.,min(fw.y,8)))
                  *(1-smoothstep(8500,18000,dist));
   float pavement=bar(x,r.y,fw.x);
   float concrete=ends.w*pavement;
   float2 uv=p+opt.x*float2(4.39,13.87);
   float4 weather=pavementMap(uv,dx,dy,float2(.019,.007));
   float4 mid=pavementMap(uv,dx,dy,float2(.063,.054));
   float3 base=lerp(float3(.145,.144,.141),float3(.39,.373,.34),concrete);
   base*=.79+.21*pavement;
   float variation=(weather.g-.5)*.54+(mid.g-.5)*.32;
   // Fade the shoulders into taxiway photographs along the outer edge.
   if(r.z>0)influence*=1-.76*smoothstep(r.y+.25*r.z,r.y+r.z,x);
   float2 slab=float2(repeatDist(p.x,4.572),repeatDist(p.y,6.096));
   float joint=max(bar(slab.x,.015,fw.x),bar(slab.y,.015,fw.y));
   float2 slabID=floor(p/float2(4.572,6.096));
   float block=frac(dot(frac(slabID*.3127),float2(18.52,5.32)));
   variation+=concrete*((block-.5)*.084-.59*joint)*(1-smoothstep(.5,3,max(fw.x,fw.y)));
   float4 track=pavementMap(uv,dx,dy,float2(.28,.006));
   float landing=min(p.y-ends.y,r.x-ends.z-p.y);
   float touchdown=smoothstep(80,310,landing)*(1-smoothstep(450,1100,landing));
   float lanes=exp(-.095*(x-4)*(x-4))+.22*exp(-x*x);
   float rubber=paint.w*touchdown*lanes*saturate(.54+1.24*(track.g-.5)+.76*(track.r-.5));
   float mark=runwayPaint(p,fw,r,ends,paint,opt.y)*pavement;
   if(endDist<0){
     float pitch=(p.y<0?pads.x:pads.y)<50?15.24:30.48;
     mark=bar(repeatDist(-endDist-x-1,pitch),1.1,fw.x+fw.y)*pavement;
     mark=max(mark,bar(endDist+1.5,1.5,fw.y)*pavement);
     variation-=.14;
   }
   float fade=1-paint.z*(.22+weather.g);
   float grain=0;
   [branch]if(quality>0 && dist<700){
     float4 stone=pavementMap(uv,dx,dy,float2(.47,.47));
     float nearFade=1-smoothstep(250,700,dist);
     grain=(stone.r-.5)*nearFade;
     variation+=nearFade*((stone.g-.5)*.22-mid.b*.42*smoothstep(.30,.69,weather.g)+grain*.47);
     float repair=smoothstep(.76,.79,mid.g)*smoothstep(.47,.5,weather.g);
     variation-=repair*.19*nearFade;
     fade*=1-paint.z*smoothstep(.62,.95,stone.g)*nearFade;
     [branch]if(quality>1 && dist<100){
       float4 grit=pavementMap(uv,dx,dy,float2(1.51,1.51));
       float close=1-smoothstep(45,100,dist);
       float groove=bar(repeatDist(p.y,.0381),.0032,fw.y)*(1-smoothstep(.009,.034,fw.y));
       variation+=close*((grit.r-.5)*.40-.20*groove);
       float2 bump=(across*grain+a.zw*(grit.r-.5))*.21;
       n=normalize(n+float3(bump.x,0,bump.y)*close);
     }
   }
   float3 ink=(opt.y<0 || endDist<0)?float3(.95,.63,.045):float3(.87,.865,.81);
   float mask=custom?1:0;
   float filmWet=custom?runwayLayer.y:conditions.y;
   base*=wetDiffuse(filmWet,lerp(wetAsphalt,wetConcrete,concrete));
   ink*=wetDiffuse(filmWet,wetPaint);
   float3 albedo=lerp(base*max(.32,1+variation),ink*fade*(1+.17*grain),mark);
   albedo*=1-.74*rubber;
   float4 finish=airportFinish(albedo,conditions,pavement,weather.g-.5,0,runwayLayer,mask);
   color=lerp(color,finish.rgb,influence);
   float4 film=wetFilm(max(filmWet,runwayLayer.z*mask),finish.a,weather.g-.5,float2(grain,0),rubber,mark);
   film.y=lerp(film.y,.97,mask*max(runwayLayer.z,saturate(runwayLayer.w/5)));
   wet=lerp(wet,film,influence);
   normal=normalize(lerp(normal,n,influence));
   float spec=pow(saturate(dot(reflect(-sun.xyz,n),viewDir)),lerp(11.,32.,mark));
   taxi.xy*=(1-pavement*(1-smoothstep(.6,3,x)))*(1-finish.a*influence);
   specular=influence*(.026+.046*mark+.06*rubber)*spec*(1-finish.a);
   break;
 }
 color*=1-.67*taxi.y;
 color=lerp(color,float3(.97,.61,.025)*wetDiffuse(taxiWet,wetPaint),taxi.x);
 wet.y=lerp(wet.y,.77*taxiWet,taxi.x);
 wet.zw*=1-.57*taxi.x;
 return specular;
}
