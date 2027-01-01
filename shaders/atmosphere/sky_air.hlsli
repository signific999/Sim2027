// View-relative scattering volume. X spans the unsigned azimuth from the
// Sun. Y concentrates samples on each side of the tangent, with separate
// endpoints so filtering never mixes rays blocked by Earth with free sky.
// Z stores cumulative light and transmission at successive path lengths.
Texture3D<float4> airTable:register(t99);
RWTexture3D<float4> airTableOut:register(u9);
static const float airRadius=6378137.;
float cloudAerosol(bool clearBypass);
float tableWeight(){
 return lighting[airBase+13].w*(1-smoothstep(48000.,65000.,geo.z));
}
float airHorizon(float h){
 return -sqrt(h*(2*airRadius+h))/(airRadius+h);
}
// Reserve the first eight intervals for foreground receivers. The ground
// and sky rows at the tangent have very different total lengths. Letting
// those lengths set the first step undersamples haze on the sky side.
static const uint airNearSteps=8;
float4 airSpan(float h,float y,bool ground){
 float b=(airRadius+h)*y;
 float end=ground ? h*(2*airRadius+h)/max(.001,sqrt(max(0,b*b-h*(2*airRadius+h)))-b)
                  : sqrt(b*b+(100000-h)*(2*airRadius+100000+h))-b;
 // Preserve the original quadratic spacing on upward rays (8/32)^2.
 float split=min(64000.,(ground ? .75 : .0625)*end);
 float pivot=clamp(-b,0,end);
 float start=split-pivot;
 return float4(pivot,sign(start)*sqrt(abs(start)),sqrt(max(0,end-pivot)),split);
}

[numthreads(8,8,1)]
void csSkyAir(uint3 id:SV_DispatchThreadID){
 uint nx,ny,nz;
 airTableOut.GetDimensions(nx,ny,nz);
 uint rows=ny/2, slices=nz/2;
 float height=max(.5,geo.z);
 float horizon=airHorizon(height);
 bool ground=id.y<rows;
 float v=(ground ? rows-1-id.y : id.y-rows)/float(rows-1);
 float y=lerp(horizon,ground ? -1. : 1.,v*v);
 float4 span=airSpan(height,y,ground);
 float azimuth=cos(pi*id.x/(nx-1));
 float u=clamp(y*sun.y+sqrt(saturate((1-y*y)*(1-sun.y*sun.y)))*azimuth,-1.,1.);
 float2 phase=airPhase(u,.60);
 float low=1-smoothstep(16000.,48000.,height);
 float aerosol=lighting[airBase+12].y>0 ? 0 : max(0,lighting[airBase+12].w);
 [branch]if(aerosol>0 && low>0)aerosol*=lerp(1,cloudAerosol(true),low);
 float betaM=lerp(3e-6,1.6e-5,low)*aerosol;
 bool ozone=lighting[airBase+13].z>0;
 float3 betaO=ozone ? float3(1.52,1.46,.14)*1e-6 : 0;
 float3 T=1,L=0;
 airTableOut[id]=0;
 airTableOut[uint3(id.xy,slices)]=1;
 float last=0;
 [loop]for(uint j=1;j<slices;j++){
    float tNear=float(j)/airNearSteps;
    float s=lerp(span.y,span.z,(float(j)-airNearSteps)/(slices-1-airNearSteps));
    float end=j<=airNearSteps ? span.w*tNear*tNear : span.x+s*abs(s);
    float t=.5*(last+end);
    // Difference of squared radii avoids subtracting two Earth-sized floats.
    float r=airRadius+height;
    float delta=height*(2*airRadius+height)+t*(2*r*y+t);
    float h=max(0,delta/(sqrt(airRadius*airRadius+delta)+airRadius));
    float mu=(r*sun.y+t*u)/(airRadius+h);
    float view=(r*y+t)/(airRadius+h);
    scatterSegment(h,mu,view,end-last,float2(8200,1200+200*low),float3(5.8,13.5,33.1)*1e-6,
                   betaM,betaO,ozone,false,phase.x,phase.y,low,pow(saturate(u),4),T,L);
    airTableOut[uint3(id.xy,j)]=float4(.54*L,1);
    airTableOut[uint3(id.xy,j+slices)]=float4(T,1);
    last=end;
 }
}

// Each elevation row has its own nonuniform distance knots. Find
// the two surrounding knots and interpolate in metres, including
// the short segment from the eye to the first nonzero slice.
float airDistanceSlice(float4 span,float distanceM,float last){
 if(distanceM<span.w){
    float i=floor(airNearSteps*sqrt(saturate(distanceM/span.w)));
    float2 s=(i+float2(0,1))/airNearSteps;
    float2 ends=span.w*s*s;
    return i+saturate((distanceM-ends.x)/max(.0001,ends.y-ends.x));
 }
 last-=airNearSteps;
 float d=distanceM-span.x;
 float t=saturate((sign(d)*sqrt(abs(d))-span.y)/max(.001,span.z-span.y));
 float i=min(last-1,floor(t*last));
 float2 s=lerp(span.y,span.z,(i+float2(0,1))/last);
 float2 ends=span.x+s*abs(s);
 return airNearSteps+i+saturate((distanceM-ends.x)/max(.0001,ends.y-ends.x));
}

float3 tableAir(float3 source,float opacity,float3 ray,float distanceM){
 uint nx,ny,nz;
 airTable.GetDimensions(nx,ny,nz);
 float height=max(.5,geo.z);
 float horizon=airHorizon(height);
 // Correct the spherical horizon for WGS84 normal curvature along this
 // heading. Fade the angular correction away from the limb.
 float2 north=float2(sin(radians(geo.y)),cos(radians(geo.y)));
 float polar=dot(north,ray.yz);
 float y=ray.y*(1+.00337*(.5*north.x*north.x-polar*polar)*(1-ray.y*ray.y));
 bool ground=y<horizon;
 float azimuth=dot(ray.xz,sun.xz)*rsqrt(max(1e-12,dot(ray.xz,ray.xz)*dot(sun.xz,sun.xz)));
 float x=acos(clamp(azimuth,-1.,1.))/pi;
 float v=sqrt(saturate((y-horizon)/((ground ? -1. : 1.)-horizon)));
 float row=(ground ? ny/2-1 : ny/2)+(ground ? -v : v)*(ny/2-1);
 float2 uv=(float2(x*(nx-1),row)+.5)/float2(nx,ny);
 float last=nz/2-1;
 // Only infinite sky rays share the last slice across elevations.
 [branch]if(distanceM<1e12){
    float first=floor(row);
    float2 rows=min(first+float2(0,1),ground ? ny/2-1 : ny-1);
    float2 r=(rows-(ground ? ny/2-1 : ny/2))/(ny/2-1);
    float2 elevations=lerp(horizon,ground ? -1. : 1.,r*r);
    float3 result[2];
    [unroll]for(int j=0;j<2;++j){
       float4 span=airSpan(height,elevations[j],ground);
       float z=airDistanceSlice(span,distanceM,last);
       float3 coord=float3(uv.x,(rows[j]+.5)/ny,(z+.5)/nz);
       float3 light=airTable.SampleLevel(linearS,coord,0).rgb;
       float3 trans=airTable.SampleLevel(linearS,coord+float3(0,0,.5),0).rgb;
       result[j]=source*trans+opacity*light;
    }
    return lerp(result[0],result[1],row-first);
 }
 float z=(.5+last)/nz;
 float3 light=airTable.SampleLevel(linearS,float3(uv,z),0).rgb;
 float3 trans=airTable.SampleLevel(linearS,float3(uv,z+.5),0).rgb;
 return source*trans+opacity*light;
}
