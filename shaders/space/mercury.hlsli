// Mercury surface view. All elevations are metres above R=2439700 m.
// The MDIS reflectance and Prokofiev illumination layers do not displace terrain.
bool mercurySurveyEnabled(){return lighting[221].w<0;}
float2 mercuryUV(float3 n,float2 ll){
 float s=sin(ll.x),c=cos(ll.x);
 return float2(frac(.5+(ll.y+atan2(n.x,n.y*c-n.z*s))/(2*pi)),
               .5-asin(clamp(n.y*s+n.z*c,-1,1))/pi);
}
float mercuryElevation(float2 uv,float lod){
 uv.y=clamp(uv.y,.5/4096,1-.5/4096);
 return (distantMoon.SampleLevel(linearS,uv,lod).a*255-128)*64;
}
// Weight each projection by its surface area to avoid streaks near
// grazing angles. Use the radial direction, independent of terrain LOD.
float mercuryNoise(float3 p,float3 weights){
 return dot(weights,float3(frost(p.yz),frost(p.zx),frost(p.xy)));
}
float3 mercuryMaterial(float2 uv,float d,float h,float3 n){
 int mode=int(lighting[221].z);
 float lod=clamp(log2(max(1,d/680000)),0,9);
 float3 base=distantMoon.SampleLevel(linearS,uv,lod).rgb;
 float3 region=0;
 [branch]if(d<240000 || mode>=2)region=regionalMaterial(uv,0);
 bool polar=region.z==2;
 float w=region.y*(1-smoothstep(72000,225000,d));
 float light=region.x*255;
 if(mode==2)return polar?base:lerp(base,region.xxx,region.y);
 if(mode==3)return saturate((h+6000)/11000).xxx;
 if(mode==4)return n*.5+.5;
 if(mode==5)return lerp(.065.xxx,polar?float3(.33,.52,1):float3(.03,.8,.4),region.y);
 if(mode==6)return polar?lerp(float3(.12,.25,.72),float3(.94,.72,.17),smoothstep(1,2,light)):.065.xxx;
 if(mode==7)return lerp(.08.xxx,float3(.86,.38,.08),saturate(abs(h-mercuryElevation(uv,0))/180));
 // Low incidence optical data retain some illumination. Compress the
 // contrast and avoid treating pre-existing shadow as fully black rock.
 if(!polar){
    float signal=clamp((light-105)/118,-.58,.75);
    base=lerp(base,float3(.18,.17,.16)*(1+signal),w*.73);
 }
 float slope=length(n.xz);
 float3 rock=base*lerp(float3(1.04,1,.95),float3(.73,.75,.81),smoothstep(.04,.55,slope));
 if(polar)rock=lerp(rock,float3(.23,.25,.28),w*(1-smoothstep(1,2,light))*.48);
 [branch]if(d<100000){
    float a=2*pi*(uv.x-.5),b=pi*(.5-uv.y);
    float3 q=2439700.*float3(cos(b)*cos(a),sin(b),cos(b)*sin(a));
    float3 weights=q/2439700.;
    weights*=weights;
    float warp=mercuryNoise(q/840,weights);
    float sheets=mercuryNoise(q/float3(300,125,200)+warp*1.4,weights);
    float blocks=mercuryNoise((q+float3(44,-23,31)*sheets)/39,weights);
    float grain=mercuryNoise(q/7,weights);
    rock*=1+(1-smoothstep(35000,100000,d))*(.25*(sheets-.5)+.16*(warp-.5))
        +.31*(blocks-.5)*(1-smoothstep(9000,32000,d))
        +.38*(grain-.5)*(1-smoothstep(1200,6200,d));
 }
 return rock;
}
float3 mercuryLight(float3 n,float3 ray,float visible){
 float mu=saturate(dot(n,sun.xyz)),eye=saturate(-dot(n,ray));
 float opposition=pow(saturate(-dot(ray,sun.xyz)),12);
 // Single scattering by a porous regolith with a diffuse component.
 float direct=lerp(mu,mu/max(.18,mu+eye),.48)*(1+.16*opposition);
 float bounce=lerp(.007,.072,smoothstep(-.05,.13,sun.y))*(.58+.42*saturate(n.y));
 return float3(.91,.94,1)*bounce+visible*direct*1.58;
}
float3 mercuryBackdrop(float3 ray,float4 site,float3 cam,float3 sky){
 float R=site.x,h=cam.y+lighting[222].z;
 float3 eye=float3(eyeOffset().x,R+h,eyeOffset().z);
 float b=dot(ray,eye);
 if(b>=0)return sky;
 float elevation=site.w+lighting[222].z,d=0;
 float2 uv=0;
 float3 n=0;
 // Test sky once against the local reference sphere. Subsequent DEM
 // samples may dip below a grazing ray. Clamp to its tangent in that
 // case so a valley cannot punch a sky slit through a nearer ridge.
 [unroll]for(int j=0;j<3;j++){
    // The compact globe may be higher than the observer in a local
    // hollow. Always use the near intersection, even below the datum.
    elevation=min(elevation,h-.1);
    float c=(h-elevation)*(2*R+h+elevation)+dot(eye.xz,eye.xz);
    float disc=b*b-c;
    if(j==0 && disc<0)return sky;
    d=disc>0?c/(-b+sqrt(max(0.,disc))):-b;
    n=normalize(eye+ray*d);
    uv=mercuryUV(n,site.yz);
    elevation=mercuryElevation(uv,0);
 }
 float lod=clamp(log2(max(1,d/680000)),0,8);
 float2 e=exp2(lod)/float2(8192,4096);
 float dx=mercuryElevation(uv-float2(e.x,0),lod)-mercuryElevation(uv+float2(e.x,0),lod);
 float dz=mercuryElevation(uv+float2(0,e.y),lod)-mercuryElevation(uv-float2(0,e.y),lod);
 float3 east=cross(n,float3(0,sin(site.y),cos(site.y)));
 float parallel=max(.04,length(east));
 east/=parallel;
 float3 normal=normalize(n+(dx*east/parallel+dz*cross(east,n))/(3742*exp2(lod)));
 float3 rock=mercuryMaterial(uv,d,elevation,normal);
 if(lighting[221].z>0)return rock;
 return rock*mercuryLight(normal,ray,smoothstep(-.008,.009,dot(n,sun.xyz)));
}
