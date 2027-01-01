// Earth cloud shell. The same planet-fixed density drives each eye and the Sun projection.
struct SkyV {float4 clip:SV_Position;float3 dir:DIR;};
Texture2D<float> sceneDepth:register(t47);
Texture2D<float2> cloudNoiseMap:register(t77);
Texture2D<float4> cloudImage:register(t78);
static const uint cloudIndex=237+3*4096+33+24;
float cloudNoise(float3 p){
 float3 a=floor(p), f=frac(p);
 f=f*f*(3-2*f);
 float2 v=cloudNoiseMap.SampleLevel(repeatWater,(a.xy+float2(37,17)*a.z+f.xy+.5)/256,0);
 return lerp(v.x,v.y,f.z);
}
float3 cloudFixed(float3 p){
 float2 s,c;
 sincos(radians(geo.xy),s,c);
 float r=c.y*p.y-s.y*p.z;
 return float3(c.x*r-s.x*p.x,s.x*r+c.x*p.x,s.y*p.y+c.y*p.z);
}
float3 cloudOrigin(){
 float2 wind=lighting[cloudIndex+1].xy;
 return cloudFixed(float3(-wind.x,6371000+geo.z,-wind.y));
}
// Group cells into broad banks in the same advected coordinates as the lobes.
float cloudRelief(float3 q){
 return .23*(cloudNoise(q/31000)-.5)+.13*(cloudNoise(q/11200)-.5)+.21*(cloudNoise(q/94000)-.5);
}
float cloudBank(float3 q,float cover){
 return cloudRelief(q)*saturate(4*cover*(1-cover));
}
float cloudCells(float3 q,float cover,float bank,out float meanField){
 meanField=bank+.5-.77+.56*cover+.22*smoothstep(.90,1,cover);
 return bank+.54*cloudNoise(q/3600)+.30*cloudNoise(q/1320)+.16*cloudNoise(q/510)-.77+.56*cover+.22*smoothstep(.90,1,cover);
}
float cloudShape(float3 q,float cover,out float meanField){
 return cloudCells(q,cover,cloudBank(q,cover),meanField);
}
float cloudShape(float3 q,float cover){
 float unused;
 // At full cover the bank weight is zero on every Sun probe.
 float bank=0;
 [branch]if(cover<1)bank=cloudBank(q,cover);
 return cloudCells(q,cover,bank,unused);
}
float fieldCoverage(float3 p);
float3 regionalProperties(float3 p);
// x is the usual horizon-faded shadow. Water needs y, the direct beam
// through the same column, even when terrain shadows fade at sunset.
float2 cloudTransmission(float3 p,bool water,float sunAlignment=0){
 float4 layer=lighting[cloudIndex];
 // Intersect the solar ray with the spherical deck, including distant ground.
 float3 origin=p+float3(0,6371000+geo.z,0);
 float r=length(origin), height=r-6371000;
 float b=dot(origin,sun.xyz), solar=b/r, range=length(p);
 [branch] if(layer.w<1 || solar<=-.005 || (!water && (layer.w<2 || solar<=.005)) ||
             height>=max(layer.y,5000.) || range>=420000)return 1;
 // Use the tangent ray while the last sliver of the disc is setting.
 b=max(0.,b);
 float3 fixedOrigin=cloudOrigin()+cloudFixed(p);
 float3 light=cloudFixed(sun.xyz);
 float3 local=regionalProperties(cloudFixed(origin+sun.xyz*(max(0.,lerp(layer.x,layer.y,.42)-height)/max(.025,solar))));
 layer.xy=lerp(layer.xy,float2(3000,5000),local.z);
 float column=0,waterColumn=0;
 [unroll]for(int j=0;j<3;j++){
    // Low uses only the middle of the deck for water.
    if(layer.w<2 && j!=1)continue;
    float h=.16+.26*j;
    float dh=max(0.,lerp(layer.x,layer.y,h)-height);
    float k=dh*(2*r+dh);
    float t=k/max(1.,sqrt(b*b+k)+b);
    float3 q=fixedOrigin+light*t;
    float cover=local.x;
    float meanField;
    float field=cloudShape(q,cover,meanField)-.22*h*h;
    column+=smoothstep(-.028,.12,field)*smoothstep(0,.08,cover);
    // At grazing incidence each probe stands for kilometres of cloud.
    // Keep the bank and average out unresolved lobes along that segment.
    float spacing=.26*(layer.y-layer.x)/max(.01,solar+t/6371000.);
    float filter=smoothstep(1200.,14000.,spacing);
    float averaged=lerp(field,meanField-.22*h*h,filter);
    waterColumn+=smoothstep(-.028-.06*filter,.12,averaged)*smoothstep(0,.08,cover);
 }
 float weight=(1-smoothstep(layer.x,layer.y,height))*(1-smoothstep(180000,420000,range));
 float depth=2.3*column*local.y;
 float shadow=layer.w<2?1:1-(1-exp2(-depth))*smoothstep(.005,.085,solar)*weight;
 // At sunset a gap between probes can hide an entire bank. Resolve it
 // only in the glitter path, fading the extra samples in before the peak.
 float refine=smoothstep(.945,.98,sunAlignment)*(1-smoothstep(.07,.18,solar))*
              (1-smoothstep(.75,.95,local.x));
 [branch]if(water && layer.w>=2 && refine>0 && local.x>0){
    // One distant pixel can span kilometres of water at the horizon.
    // Fade unresolved detail there, retaining the broad bank shadow.
    float distant=smoothstep(4000.,32000.,range);
    float resolved=lerp(column,waterColumn,distant);
    [loop]for(int j=0;j<6;j++){
       // Two more probes around each of the three existing heights.
       float h=.16+.26*(j/2)+((j&1)?.086667:-.086667);
       float dh=max(0.,lerp(layer.x,layer.y,h)-height);
       float k=dh*(2*r+dh);
       float t=k/max(1.,sqrt(b*b+k)+b);
       float meanField;
       float field=cloudShape(fixedOrigin+light*t,local.x,meanField);
       field=lerp(field,meanField,distant)-.22*h*h;
       resolved+=smoothstep(-.028-.06*distant,.12,field)*smoothstep(0,.08,local.x);
    }
    waterColumn=lerp(waterColumn,max(waterColumn,resolved*.5),refine);
 }
 // A grazing ray traverses a longer section of cloud. Bound the increase
 // so a single sparse sample cannot turn a wispy edge into a hard shadow.
 float slant=2-smoothstep(0,.15,solar);
 float beam=exp2(-2.3*waterColumn*local.y*slant*(layer.w<2?3:1));
 return float2(shadow,lerp(1,beam,weight));
}
float cloudShadow(float3 p){return cloudTransmission(p,false).x;}
// Nearest connected segment between the inner and outer spherical surfaces.
float2 cloudRange(float3 ray,float2 heights){
 float h=geo.z+upAxis.w, r=6371000+h, b=r*ray.y;
 float2 k=(heights-h)*(6371000+r+heights);
 float2 d=b*b+k;
 if(d.y<=0)return 0;
 float2 root=sqrt(max(0,d));
 float start=max(0,-b-root.y), end=-b+root.y;
 if(h<heights.x){
    // The positive inner-shell exit is behind the planet if the ray
    // intersects sea level first. Reject it before combining layers:
    // the depth resolve cannot separate far-side and near-side radiance.
    // Keep downward rays that pass above the limb. Factor r^2-R^2 to
    // preserve precision close to sea level.
    if(b<0 && b*b>=max(0.,h)*(r+6371000.))return 0;
    start=-b+root.x;
 }
 else if(d.x>0 && b<0)end=-b-root.x;
 return float2(start,max(0,end-start));
}
float4 cloudAir(float4 source,float3 ray,float distanceM);
float4 backgroundAir(float2 pixel);
#include "weather.hlsli"
// Cheap single-height approximation for reflected rays, without another march.
float3 cloudReflection(float3 ray,float3 skyColor){
 float4 layer=lighting[cloudIndex];
 [branch]if(layer.w<2)return skyColor;
 float2 path=cloudRange(ray,layer.xy);
 if(path.y<=0)return skyColor;
 float3 q=cloudOrigin()+cloudFixed(ray*(path.x+.38*path.y));
 float cover=fieldCoverage(q);
 if(cover<=0)return skyColor;
 float opacity=smoothstep(-.07,.09,cloudShape(q,cover));
 float3 tint=float3(.49,.56,.65)*(.012+.988*smoothstep(-.105,.15,sun.y));
 return lerp(skyColor,tint,opacity*.84);
}
// Approximate the reflected cloud lobe with one filtered density sample.
// Intersect a representative height from the water, even above the deck.
float3 waterCloudReflection(float3 pointOnWater,float3 ray,float3 up,
                            float3 background,float state,float blur){
 float4 layer=lighting[cloudIndex];
 [branch]if(layer.w<2)return background;
 float3 origin=float3(0,6371000+geo.z,0)+pointOnWater;
 float height=lerp(layer.x,layer.y,.38);
 float dh=height-(length(origin)-6371000.);
 if(dh<=0)return background;
 float b=max(0.,dot(origin,ray));
 float k=dh*(12742000.+2*height-dh);
 float t=k/(sqrt(b*b+k)+b);
 float3 offset=pointOnWater+t*ray;
 float cover=fieldCoverage(cloudFixed(float3(0,6371000+geo.z,0)+offset));
 if(cover<=0)return background;
 float3 q=cloudOrigin()+cloudFixed(offset);
 // Project angular spread onto the deck. Replace unresolved octaves
 // with their mean rather than switching between clear and cloudy texels.
 float spread=(.006+.014*state+.018*blur)*t/max(.06,dot(up,ray)+t/6371000.);
 float3 keep=1-smoothstep(float3(900,330,128),float3(5400,1980,765),spread);
 float3 noise=float3(cloudNoise(q/3600),cloudNoise(q/1320),cloudNoise(q/510));
 float field=cloudBank(q,cover)+dot(float3(.54,.30,.16),lerp(.5,noise,keep))-.77+.56*cover+.22*smoothstep(.90,1,cover);
 float opacity=smoothstep(-.14,.16,field);
 float3 tint=float3(.49,.56,.65)*(.012+.988*smoothstep(-.105,.15,sun.y));
 return lerp(background,tint,opacity*lerp(.72,.44,blur));
}
// Anchor the sparse samples to the local east/up/north frame. Face columns
// encode the major axis, rows its sign. The two other axes cycle in order.
float3 cloudGridRay(float2 pixel,float side){
 float2 tile=floor(pixel/side);
 float2 uv=(pixel-tile*side-.5)/(side-1);
 float3 p=float3(1-2*tile.y,tan((uv-.5)*(pi*.5)));
 return normalize(tile.x==0?p:tile.x==1?p.zxy:p.yzx);
}
float2 cloudGridUV(float3 ray,float side){
 float3 a=abs(ray);
 float axis=a.x>=max(a.y,a.z)?0:a.y>=a.z?1:2;
 float3 p=axis==0?ray:axis==1?ray.yzx:ray.zxy;
 float2 uv=saturate(.5+atan(p.yz/abs(p.x))*(2/pi));
 float2 tile=float2(axis,p.x<0?1:0);
 return (tile+(.5+uv*(side-1))/side)/float2(3,2);
}
// Clip the eye ray to the active vehicle's sun projection, in metres.
// Keep the calculation camera-relative so both eyes retain sub-metre precision.
float2 vehicleShadowSpan(float3 origin,float3 dir,float casterRadius){
 float3 inv=lerp(-1.,1.,step(0.,dir))/max(abs(dir),1e-7);
 float3 a=(float3(-casterRadius-3,-casterRadius-3,-640)-origin)*inv;
 float3 b=(float3(casterRadius+3,casterRadius+3,casterRadius)-origin)*inv;
 float3 lo=min(a,b),hi=max(a,b);
 return float2(max(0,max(lo.x,max(lo.y,lo.z))),min(hi.x,min(hi.y,hi.z)));
}
// Integrate the narrow silhouette across the occupied march cell. Fixed
// solar disc offsets in light space avoid independent noise in the two eyes.
float vehicleCloudOcclusion(float3 origin,float3 dir,float2 segment,float width,float casterRadius,int taps){
 static const float2 disk[8]={
   float2(.29,.12),float2(-.79,.33),float2(.33,-.79),float2(-.12,-.29),
   float2(.12,.29),float2(-.33,.79),float2(.79,-.33),float2(-.29,-.12)};
 float lengthM=segment.y-segment.x;
 float blocked=0;
 [unroll]for(int k=0;k<taps;k++){
    float3 p=origin+dir*(segment.x+lengthM*((k+.5)/taps));
    float behind=max(0.,-p.z);
    // Keep opposite pairs on Balanced so the smaller kernel stays centred.
    int index=taps==4 && k>=2?k+4:k;
    float2 xy=(p.xy+disk[index]*(.04+.00465*behind))/casterRadius;
    float depth=max(0.,.5+.5*p.z/casterRadius+.65/lighting[0].w);
    float vis=vehicleDepth.SampleCmpLevelZero(shadowCompare,.5+xy*float2(.5,-.5),depth);
    blocked+=all(abs(xy)<1)?(1-vis)*(1-smoothstep(100.,640.,behind)):0;
 }
 return .75*blocked*(lengthM/(taps*width));
}
float4 psCloud(SkyV i):SV_Target{
 float4 layer=lighting[cloudIndex];
 float side=lighting[cloudIndex+1].w;
 float3 ray=normalize(i.dir);
 if(side>0){
    ray=cloudGridRay(i.clip.xy,side);
    // Reject invisible directions before marching. Expand all four normalized
    // plane distances by more than one cell diagonal to retain filter taps.
    float z=dot(ray,forwardAxis.xyz);
    float2 xy=float2(dot(ray,rightAxis.xyz),dot(ray,upAxis.xyz));
    float4 edge=(xy.xxyy-z*frustum)*float4(1,-1,1,-1);
    [branch]if(z<=0 || any(edge < (-2.4/(side-1))*sqrt(1+frustum*frustum)))return 0;
 }
 layer.xy=marchBounds();
 // Project the fixed angular grid back into this eye's reverse-Z buffer.
 // Clip each layer before compositing, so empty air never absorbs light.
 float forward=dot(ray,forwardAxis.xyz);
 float2 tangent=float2(dot(ray,rightAxis.xyz),dot(ray,upAxis.xyz))/forward;
 float2 screen=saturate((tangent-frustum.xz)/(frustum.yw-frustum.xz));
 screen.y=1-screen.y;
 uint dw,dh;
 sceneDepth.GetDimensions(dw,dh);
 uint2 pixel=min(uint2(screen*float2(dw,dh)),uint2(dw-1,dh-1));
 float limit=.08/max(1e-12,forward*sceneDepth.Load(int3(pixel,0)));
 float2 spanCloud=cloudRange(ray,layer.xy);
 // A grazing ray can leave the deck and re-enter it beyond the tangent.
 // Keep the same world grid across the empty gap, unless Earth blocks it.
 float altitude=geo.z+upAxis.w, eyeRadius=6371000+altitude;
 float b=eyeRadius*ray.y;
 if(altitude>=layer.x && b<0 && b*b<altitude*(eyeRadius+6371000.) &&
    b*b>(altitude-layer.x)*(eyeRadius+6371000.+layer.x)){
    float outer=b*b+(layer.y-altitude)*(eyeRadius+6371000.+layer.y);
    if(outer>0)spanCloud.y=-b+sqrt(outer)-spanCloud.x;
 }
 float distant=lighting[cloudIndex+4].w*smoothstep(350000.,950000.,geo.z);
 bool earthLight=orbitMode()==1 && patch.z==1;
 float orbital=orbitWeight();
 float mip=clamp(log2(max(1.,spanCloud.x/max(side,256.)/6000.)),0.,6.);
 bool extra=lighting[cloudIndex+2].w>0 && lighting[cloudIndex+3].w>0;
 if(spanCloud.y<=0 && !extra)return 0;
 float3 dir=cloudFixed(ray), lightDir=cloudFixed(sun.xyz);
 float3 origin=cloudOrigin()+cloudFixed(eyeOffset());
 float3 center=float3(0,6371000+geo.z,0)+eyeOffset();
 float thickness=layer.y-layer.x;
 float mu=saturate(dot(ray,sun.xyz));
 float phase=.18*pow(mu,8)+1.2*pow(mu,64);
 float remain=1, distanceMoment=0, heightMoment=0;
 float3 rgb=0;
 // March along planes in the same Earth-fixed, wind-advected frame as
 // the density. The eye determines the visible interval, not the sample phase.
 float3 ad=abs(dir);
 float3 axis=ad.x>=max(ad.y,ad.z)?float3(1,0,0):ad.y>=ad.z?float3(0,1,0):float3(0,0,1);
 float slope=dot(axis,dir);
 float planeOrigin=dot(axis,origin)*sign(slope);
 float invSlope=rcp(abs(slope));
 // Resolve the thinner layer even when the bounding shell is much taller.
 float spacingDepth=lighting[cloudIndex+2].w==1?
    min(2000.,lighting[cloudIndex].y-lighting[cloudIndex].x):thickness;
 float pitch=(layer.w==1?96.:layer.w==2?56.:36.)*clamp(spacingDepth/2000.,.125,1.5);
 float end=distant>=1?0:min(limit,spanCloud.x+spanCloud.y);
 float shift=spanCloud.x*smoothstep(10000,45000,geo.z-layer.y);
 // Each coarser grid is a subset of the fine grid. Transfer optical
 // weight from odd planes to even planes before skipping the odd ones.
 // Skip empty space above the deck. Coarsen in powers of two while
 // keeping the same sampling planes and several samples through each cell.
 float scale=pitch*90;
 shift-=min(shift,scale*3.5)*smoothstep(20000.,95000.,geo.z);
 float lod=exp2(floor(log2(max(1.,(spanCloud.x-shift)/scale))));
 float interval=pitch*lod;
 // The nearest plane can be just behind an eye inside cloud. Integrate
 // only its forward half-cell so a plane crossing cannot pop in or out.
 float plane=ceil((planeOrigin+spanCloud.x*abs(slope))/interval-(spanCloud.x==0?.5:0.));
 float nextT=(plane*interval-planeOrigin)*invSlope;
 float opacity=lighting[cloudIndex+1].z;
 float cover=layer.z, localOpacity=opacity;
 float updateAt=-1;
 float3 current=0,following=0;
 float3 earthOrigin=cloudFixed(center);
 float regionStep=clamp(lighting[cloudIndex+3].y*.08,200.,2000.);
 bool variable=lighting[cloudIndex+2].w!=0;
 float3 shadowOrigin=0,shadowDir=0;
 float2 shadowSpan=float2(1,-1);
 float4 caster=lighting[1];
 [branch]if(layer.w>=2 && patch.z==1 && lighting[0].w>0 && sun.y>0 && end>0){
    shadowOrigin=lightSpace(eyeOffset()-caster.xyz);
    shadowDir=lightSpace(ray);
    shadowSpan=vehicleShadowSpan(shadowOrigin,shadowDir,caster.w);
 }
 [loop]for(int j=0;j<864 && nextT<end;j++){
    float t=max(0.,nextT);
    float band=(t-shift)/(scale*lod);
    float fade=smoothstep(1.,2.,band);
    bool odd=frac(plane*.5)>.25;
    float stepSize=interval*invSlope*(odd?1-fade:1+fade);
    stepSize*=saturate(.5+nextT*abs(slope)/interval);
    float footprint=interval*invSlope*(1+fade);
    if(band>=2 && !odd){
        interval*=2;
        lod*=2;
        plane*=.5;
    }
    plane+=1;
    nextT+=interval*invSlope;
    if(stepSize<=0)continue;
    float3 q=origin+t*dir;
    float3 pos=center+t*ray;
    float2 bounds=layer.xy;
    // Interpolate the coarse regional controls. Holding one value
    // for a whole block creates visible steps during a long approach.
    [branch]if(variable){
        if(t>=updateAt){
            if(updateAt<0 || t>=updateAt+regionStep){
                updateAt=t;
                current=regionalProperties(earthOrigin+dir*t);
            }else current=following;
            updateAt+=regionStep;
            following=regionalProperties(earthOrigin+dir*updateAt);
        }
        float3 local=lerp(following,current,saturate((updateAt-t)/regionStep));
        cover=local.x;
        localOpacity=local.y;
        bounds=lerp(lighting[cloudIndex].xy,float2(3000,5000),local.z);
    }
    if(cover<=0)continue;
    thickness=bounds.y-bounds.x;
    float sampleAltitude=length(pos)-6371000;
    float h=(sampleAltitude-bounds.x)/thickness;
    if(h<=0 || h>=1)continue;
    // Filter against the continuous spacing, including the fade between grids.
    float meanField,relief=cloudRelief(q);
    float field=cloudCells(q,cover,relief*saturate(4*cover*(1-cover)),meanField);
    // Sculpt only the upper fade. Reuse the cells before the overcast
    // floor and the regional noise before full coverage suppresses it.
    float hollow=saturate(.42-1.45*(field-meanField)-relief);
    float crownH=h+.21*smoothstep(.78,1.,cover)*hollow;
    float ceiling=smoothstep(.95,1.,cover);
    field=max(field,lerp(-1.,.34,ceiling));
    // The highest possible base (.085) finishes fading by h = .225.
    float shape=field-.22*h*h;
    [branch]if(h<.225){
        float base=.085*cloudNoise(q/2300);
        shape-=.26*(1-smoothstep(base,base+.14,h));
    }
    bool fine=t<52000 && footprint<600;
    [branch]if(shape<(fine?-.082:0) || crownH>=1)continue;
    // Skip noise lookups once the corresponding detail has faded out.
    [branch]if(fine){
        float detail=(cloudNoise(q/205)-.5)*(1-smoothstep(210,600,footprint));
        if(layer.w>=2 && footprint<240)detail+=.48*(cloudNoise(q/82)-.5)*(1-smoothstep(85,240,footprint));
        if(layer.w>=3 && footprint<85)detail+=.22*(cloudNoise(q/33)-.5)*(1-smoothstep(25,85,footprint));
        shape+=.125*detail*(1-smoothstep(12000,52000,t));
    }
    float density=saturate(shape*6)*smoothstep(0,.07,h)*(1-smoothstep(.79,1,crownH));
    if(density<=0)continue;
    float solar=dot(normalize(pos),sun.xyz);
    float day=smoothstep(-.105,.12,solar);
    float3 sunlight=lerp(float3(1,.37,.13),float3(1,.96,.88),smoothstep(.015,.35,solar));
    // Use the sample's horizon, so a crown can catch light after its base
    // enters shadow. Skip all shadow probes when neither beam contributes.
    float dip=sqrt(2*max(0,sampleAltitude)/6371000.);
    float direct=smoothstep(-.035,.12,solar);
    float beam=earthLight && orbital<1 ? smoothstep(0,.029,solar+dip) : 0;
    float transmission=0;
    [branch]if(direct>0 || beam>0){
        // Stop Sun probes at the layer top. Otherwise tall lobes darken their own rims.
        float rise=max(.001,solar)/thickness;
        float shade=max(0,cloudShape(q+lightDir*260,cover)-.22*h*h)*(1-smoothstep(.8,1,h+260*rise));
        if(layer.w>=2 && h+730*rise<1)shade+=.74*max(0,cloudShape(q+lightDir*730,cover)-.22*h*h);
        if(layer.w==3 && h+120*rise<1)shade+=.38*max(0,cloudShape(q+lightDir*120,cover)-.22*h*h);
        transmission=exp2(-localOpacity*(shade*7.4+density*.85)*(1-smoothstep(.42,1,h)));
        float2 cell=float2(max(0.,t-.5*stepSize),min(end,t+.5*stepSize));
        float2 overlap=float2(max(cell.x,shadowSpan.x),min(cell.y,shadowSpan.y));
        [branch]if(overlap.y>overlap.x){
           [branch]if(layer.w>=3)
              transmission*=1-vehicleCloudOcclusion(shadowOrigin,shadowDir,overlap,cell.y-cell.x,caster.w,8);
           else
              transmission*=1-vehicleCloudOcclusion(shadowOrigin,shadowDir,overlap,cell.y-cell.x,caster.w,4);
        }
    }
    float3 ambient=lerp(float3(.18,.235,.315),float3(.49,.54,.62),h)*(.014+.986*day);
    float3 lit=ambient+sunlight*(.67+phase)*transmission*direct;
    float twilight=earthLight ? 1-smoothstep(.10,.28,solar) : 0;
    [branch]if(twilight>0){
        float3 tint=cloudDeckTint(solar);
        float exposure=beam*transmission*lerp(.24,1,smoothstep(.12,.75,h));
        float3 local=lerp(ambient,tint*(.43+.60*direct+phase*(.39+.61*direct)),exposure);
        // Keep cool shadows up close. At orbital distances the unresolved
        // cells follow the same extinction and color as the distant deck.
        float3 remote=tint*lit.r*smoothstep(-dip,.035,solar);
        lit=lerp(lit,lerp(local,remote,orbital),twilight);
    }
    // Earth scattering already integrates the air up to the visible cells.
    float haze=earthLight ? 0 : (1-exp2(-t/36500))*saturate(1-geo.z/15500);
    lit=lerp(lit,lerp(float3(.84,.36,.16),float3(.56,.69,.86),smoothstep(.01,.24,solar))*(.012+.988*day),haze);
    lit*=lerp(1,smoothstep(-.065,.01,solar),smoothstep(15000,60000,geo.z));
    float alpha=1-exp2(-min(2500.,stepSize)*density*max(.005*localOpacity,ceiling*14./thickness));
    // Weight by visible opacity so the far side of a dense bank contributes little.
    distanceMoment+=remain*alpha*t;
    heightMoment+=remain*alpha*h;
    rgb+=remain*alpha*lit;
    remain*=1-alpha;
    if(remain<.008)break;
 }
 // One Earth-fixed lookup at the visible cloud depth, independent of
 // march quality and wind. Deep cloud attenuates light from below.
 float visible=1-remain;
 float meanDistance=distanceMoment/max(.0001,visible);
 [branch]if(lighting[airBase+7].z>0 && visible>.0001 && sun.y<0 && meanDistance<125000){
    float3 p=center+ray*meanDistance;
    float3 normal=normalize(p);
    float penetration=exp2(-5*heightMoment/visible);
    float rangeFade=exp2(-meanDistance/30000)*(1-smoothstep(80000,125000,meanDistance));
    rgb+=visible*penetration*rangeFade*cloudUplight(cloudFixed(normal),length(p)-6371000,dot(normal,sun.xyz));
 }
 float4 result=cloudAir(float4(rgb,visible),ray,meanDistance);
 if(distant>0)result=lerp(result,sheet(ray,mainHeights(ray),0,mip,limit).value,distant);
 [branch]if(extra){
    float middle=spanCloud.x+.45*spanCloud.y;
    if(spanCloud.y<=0)middle=geo.z>5000?1e10:0;
    // Low marine deck, deep convection and high ice. Each intersects
    // its own spherical shell and shares the primary planetary map.
    addSheet(result,sheet(ray,float2(600,1850),1,mip,limit),middle);
    addSheet(result,sheet(ray,float2(5000,9100),3,mip,limit),middle);
    addSheet(result,sheet(ray,float2(9700,11600),2,mip,limit),middle);
 }
 // Near tangency, light travels through much more air than at nadir.
 float travel=spanCloud.x+.35*spanCloud.y;
 float3 normal=normalize(center+travel*ray);
 float elevation=dot(normal,sun.xyz);
 float grazing=1-smoothstep(.025,.31,abs(dot(normal,ray)));
 float veil=grazing*smoothstep(24000.,180000.,travel)*smoothstep(5000.,19000.,geo.z);
 float3 air=lerp(float3(.34,.54,.84),float3(.94,.42,.19),pow(mu,5)*(1-smoothstep(.04,.30,elevation)));
 if(!earthLight)result.rgb=lerp(result.rgb,result.a*air*smoothstep(-.09,.16,elevation),.84*veil*(1-orbital));
 return result;
}
float4 resolveCloud(SkyV i){
 uint w,h,cw,ch;
 sceneDepth.GetDimensions(w,h);
 cloudImage.GetDimensions(cw,ch);
 float2 border=.5/float2(cw,ch);
 float2 uv=clamp(i.clip.xy/float2(w,h),border,1-border);
 float side=lighting[cloudIndex+1].w;
 if(side>0)uv=cloudGridUV(i.dir,side)*(side*float2(3,2)/float2(cw,ch));
 float3 ray=normalize(i.dir);
 float4 c=cloudImage.SampleLevel(linearS,uv,0);
 // Near the tangent, a single grid texel can span kilometres of cloud.
 // Filter in direction space to avoid crossing unrelated cube atlas faces.
 float horizon=ray.y+sqrt(saturate(1-pow(6371000/(6371000+max(0.,geo.z)),2)));
 // Do not pull sky samples across a nearby cloud base as the eye enters it.
 float filterWeight=(1-smoothstep(.012,.065,abs(horizon)))*smoothstep(0.,1700.,geo.z-marchBounds().x);
 [branch] if(side>0 && filterWeight>0){
    float3 across=normalize(float3(ray.z,0,-ray.x)+float3(1e-7,0,0));
    float3 vertical=cross(ray,across);
    float4 sum=0;
    [unroll] for(int n=0;n<4;n++){
       float3 offset=(n<2?across:vertical)*((n%2==0?1.:-1.)*1.65/side);
       float2 tap=cloudGridUV(ray+offset,side)*(side*float2(3,2)/float2(cw,ch));
       sum+=cloudImage.SampleLevel(linearS,tap,0);
    }
    c=lerp(c,sum*.25,.66*filterWeight);
 }
 if(c.a<.0001)return 0;
 float depth=sceneDepth.Load(int3(i.clip.xy,0));
 float a=c.a;
 [branch] if(depth>0){
    float dist=.08*length(i.dir)/depth;
    // Reject filtered sky taps on the foreground side of a silhouette.
    float2 segment=cloudRange(ray,marchBounds());
    bool visible=segment.y>0 && segment.x<dist;
    if(!visible && lighting[cloudIndex+2].w>0 && lighting[cloudIndex+3].w>0){
        float2 low=cloudRange(ray,float2(600,1850));
        float2 high=cloudRange(ray,float2(5000,11600));
        visible=(low.y>0 && low.x<dist) || (high.y>0 && high.x<dist);
    }
    if(!visible)return 0;
    a*=smoothstep(2,16,dist);
 }
 // Include rays above the ground limb where the depth buffer is empty.
 float top=marchBounds().y;
 if(geo.z>top && lighting[cloudIndex+2].w==0){
    float h=geo.z-top;
    float edge=-ray.y-sqrt(h*(12742000+geo.z+top))/(6371000+geo.z);
    a*=smoothstep(0,.005,edge);
 }
 return float4(display(c.rgb/c.a).rgb*a,a);
}
float4 psCloudBlend(SkyV i):SV_Target{
 float4 cloud=resolveCloud(i);
 [branch] if(lighting[airBase+12].x==0 || cloud.a>=1)return cloud;
 // Premultiplied blend. The clear fraction transmits the fogged terrain,
 // while the covered fraction has its own shorter optical path.
 float4 air=backgroundAir(i.clip.xy);
 return float4(cloud.rgb+(1-cloud.a)*air.rgb,1-(1-cloud.a)*air.a);
}
