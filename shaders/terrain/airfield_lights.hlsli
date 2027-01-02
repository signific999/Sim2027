Texture2D<float4> fieldFixtures:register(t22);
struct FieldV {
 float3 cityPos:TEXCOORD5;
 nointerpolation float4 facade:TEXCOORD4;
 nointerpolation float coverage:TEXCOORD6;
 float2 roofMeters:TEXCOORD2;
 nointerpolation float2 building:TEXCOORD3;
 float4 clip:SV_Position;
 float2 uv:TEXCOORD0;
 nointerpolation float4 params:TEXCOORD1;
};
// The field pipeline already supports depth-tested emissive sprites and
// opaque signs. Two short nearby strips form the post and luminaire.
FieldV streetVertex(uint id,uint instance){
 FieldV o=(FieldV)0;
 o.clip=float4(0,0,0,-1);
 bool pole=asuint(bodies[0].x)==0xfffffffeu;
 int edge=pole?24:192;
 float2 camera=(geo.xy-roadOrigin)+float2(cellFraction&65535,cellFraction>>16)/1073741824.;
 int2 cell=int2(floor(camera*roadScale/40))+int2(instance%edge,instance/edge)-edge/2;
 uint word=streetAt(cell);
 if(!word)return o;
 uint type=(word>>14)&3;
 float2 loc=cell*40.+lampOffset(word);
 float2 delta=loc/roadScale-camera;
 float2 meters=radians(delta)*float2(6387000*cos(radians(geo.y)),6366000);
 float elevation=(int(word>>20)-32)*.625-geo.z-dot(meters,meters)/12740000.;
 float h=type>=2?10:6.8;
 float3 p=float3(meters.x,elevation+h,meters.y);
 float d=length(p);
 if(d>(pole?425.:3700.))return o;
 float fade=(1-smoothstep(2200.,3700.,d))*(1-smoothstep(-.14,-.012,sun.y))*localLampCoverage(loc/roadScale);
 uint k=id%6;
 float2 corner=float2((k==1||k==2||k==4)?1:-1,(k==2||k==4||k==5)?1:-1);
 o.uv=corner;
 if(pole){
   float2 side=normalize(rightAxis.xz+float2(.00001,0));
   p.xz+=side*corner.x*(id<6?.075:.19);
   if(id>=6)p.xz+=toRoad(word)*(.69+.72*corner.x);
   p.y+=id<6?(corner.y-1)*.5*(h+1):.08+corner.y*.09;
   o.params=float4(31,fade*(1-smoothstep(260,425,d)),0,0);
 }else{
   float lampRadius=.43+d*.0068;
   p.xz+=toRoad(word)*1.18;
   p+=(rightAxis.xyz*corner.x+upAxis.xyz*corner.y)*lampRadius;
   float strength=(type>=2?1.72:1.29)*fade*lerp(1,.61,smoothstep(700.,3600.,d));
   o.params=float4(30,strength,lerp(.34,.15,smoothstep(15.,250.,d)),0);
   o.facade=float4(lampTint(cell,type),0);
 }
 o.clip=projectObject(p);
 return o;
}

// Same slant range for the clear and volumetric paths. The CPU submits
// complete runway groups up to the end of this fade (fixture_range.h).
float runwayLightFade(float metres){
 return 1-smoothstep(22000.,32000.,metres);
}
// Evaluate the air column to each physical fixture. A runway sprite does
// not write depth, so the opaque surface behind it is not its optical path.
float lampDepth(float3 p,float d){
 float2 start=poolAnchor()+eyeOffset().xz*poolScale();
 float2 travel=(p.xz-eyeOffset().xz)*poolScale();
 float prior=geo.z+eyeOffset().y;
 float tau=0;
 [unroll]for(int j=0;j<6;j++){
    float f=(j+1)/6.;
    float h=geo.z+lerp(eyeOffset().y,p.y,f)+f*f*dot(p.xz,p.xz)/12742000.;
    tau+=airDensity(start+travel*((j+.5)/6.),prior,h);
    prior=h;
 }
 return tau*d/6.;
}
// Allard illuminance I exp(-tau)/r^2. Representative on-axis candela
// and adaptation thresholds, not measured photometry for a specific fitting.
void runwayOptics(float3 p,float kind,float type,float gain,inout float size,inout FieldV o){
 float d=max(1.,length(p-eyeOffset()));
 float tau=lampDepth(p,d);
 float day=smoothstep(-.10,.16,sun.y);
 bool approach=type>=3 && type<=5;
 float intensity=type==2?35.:type==7?5000.:approach?15000.:10000.;
 // A cluster of high-intensity approach lamps remains conspicuous below
 // the contrast threshold of an isolated runway edge light in daylight.
 float threshold=exp(lerp(log(8.e-7),log(approach?2.e-5:1.e-4),day));
 float signal=(intensity/max(1.,d*d))*exp(-tau)/threshold;
 // Allow the edge and center lights to operate in daylight low visibility.
 // Preserve directional blanking and the flash phase of the approach aids.
 float poor=smoothstep(.00032,.0013,tau/d);
 if(!approach)gain*=lerp(1-day,1,poor);
 float visible=smoothstep(.25,2.,signal)*gain;
 float excess=saturate(log2(1+signal)/13);
 float glow=lighting[airBase+1].w>0 && lighting[airBase+7].w>0?1-exp(-tau*.65):0;
 float pixel=max(.00001,(frustum.w-frustum.z)/lighting[airBase+11].z);
 float core=max(.74*pixel,.00092+.045/d);
 if(type==2)core*=.75;
 float spread=5+glow*5;
 size=core*d*spread;
 float peak=visible*lerp(.33,2.8,excess)*lerp(1.,1.8,day);
 o.params=float4(kind,peak,1/spread,glow);
 o.facade.w=1;
}
FieldV vsField(uint id:SV_VertexID,uint instance:SV_InstanceID){
 if(asuint(bodies[0].x)>=0xfffffffeu)return streetVertex(id,instance);
 uint first=asuint(bodies[0].x);
 float4 a,b,codes;
 [branch]if(first&0x80000000u){
   uint j=first+3*instance;
   a=roadRecord(j);b=roadRecord(j+1);codes=roadRecord(j+2);
 }else{
   instance+=first;
   int2 tex=int2(3*(instance%256),instance/256);
   a=fieldFixtures[tex];b=fieldFixtures[tex+int2(1,0)];codes=fieldFixtures[tex+int2(2,0)];
 }
 float3 origin=a.xyz;
 float2 fraction=float2(cellFraction&65535,cellFraction>>16)/1073741824.;
 bool roadside=a.w>=20;
 float3 fixturePos=id==0?a.xyz:id==1?b.xyz:codes.xyz;
 precise float2 delta=(a.xy-geo.xy)+(b.xy-fraction);
 if(!roadside && abs(delta.x)>180.)delta.x-=sign(delta.x)*360.;
 if(roadside){
   delta=(roadOrigin-geo.xy)+(fixturePos.xy/roadScale-fraction);
   a.z=fixturePos.z;
 }
 float lat=radians(geo.y+fraction.y);
 float2 da=radians(delta);
 float c=cos(lat+da.y),s=sin(lat);
 float q=sqrt(1-.00669438*s*s);
 float east=6378137/q+a.z,north=6335439.327/(q*q*q)+a.z;
 float3 p=float3(da.x*c*east,a.z-geo.z,da.y*north+.5*c*s*da.x*da.x*east);
 p.y-=.5*(p.x*p.x/east+p.z*p.z/north);
 float d=length(p);
 float2 uv=float2((id==1||id==2||id==4)?1:-1,(id==2||id==4||id==5)?1:-1);
 FieldV o;
 o.coverage=1;o.cityPos=0;o.facade=0; o.roofMeters=0;o.building=0;
 o.uv=uv;
 if(roadside){
   o.uv=id==0?float2(-1,-1):id==1?float2(1,codes.w>0?1:-1):float2(codes.w>0?-1:1,1);
   if(a.w==20){
     o.uv=fixturePos.xy;
     o.roofMeters.x=fixturePos.z; // Actual bridge deck elevation, not ground below.
     o.cityPos=p;
   }
   // Each triangle carries the same tile-local offsets in every invocation.
   float3 edge1=b.xyz-origin,edge2=codes.xyz-origin;
   float3 normal=normalize(cross(edge1,edge2));
   o.params=float4(a.w,abs(dot(normal,sun.xzy)),b.w,d);
   o.clip=projectObject(p);
 }else if(a.w>=17){
   // One oriented box or hipped roof per record. Collapse before tile culling.
   float fade=1-smoothstep(470.,770.,d);
   o.coverage=1-smoothstep(580.,770.,d);
   float span=max(.01,length(codes.xy));
   float2 axis=codes.xy/span,across=float2(-axis.y,axis.x);
   uint face=id/6,k=id%6;
   bool hip=a.w==17;
   float2 halfExtent=float2(span,codes.z)*.5;
   float2 st=float2((k==1||k==2||k==4)?1:-1,(k==2||k==4||k==5)?1:-1);
   float2 xy=st*halfExtent;
   float up=face==5?0:1;
   float3 normal=float3(0,1,0);
   if(face<4){
     bool end=face>=2;
     float signSide=(face&1)?1:-1;
     up=st.y*.5+.5;
     xy=end?float2(signSide,st.x):float2(st.x,signSide);
     xy*=halfExtent;
     float2 outward=signSide*(end?axis:across);
     if(hip && up>0)xy=float2((end?signSide:st.x)*max(0.,halfExtent.x-halfExtent.y),0);
     normal=normalize(float3(outward.x,hip?halfExtent.y/codes.w:0,outward.y));
   }
   p.xz+=b.zw+axis*xy.x+across*xy.y;
   p.y+=up*codes.w*fade;
   o.uv=xy;
   o.params=float4(a.w,dot(normal,sun.xyz),frac(a.x*538+a.y*997),d);
   o.clip=projectObject(p);
   if(d>=770 || (hip && face>=4))o.clip=float4(0,0,0,-1);
 }else if(a.w>=10){
   o.building=float2(codes.z,frac(a.x*538+a.y*997));
   // The position here is still the common roof centroid, before face offsets.
   // Shadow draws are close and use their own root constants.
   if(a.w>=13 && asuint(bodies[7].w)==0){
     float limit=bodies[0].y;
     float horizontal=length(p.xz);
     float band=lerp(590.,890.,o.building.y);
     o.coverage=(1-smoothstep(limit-band,limit,horizontal))*
                (1-smoothstep(8300.,10800.,geo.z))*(1-smoothstep(12300.,14450.,d));
   }
   float2 edge=codes.xy-b.zw;
   if(a.w==10||a.w==13||a.w==15){
     p.xz+=id==0?b.zw:id==1?codes.xy:codes.zw;
     o.uv=id==0?b.zw:id==1?codes.xy:codes.zw;
     o.roofMeters=o.uv;
     if(a.w==15){
       o.uv=a.xy+b.xy+degrees(o.uv/float2(east*c,north));
     }else if(a.w==13){
       // Project actual NAIP roof color, keeping the same sub-metre origin as terrain.
       float2 localLL=delta+degrees(o.uv/float2(east*c,north));
       o.uv=aerialOrigin+(localLL-float2(.253,-.555))/float2(.116,-.060);
     }
     o.params=float4(a.w,sun.y,frac(a.x*538+a.y*997),d);
   }else{
     o.roofMeters=p.xz;
     float width=length(edge);
     p.xz+=uv.x>0?codes.xy:b.zw;
     float vertical=uv.y>0?0:-(a.w==14||a.w==16?codes.z+4:38);
     p.y+=vertical;
     o.uv=float2((uv.x+1)*.5*width,-vertical);
     float2 normal=float2(edge.y,-edge.x)/max(.001,width);
     o.facade=float4(normal,codes.w,p.y-vertical);
     o.params=float4(a.w,dot(normal,sun.xz),width,d);
   }
   o.clip=projectObject(p);
   o.cityPos=p;
   if(o.coverage<=0 || d>14500)o.clip=float4(0,0,0,-1);
 }else if(a.w>=3 && a.w<=5){
   float along=dot(p.xz,b.zw);
   float lateral=dot(p.xz,float2(b.w,-b.z));
   bool papi=a.w==3;
   float angle=degrees(atan2(-p.y,max(1.,along)));
   float kind=papi?(angle>codes.x?1:4):codes.x;
   float power=runwayLightFade(d);
   if(a.w!=5 && (along<=0 || abs(lateral-(papi?codes.y:0))>along*.20 || angle>12))power=0;
   bool flash=!papi && codes.y>=0;
   if(flash)power*=1-smoothstep(.025,.075,abs(bodies[0].y-codes.y));
   float directed=power;
   float size=(papi?.36:.15)+d*(papi?.004:flash?.006:.0022);
   size*=papi?1.25:1.65;
   if(!papi && !flash){
      // A distant bar can fall entirely between pixels in a wide view.
      // Keep its core sampled against bright ground, without enlarging
      // nearby lights, the glideslope indicators or the night halo.
      float day=smoothstep(-.08,.2,sun.y);
      float farDay=day*smoothstep(5500.,14000.,d);
      float pixel=(frustum.w-frustum.z)/max(1.,lighting[airBase+11].z);
      float core=clamp(.85*pixel,.00075,.00135);
      size=lerp(size,max(size,core*d/.115),farDay);
      power*=lerp(1,.38,day)+.34*farDay;
   }
   o.params=float4(kind,power,papi?.155:flash?.14:.115,papi?.62:flash?1.35:.85);
   if(lighting[airBase+11].x>0 && directed>0)runwayOptics(p,kind,a.w,directed,size,o);
   p+=(uv.x*rightAxis.xyz+uv.y*upAxis.xyz)*size;
   o.clip=projectObject(p);
   if(o.params.y<=0)o.clip=float4(0,0,0,-1);
 }else if(a.w==0 || a.w==6){
   // A vertical, two-post runway holding sign. Face the arriving taxi.
   p.xz+=b.zw*uv.x*1.55;
   p.y+=.56+.56*uv.y;
   o.params=float4(a.w,codes.xy,d);
   o.clip=projectObject(p);
   if(d>420 || dot(p.xz,float2(-b.w,b.z))<=0)o.clip=float4(0,0,0,-1);
 }else{
   float kind=dot(p.xz,b.zw)>=0?codes.x:codes.y;
   float visibility=kind==5?1-smoothstep(2240.,2800.,d):runwayLightFade(d);
   float power=(1-smoothstep(-.10,.16,sun.y))*visibility;
   // Preserve separation as the far centreline lamps converge in projection.
   float distant=smoothstep(900.,3600.,d);
   if(kind!=5)power*=1-.54*distant;
   float size=.29+d*(kind==5?.006:.009-.002*distant);
   p.y+=kind==5?.28:.12;
   o.params=float4(kind,power,.112,kind==5?.78:1.12-.62*distant);
   if(lighting[airBase+11].x>0 && kind!=0 && visibility>0)runwayOptics(p,kind,a.w,visibility,size,o);
   p+=(uv.x*rightAxis.xyz+uv.y*upAxis.xyz)*size;
   o.clip=projectObject(p);
   if(kind==0 || o.params.y<=0)o.clip=float4(0,0,0,-1);
 }
 return o;
}
float signNumber(int code,float2 p){
 int side=code/100;
 float x=p.x+(side>0?.18:0);
 float digit=code%100>=10?glyph(code/10%10,float2((x+.195)*18,p.y*30),max(.001,fwidth(p)*float2(18,30))):0;
 digit=max(digit,glyph(code%10,float2((x-(code%100>=10?.195:0))*18,p.y*30),max(.001,fwidth(p)*float2(18,30))));
 if(side)digit=max(digit,glyph(9+side,float2((x-.585)*18,p.y*30),max(.001,fwidth(p)*float2(18,30))));
 return digit;
}
// Hardware PCF for the city. Offset by the projected texel footprint along
// the lit normal so that grazing glass cannot compare against its own wall.
float citySunSample(float3 q,float3 n,uint k){
 float extent=span(k),texel=2*extent/lighting[0].z;
 float3 receiver=q+texel*(1.35*n+float3(0,0,.42));
 float2 st=.5+receiver.xy*float2(.5,-.5)/extent;
 st.x=(st.x+k)/3.;
 return depthAtlas.SampleCmpLevelZero(shadowCompare,st,.5+receiver.z/2048.);
}
float citySun(float3 p,float3 normal){
 float d2=dot(p,p);
 [branch] if(lighting[0].y==0 || d2>=640*640)return 1;
 uint k=d2<144?0:(d2<6400?1:2);
 float3 q=lightSpace(p),n=lightSpace(normal);
 float fade=smoothstep(.85,.99,sqrt(d2)/span(k));
 float next=1;
 [branch] if(fade>0 && k<2)next=citySunSample(q,n,k+1);
 return lerp(citySunSample(q,n,k),next,fade);
}
float4 psField(FieldV i):SV_Target{
 float2 uv=i.uv;
 int kind=int(i.params.x);
 // Screen-door coverage preserves depth and avoids sorting overlapping walls.
 if(kind>=13 && kind<=19 && i.coverage<1)clip(i.coverage-thresholdAt(i.clip.xy));
 if(kind==30)return luminous(uv,i.params.z,i.facade.rgb,i.params.y,1.18);
 if(kind==31)return float4(float3(.006,.007,.008)*i.params.y,i.params.y);
 if(kind>=20){
   float daylight=smoothstep(-.10,.16,sun.y);
   float3 paint=float3(.32,.315,.30);
   if(kind==20){
     float2 ll=uv/roadScale;
     float3 n=float3(0,1,0);
     float2 conditions=surfaceConditions(roadOrigin+ll,i.roofMeters.x);
     float4 finish=pavementFinish(float3(.18,.176,.17)*wetDiffuse(conditions.y,wetAsphalt),conditions,1,0,0);
     paint=finish.rgb;
     float4 wet=wetFilm(conditions.y,finish.a,0,0,0,0);
     roadMaterial((roadOrigin-geo.xy)+ll,ddx(ll),ddy(ll),i.params.w,i.params.z,conditions,paint,n,conditions,wet);
     // Sample at the raised deck, not at the riverbed. Use the road normal
     // for shadow bias and reserve the subpixel wet film for reflection.
     float3 viewDir=normalize(eyeOffset()-i.cityPos);
     float3 filmNormal=wetPavementNormal(n,wet);
     float2 clouds=cloudTransmission(i.cityPos,wet.x>0,dot(reflect(-viewDir,filmNormal),sun.xyz));
     float direct=objectVisibility(i.cityPos,n)*ridgeVisibility(i.cityPos);
     // Match the adjoining terrain pavement, including its shaded fill.
     // A fixed concrete ambient term makes a rectangular slab in shade.
     float day=smoothstep(-.12,.16,sun.y);
     float3 beam=solarBeam(sun.y,i.roofMeters.x)*direct;
     float3 fill=earthFill(i.cityPos,n,sun.y,day)+artificial(i.cityPos,n);
     float3 deck=paint*(fill+beam*clouds.x*saturate(dot(n,sun.xyz)));
     deck+=wetPavementLight(i.cityPos,filmNormal,viewDir,wet,beam*clouds.y,day,clouds.y);
     return display(earthAir(deck,i.params.w,i.roofMeters.x,-viewDir,sun.y,day));
   }else if(kind==21)paint=float3(.20,.205,.21);
   else if(kind==22){
     float rib=cos(uv.y*6.283);
     paint=float3(.43,.46,.49)*(.88+.24*rib+.08*uv.y);
     if(abs(uv.x)>.92 && abs(uv.y)<.12)paint=.18;
   }else if(kind==23){
     paint*=.85+.1*uv.y;
     if(uv.y>.84)paint*=1.25;
   }else if(kind==24)paint*=.56;
   else if(kind==25){
     float edge=max(abs(uv.x),abs(uv.y));
     clip(1-length(max(abs(uv)-.90,0))*10);
     float ink=signNumber(int(i.params.z),float2(uv.x*.56,(uv.y+.34)*.63));
     // Two rows of 3x5 letters for SPEED and LIMIT.
     static const uint bits[10]={0x79cf,0x7be4,0x79e7,0x79e7,0x6b6e,0x4927,0x7497,0x5fed,0x7497,0x7492};
     float lx=(uv.x+.84)*5/1.68;
     int row=int(floor((.85-uv.y)*17));
     int col=int(frac(lx)*4);
     if(lx>=0&&lx<5&&row>=0&&row<11&&row!=5&&col<3){
       int key=int(lx)+(row>=6?5:0);
       if((bits[key]>>(14-(row%6)*3-col))&1)ink=1;
     }
     paint=lerp(.92,.012,max(ink,(edge>.91&&edge<.97)?1.:0.));
   }else{
     float2 t=uv*float2(1,1.28);
     float edge=abs(t.x)+abs(t.y);
     clip(1-edge);
     float x=t.x*i.params.z;
     bool arrow=abs(x+.16)<.071&&t.y<.17&&t.y>-.52;
     arrow=arrow||(abs(t.y-.16)<.07&&x>-.16&&x<.37)||(x>.12&&abs(t.y-.16)<.42-x);
     paint=(arrow||(edge>.88&&edge<.96))?.012:float3(.99,.57,.015);
   }
   float3 lit=paint*(.005+daylight*(.32+.73*i.params.y));
   return display(lerp(lit,float3(.52,.66,.82)*daylight,1-exp(-i.params.w*.0001)));
 }
 if(kind>=10){
   float daylight=smoothstep(-.10,.16,sun.y);
   float direct=saturate(i.params.y)*smoothstep(0,.12,sun.y);
   float3 paint=float3(.50,.52,.53);
   float3 emission=0;
   if(kind>=13){
     float shade=frac(i.params.z*.731);
     paint=kind==13?lerp(float3(.11,.095,.09),float3(.30,.31,.32),shade):lerp(float3(.34,.28,.23),float3(.61,.58,.54),shade);
     if(kind==13){
       float2 fade=smoothstep(.002,.10,min(uv,1-uv));
       float3 roof=provo.Sample(linearS,uv).rgb;
       paint=lerp(paint,clamp(roof,.045,.75),.86*fade.x*fade.y);
     }
     if(kind==15 && cityPack){
       paint=lerp(float3(.12,.11,.10),float3(.42,.23,.15),shade);
     }else if(kind==15){
       float3 page=islandPage(uv);
       float3 roof=islandPaint(page,0);
       paint=lerp(lerp(float3(.19,.15,.11),float3(.47,.48,.46),shade),clamp(roof,.05,.65),.65);
     }
     if(kind==16)paint=lerp(float3(.36,.30,.24),float3(.75,.73,.65),shade);
     if(kind>=17){
       if(kind==17){
         paint=cityRoof(uv,shade*.32,distance(float2(0,0),uv)+i.params.w,lerp(float3(.095,.093,.09),float3(.36,.20,.12),shade));
       }else if(kind==18){
         float fan=1-smoothstep(.48,.56,length(uv));
         paint=float3(.46,.47,.45)*(1-.67*fan);
       }else paint=float3(.66,.64,.57);
     }else if(kind==14||kind==16){
       cityFinish(uv,i.params.z,i.building.x,i.building.y,kind==16,i.params.w,daylight,i.facade.z,float3(i.roofMeters.x,i.facade.w-uv.y,i.roofMeters.y),i.facade.xy,paint,emission);
     }else{
       // Preserve aerial roof imagery. Add standing seams and panel joints only nearby.
       float2 m=i.roofMeters;
       paint=cityRoof(m,shade,i.params.w,paint);
       float fine=1-smoothstep(.08,.55,max(fwidth(m.x),fwidth(m.y)));
       float2 joint=frac(m*(shade<.4?float2(1.6,.16):float2(.23,.32)));
       paint*=1-fine*.21*step(.91,max(joint.x,joint.y));
     }
   }else if(kind==10){
     float seam=step(.95,frac(uv.x*.2))*step(fwidth(uv.x),.75);
     float2 module=abs(frac(uv/float2(27,16))-.5);
     float vents=step(module.x,.12)*step(module.y,.12);
     float grate=step(.5,frac(uv.y*1.8))*step(fwidth(uv.y),.28);
     paint*=.66-.09*seam-vents*(.16+.16*grate);
     paint*=.96+.04*frac(dot(floor(uv/float2(27,16)),float2(.34,.72)));
   }else{
     float2 fw=fwidth(uv);
     float detail=1-smoothstep(.25,1.6,max(fw.x,fw.y));
     float rib=step(.85,frac(uv.x*.55))*detail;
     paint*=.92-.17*rib;
     if(kind==11 && uv.y>1 && uv.y<10){
       float pane=step(.08,frac(uv.x/2.5))*step(.12,frac((uv.y-1)/4.5));
       paint=lerp(paint,float3(.07,.15,.21),lerp(.9,pane,detail));
       emission=float3(.66,.43,.21)*(.18+.45*frac(floor(uv.x/10)*.618))*
                (1-daylight)*lerp(.9,pane,detail);
     }
     if(kind==12 && i.params.z>18 && uv.y>2 && uv.x>1 && uv.x<i.params.z-1){
       paint*=.58-.16*step(.94,frac(uv.x/5))*detail;
     }
     if(kind==11 && uv.y>=10){
       float pier=step(.88,frac(uv.x/12))*detail;
       paint*=.76+.24*pier;
       if(uv.y<10.7)paint*=.4;
       if(uv.y>13 && uv.y<21 && frac(uv.x/24)<.42)
          paint=lerp(paint,float3(.09,.13,.16),detail);
     }
     if(uv.y<.6)paint*=float3(.28,.43,.59);
   }
   [branch] if(kind>=13 && kind<=16 && direct>0 && i.params.w<850){
     float3 normal=(kind==14||kind==16)?float3(i.facade.x,0,i.facade.y):float3(0,1,0);
     direct*=citySun(i.cityPos,normal);
   }
   float3 lit=paint*(.005+daylight*.25+.78*direct)+emission;
   return display(lerp(lit,float3(.52,.66,.82)*daylight,1-exp(-i.params.w*.000065)));
 }
 if(kind==0 || kind==6){
   if(uv.y<-.42){
     clip(.045-abs(abs(uv.x)-.65));
     return display(.034);
   }
   float2 p=float2(uv.x*1.55,(uv.y-.29)*.56);
   float border=max(abs(uv.x),abs(uv.y-.29)/.71);
   if(kind==6){
     // 4 x 6 stencil letters and digits. Six bits per character in the label.
     static const uint mask[37]={0,
       0x699f99,0xe9e99e,0x788887,0xe9999e,0xf8e88f,0xf8e888,0x789997,
       0x99f999,0xe4444e,0x111196,0x9aca99,0x88888f,0x9ff999,0x9ddb99,
       0x699996,0xe99e88,0x6999b7,0xe99ea9,0x78611e,0xe44444,0x999996,
       0x999966,0x999ff9,0x996699,0x996444,0xf1248f,
       0x699996,0x4c444e,0x69168f,0xe1611e,0x99f111,0xf8e11e,0x68e996,
       0xf12444,0x696996,0x699716};
     uint label=(uint)i.params.y;
     float direction=i.params.z;
     int count=label>=4096?3:label>=64?2:1;
     float x=(p.x+direction*.34)/.43+.5*count;
     int col=int(frac(x)*5),row=int(floor((.27-p.y)/.09));
     uint key=(label>>(6*clamp(int(x),0,2)))&63;
     bool ink=x>=0 && x<count && col<4 && row>=0 && row<6 &&
              ((mask[min(key,36u)]>>clamp(23-row*4-col,0,23))&1)!=0;
     float ax=p.x*direction-.96;
     ink=ink || (abs(p.y)<.043 && abs(ax)<.29) ||
         (ax>0 && abs(abs(p.y)+ax-.29)<.062);
     return display(ink || border>.94?.009:float3(.95,.65,.015));
   }
   float text=signNumber(int(i.params.y),p+float2(.70,0));
   text=max(text,signNumber(int(i.params.z),p-float2(.70,0)));
   text=max(text,step(abs(p.x),.094)*step(abs(p.y),.031));
   float3 paint=lerp(float3(.66,.012,.009),float3(.94,.94,.90),text);
   if(border>.95)paint=.014;
   return display(paint*(.72+.25*saturate(sun.y)));
 }
 float3 color=kind==1?float3(1,.94,.8):kind==2?float3(1,.55,.03):
              kind==3?float3(.03,1,.32):kind==4?float3(1,.028,.01):float3(.035,.24,1);
 if(i.facade.w>0){
    float q=dot(uv,uv);
    clip(1-q);
    float core=exp2(-1.32*q/(i.params.z*i.params.z));
    float halo=(.042+.105*i.params.w)*(1-q)*(1-q)/(1+24*q);
    return float4(color*i.params.y*(core+halo),0);
 }
 return luminous(uv,i.params.z,color,i.params.y,i.params.w);
}
