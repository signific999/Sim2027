Texture2D<float2> apronMask:register(t18);
Texture2D<float2> apronGrade:register(t19);
Texture2D<float4> taxiSegments:register(t20);

struct MapFrame {
 float4 anchor,scale,atlas;
 float2 size;
 float datum;
 int start;
};
MapFrame mapFrame(int site){
 MapFrame m;
 m.anchor=strips[int2(2,site)];
 m.scale=strips[int2(3,site)];
 m.atlas=strips[int2(4,site)];
 m.size=strips[int2(1,0)].zw;
 m.datum=strips[int2(1,site)].w;
 m.start=int(strips[int2(1,site)].z);
 return m;
}
float2 rotateTaxi(float2 p){
 return float2(.996123*p.x-.08782*p.y,.08782*p.x+.996123*p.y);
}
float2 taxiSpace(MapFrame m,float2 d){
 float2 p=d*m.scale.xy;
 return m.atlas.w>0?rotateTaxi(p):p;
}
float2 taxiPosition(MapFrame m,float2 origin,float2 offset){
 precise float2 p=((origin-m.anchor.xy)+offset)*m.scale.xy-m.anchor.zw;
 return m.atlas.w>0?float2(2200,328)+rotateTaxi(p):p;
}
bool inTaxiMap(MapFrame m,float2 p){
 return all(p>=8)&&all(p<m.scale.zw-8);
}
float2 taxiHeights(MapFrame m,float2 p){
 return apronGrade.SampleLevel(linearS,(p+m.atlas.xy)/m.size,0)*float2(m.atlas.z,1);
}
float taxiHeight(int site,float2 ll,float h){
 MapFrame m=mapFrame(site);
 float2 p=taxiPosition(m,ll,0);
 [branch]if(inTaxiMap(m,p)){
   float2 z=taxiHeights(m,p);
   h=lerp(h,m.datum+z.x,z.y);
 }
 return h;
}
float4 segmentAt(int k){return taxiSegments[int2(k%1024,k/1024)];}
float2 taxiInk(MapFrame m,float2 p,float2 dx,float2 dy,float dist){
 int2 tile=int2(p/32);
 float2 header=segmentAt(m.start+tile.y*int(m.scale.z/32)+tile.x).xy;
 float ink=0,back=0,holdPaint=0,holdBase=0;
 [loop]for(int j=0;j<int(header.y);j++){
   float4 lineData=segmentAt(m.start+int(header.x)+j);
   float2 a=float2(abs(lineData.x),lineData.y);
   float2 ab=lineData.zw-a;
   float len=max(.0001,length(ab));
   float2 t=ab/len,n=float2(-t.y,t.x);
   float u=dot(p-a,t),v=dot(p-a,n);
   float fw=max(.001,abs(dot(dx,n))+abs(dot(dy,n)));
   float along=max(.001,abs(dot(dx,t))+abs(dot(dy,t)));
   if(lineData.x<0){
     // Four parallel hold bars, two solid on the taxi side.
     float side=bar(u-len*.5,len*.5,along);
     float dash=bar(repeatDist(u,1.83),.4575,along);
     float solid=max(bar(v+.23,.076,fw),bar(v+.69,.076,fw));
     float broken=max(bar(v-.23,.076,fw),bar(v-.69,.076,fw));
     holdPaint=max(holdPaint,side*max(solid,dash*broken));
     holdBase=max(holdBase,side*bar(v,1.,fw));
   }else{
     float d=length(float2(v,u-clamp(u,0,len)));
     ink=max(ink,bar(d,.102,fw));
     back=max(back,bar(d,.19,fw));
   }
 }
 return float2(max(holdPaint,ink*(1-holdBase)),max(holdBase,back))*(1-smoothstep(320.,1100.,dist));
}
// Draw the underlying concrete/asphalt before the runway. Return paint
// separately so a lead-in can continue across a shoulder without a seam.
float3 taxiMaterial(int site,float2 delta,float2 gx,float2 gy,float dist,int quality,
                    inout float3 color,inout float3 normal,float2 conditions,inout float4 wet,float4 layer,bool custom){
 MapFrame m=mapFrame(site);
 float2 p=taxiPosition(m,geo.xy,delta);
 if(!inTaxiMap(m,p))return 0;
 float2 z=taxiHeights(m,p);
 if(z.y<=0)return 0;
 float2 field=apronMask.SampleLevel(linearS,(p+m.atlas.xy)/m.size,0);
 float clearance=(field.x*255.-128.)/16.;
 float2 dx=taxiSpace(m,gx),dy=taxiSpace(m,gy);
 float2 fw=max(.001,abs(dx)+abs(dy));
 float aa=clamp(max(fw.x,fw.y),.075,10.);
 float coverage=saturate(.5+clearance/aa)*(1-smoothstep(8200,17000,dist));
 float2 ink=0;
 [branch]if(dist<1100)ink=taxiInk(m,p,dx,dy,dist);
 if(coverage>0){
   float2 slope=float2(taxiHeights(m,p+float2(4,0)).x-taxiHeights(m,p-float2(4,0)).x,
                       taxiHeights(m,p+float2(0,4)).x-taxiHeights(m,p-float2(0,4)).x)/8;
   float3 n=normalize(float3(-.996123*slope.x-.08782*slope.y,1.,.996123*slope.y-.08782*slope.x));
   if(m.atlas.w==0)n=normalize(float3(-slope.x,1,slope.y));
   float4 mid=pavementMap(p,dx,dy,float2(.051,.063));
   float4 large=pavementMap(p,dx,dy,float2(.006,.009));
   float concrete=lerp(.65,1.,field.y);
   float3 base=lerp(float3(.155,.151,.144),float3(.36,.344,.318),concrete);
   float2 slab=float2(repeatDist(p.x,5.08),repeatDist(p.y,5.08));
   float seam=max(bar(slab.x,.019,fw.x),bar(slab.y,.019,fw.y));
   float tile=frac(dot(floor(p/5.08),float2(.719,.416)));
   float variation=(large.g-.5)*.42+(mid.g-.5)*.33;
   variation+=concrete*((tile-.5)*.088-.57*seam)*(1-smoothstep(.45,3,max(fw.x,fw.y)));
   if(quality>0 && dist<600){
     float4 stone=pavementMap(p,dx,dy,float2(.41,.41));
     variation+=((stone.g-.5)*.26+(stone.r-.5)*.47-mid.b*.32)*(1-smoothstep(200,600,dist));
     if(quality>1 && dist<90){
       float grain=pavementMap(p,dx,dy,float2(1.54,1.54)).r-.5;
       float fade=1-smoothstep(42,90,dist);
       variation+=.37*grain*fade;
       n=normalize(n+float3(stone.r-.5,0,grain)*.18*fade);
     }
   }
   float edge=max(bar(clearance-.63,.076,aa),bar(clearance-.94,.076,aa));
   edge*=1-smoothstep(60,220,dist);
   // Keep edge stripes out of runway openings.
   float filmWet=custom?layer.y:conditions.y;
   base*=wetDiffuse(filmWet,lerp(wetAsphalt,wetConcrete,concrete));
   if(field.y<.5)base=lerp(base,float3(.9,.64,.04)*wetDiffuse(filmWet,wetPaint),edge*(1-ink.y));
   float4 finish=airportFinish(base*max(.3,1+variation),conditions,smoothstep(0,.6,clearance),large.g-.5,0,layer,custom?1:0);
   color=lerp(color,finish.rgb,coverage);
   ink*=1-finish.a;
   float4 film=wetFilm(custom?max(layer.z,filmWet):filmWet,finish.a,large.g-.5,float2(variation,0),0,field.y<.5?edge*(1-ink.y):0);
   if(custom)film.y=lerp(film.y,.97,max(layer.z,saturate(layer.w/5)));
   wet=lerp(wet,film,coverage);
   normal=normalize(lerp(normal,n,coverage));
 }
 return float3(ink,coverage);
}
