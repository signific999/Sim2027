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
struct Instance {float4 data; uint ground; float coverage;};
StructuredBuffer<Instance> objectsIn:register(t44);
Texture2D<float4> foliage:register(t45);
Texture2D<float4> evergreens:register(t46);
RWStructuredBuffer<Instance> objectsOut:register(u0);
RWByteAddressBuffer commands:register(u1);

uint mixBits(uint h){
 h^=h>>16; h*=0x7feb352du; h^=h>>15; h*=0x846ca68bu; return h^(h>>16);
}
float rand01(uint seed){return (mixBits(seed)>>8)/16777216.;}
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
 bool distant=id.z==3;
 uint layer=distant?0:id.z;
 float rate=bodies[0][layer];
 if(rate==0 || (layer==0 && geo.w>2500) || (layer==2 && geo.w>50))return;
 int side=(int)bodies[0].w;
 float2 stepSize=distant?float2(3,3):layer==0?float2(1,1):layer==1?float2(10,8):float2(.25,.25);
 int2 origin=int2(geo.xy*16384);
 int2 cell=int2(floor(origin/stepSize))+int2(id.xy)-side/2;
 // The outer grid keeps one permanent tree per 3x3 fine cells. Both
 // dispatches use precisely the same cell, seed, dimensions and elevation.
 bool persistent=false;
 if(layer==0){
    int2 block=distant?cell:int2(floor(cell/3.));
    uint pick=mixBits(asuint(block.x)*747796405u ^ asuint(block.y)*2891336453u)%9;
    int2 selected=block*3+int2(pick%3,pick/3);
    if(distant){cell=selected;stepSize=1;}
    persistent=all(cell==selected);
 }
 uint seed=mixBits(asuint(cell.x)*73856093u ^ asuint(cell.y)*19349663u ^ layer*83492791u);
 float chance=rand01(seed);
 if(chance>=rate)return;
 float2 jitter=float2(rand01(seed+1),rand01(seed+2))-.5;
 float2 fraction=float2(cellFraction&65535,cellFraction>>16)/65536.;
 // Subtract the camera anchor exactly in quarter cells, before any
 // floating-point jitter. Keep the two paths separate under fast math.
 int2 quarterCell=cell*int2(stepSize*4);
 precise float2 subCell=stepSize*(.5+jitter*(layer==1?.30:.92));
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
 bool mapped=islandRoads&&all(packUV>=0)&&all(packUV<roadExtent);
 if(mapped){
   if(layer==1&&(bigIslandRoads?(all(ll>float2(-156.055,19.53))&&all(ll<float2(-154.96,20.04))):roadOrigin.x< -159 || roadOrigin.x> -158 || (all(ll>float2(-157.974,21.246))&&all(ll<float2(-157.71,21.45)))))return;
   uint2 cellId=uint2(packUV*16384);
   if(mauiRoofs[uint2(cellId.x>>3,cellId.y)]&(128u>>(cellId.x&7)))return;
 }
 if((local||mapped) && roadClearance(ll,layer==1?4:2))return;
 float3 page=islandPage(ll);
 bool hawaii=page.z>0;
 if(all(abs(ll-float2(-111.722,40.22))<float2(.018,.018))&&airportSite(ll)>0)return;
 if(layer==1 && ll.x> -111.91 && ll.x< -111.87 && ll.y>40.74 && ll.y<40.785)return;
 if(hawaii){
    // The runway and apron bounds can extend past the aerial inset.
    if(airportSite(ll)>0)return;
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
 if(h<4 || h>3350 || (local && h<1285))return;
 float2 lakeDelta=ll-patch.xy;
 lakeDelta.x-=360*round(lakeDelta.x/360);
 if(waterColumn(ll,uv,lakeDelta*float2(240,-240)/2048+.5,h).y>0)return;
 precise float2 roadUV=(geo.xy-roadOrigin)+delta+fraction/16384.;
 if((local||mapped) && roadPage(roadUV))h=roadGround(roadUV,h);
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
    height=lerp(6.,kind==0?22.:14.,rand01(seed+4));
    // One upright textured billboard at every distance, including the seat.
    group=distant?1:0;
 }else{
    bool understory=local && h>1550 && h<3100 && green>red*1.18 && green>blue*1.35;
    if(!understory && (red<green*1.12 || red<blue*1.55 || green<.035 || red>.91 || (valley && h<1500)))return;
    if(chance>rate*.43)return;
    coverage=(1-smoothstep(34,reach,d))*(1-smoothstep(10,50,geo.w));
    if(coverage<.01)return;
    kind=variation<.16?3:2;
    height=kind==2?.16+rand01(seed+5)*.40:.09+rand01(seed+5)*.33;
    if(understory)height*=.67;
    group=kind==3?8:3;
    if(kind==2 && d<24){
       group=7;nextGroup=3;transition=smoothstep(10,24,d);
    }
 }
 if(layer!=1 && (local||mapped) && !visualStreetClear(roadUV,2.))return;
 // Integer-packed payload kept below 2^24, so all bits survive float transport.
 Instance item;
 item.data=float4(p,float(kind*2097152u+((uint)(height*50)<<8)+(seed&255)));
 // Keep the same terrain reference for every LOD. Approximate the local
 // slope so shaded hillsides do not acquire sunlit crowns in the distance.
 float3 ground=color;
 if(local && layer!=1){
    float east=saltDEM.SampleLevel(linearS,l+float2(1./12288,0),0)*4095.875-h;
    float south=saltDEM.SampleLevel(linearS,l+float2(0,1./10240),0)*4095.875-h;
    float ndl=saturate(dot(sun.xyz,normalize(float3(-east/8.6,1,south/10.3))));
    ground*=.012+smoothstep(-.12,.16,sun.y)*(.18+.8*ndl);
 }else ground*=.012+.7*smoothstep(-.12,.16,sun.y);
 uint3 rgb=uint3(255*sqrt(saturate(ground))+.5);
 item.ground=rgb.x|(rgb.y<<8)|(rgb.z<<16);
 item.coverage=coverage;
 if(sun.y>0 && d<(layer==1?580:layer==0?210:55)){
    if(layer==0)item.coverage*=1-smoothstep(165,210,d);
    if(layer==2)item.coverage*=1-smoothstep(35,55,d);
    emitObject(4+layer,item);
    item.coverage=coverage;
 }
 // One entry per near-grid cell, independent of the main camera frustum.
 if(bodies[1].x>0 && !distant && layer<2 && d<(layer==0?650:2300))emitObject(9+layer,item);
 float3 v=p+float3(0,height*.5,0);
 float z=dot(v,forwardAxis.xyz);
 float margin=height+4+(layer==1?36:0);
 float2 xy=float2(dot(v,rightAxis.xyz),dot(v,upAxis.xyz));
 // Guard band covers the second eye; depth testing handles terrain occlusion.
 if(z+margin>0 && all(abs(xy)<max(abs(frustum.xz),abs(frustum.yw))*max(z,0)+margin*2+abs(z)*.12))
 {
    if(transition>0){
       // Pack the shared transition once. Keep altitude fade independent.
       item.ground|=max(1u,uint(round(transition*127)))<<24;
       emitObject(nextGroup,item);
       item.ground|=0x80000000;
    }
    emitObject(group,item);
 }
}

struct ClutterV{
 float4 clip:SV_Position;
 float3 pos:POSITION;
 float2 uv:TEXCOORD;
 nointerpolation float3 normal:NORMAL;
 nointerpolation uint kind:TYPE;
 nointerpolation float seed:SEED;
 nointerpolation float4 groundFade:TEXCOORD1;
 nointerpolation uint handoff:TEXCOORD2;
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
 o.kind=kind;o.seed=seed;
 float3 ground=float3(object.ground&255,(object.ground>>8)&255,(object.ground>>16)&255)/255.;
 o.groundFade=float4(ground*ground,object.coverage);
 o.handoff=object.ground>>24;
 o.uv=float2(u,-v)*.5+.5;
 if(kind==4){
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
 }else if(group==7){
    float a=face*2.399963+seed*6.28;
    float3 dir=float3(cos(a),0,sin(a));
    float t=face/10.;
    float3 side=float3(dir.z,0,-dir.x);
    p+=height*(dir*(v>0?(.18+.78*t):.05)+float3(0,v>0?1-.42*t:-.09,0)+side*u*.42);
    o.normal=dir;
 }else{
    float angle=seed*6.283185+face*1.047198;
    float3 side=float3(cos(angle),0,sin(angle));
    if(group<=1 || group==9){
       float2 away=group==9?data.xz-eyeOffset().xz:data.xz;
       side=dot(away,away)>1e-8?normalize(float3(away.y,0,-away.x)):float3(1,0,0);
    }
    float width=height*(kind==0?.215:kind==1?.41:.92);
    if(kind==0)width=height*(.245+.044*frac(seed*17));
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
float4 leafSample(ClutterV i){
 if(i.kind==0){
    uint variant=(uint)round(i.seed*255)%6;
    float2 tile=float2(variant%3,variant/3);
    float2 uv=clamp(i.uv,.003,.997);
    return evergreens.SampleBias(linearS,(tile+uv)/float2(3,2),-.4);
 }

 return foliage.Sample(linearS,float2((i.kind+i.uv.x)*.25,i.uv.y));
}
float thresholdAt(float2 pixel){
 return frac(52.982*frac(dot(floor(pixel),float2(.06711056,.00583715))));
}
void psClutterShadow(ClutterV i){
 if(i.kind<3)clip(leafSample(i).a-.35);
 clip(i.groundFade.w-thresholdAt(i.clip.xy));
}
void maskClutter(ClutterV i){
 // Use complementary masks only during LOD changes. Range and altitude
 // fades blend continuously, including during a handoff.
 if(i.handoff!=0){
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
 if(i.kind==3)color=lerp(float3(.13,.11,.09),float3(.34,.26,.19),i.seed);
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
 }else{
   float4 leaf=leafSample(i);
   clip(leaf.a-foliageCutoff);
   alpha*=smoothstep(.04,.34,leaf.a);
   color=leaf.rgb*(.70+.44*i.seed);
   if(i.kind==1)color*=float3(.68,.68,.75);
   if(i.kind==2)color*=float3(.67,.70,.56);
   if(i.kind==2 && geo.z+i.pos.y>1550)color*=float3(.42,.67,.36);
   n=normalize(float3(i.normal.x*(i.uv.x-.5),.65,i.normal.z*(i.uv.x-.5)));
 }
 float3 lit=illuminate(i.pos,n,color)+glow;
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
