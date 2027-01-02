// One premultiplied batch. Emissive particles can add light with zero coverage.
Texture2D<float4> heatScene:register(t29);
struct ParticleV {
 float4 clip:SV_Position;
 float2 uv:TEXCOORD0;
 nointerpolation float4 color:TEXCOORD1;
 nointerpolation float4 params:TEXCOORD2;
};
ParticleV vsParticle(uint id:SV_VertexID,uint instance:SV_InstanceID){
 ParticleV o;
 uint base=237+instance*3;
 float4 center=lighting[base],axis=lighting[base+1],tint=lighting[base+2];
 float phase=frac(axis.w);
 axis.w=floor(axis.w);
 float3 p=center.xyz,ray=p-eyeOffset();
 float d=max(.001,length(ray));
 float2 uv=float2(id==1||id==2||id==4,id==2||id==4||id==5)*2-1;
 float3 side=cross(ray/d,axis.xyz);
 float l=length(side);
 side=l>.00001?side/l:rightAxis.xyz;
 float3 along=l>.00001?normalize(cross(side,ray/d)):upAxis.xyz;
 float r=center.w;
 if(axis.w==6)r=max(r,d*.0024);
 if(axis.w==7)r=max(r,d*.0016);
 // Aircraft lamps occupy one depth-tested quad per emitter. Keep an optical
 // footprint at distance and taper the radiant energy of unresolved strips.
 if(axis.w==8)r=max(r*3.6,d*.0028);
 if(axis.w==9){
   r=max(r*1.6,d*.00085);
   tint.a*=min(1.,center.w*1.6/r)*saturate(l/max(.0001,r));
 }
 o.clip=projectObject(p+side*r*uv.x+along*(r+l)*uv.y);
 if(axis.w==11 || axis.w==12 || axis.w==14){
   float3 n=axis.xyz;
   float3 tangent=normalize(cross(abs(n.y)>.9?float3(1,0,0):float3(0,1,0),n));
   o.clip=projectObject(p+r*(tangent*uv.x+cross(n,tangent)*uv.y));
 }
 if(axis.w==9)o.clip=projectObject(p+side*r*uv.x+axis.xyz*uv.y);
 bool trail=axis.w==16, sheet=axis.w==17;
 float fade=saturate((d-r*.22)/max(.1,r*.55));
 if(trail||sheet){
   // Preserve both endpoints in 3D, including their depth for each eye.
   // Only the radial extent faces the viewer. Pad the ends so neighboring
   // segments cross-fade over one diameter even in a nearly end-on view.
   float width=max(r,d*.00042);
   tint.a*=fade*r/width;
   r=width;
   o.clip=projectObject(p+side*r*uv.x+(axis.xyz+along*r)*uv.y);
   fade=r/(r+l);
 }
 o.uv=uv;
 float air=patch.z==2?0:exp(-max(0,geo.z+p.y*.5)/9000.);
 float trans=exp(-d*air*(patch.z==3?.00009:.000055));
 float day=planetDay(sun.y);
 if(axis.w==6)tint.a*=lerp(1.,.055,day);
 if(axis.w==8)tint.a*=lerp(1.,.48,day);
 if(axis.w==9)tint.a*=lerp(1.,.065,day);
 [branch] if(trail||sheet){
   // Sky fill and forward scattering only. Avoid the per-light loop and
   // shadow atlas for every vertex along distant contrails.
   float3 sky=diffuseEnvironment(float3(0,1,0),day,.015+.42*day);
   float scatter=day*(.36+.48*pow(saturate(dot(sun.xyz,ray/d)),4));
   float3 light=sky+scatter*lerp(float3(1,.58,.32),float3(1,1,1),smoothstep(0,.28,sun.y));
   tint.rgb=lerp(float3(.43,.62,.86)*day,tint.rgb*light,trans);
   tint.a*=trans;
 }else if(axis.w==0||axis.w==1||axis.w==4||axis.w>=10){
   float3 ambient=diffuseEnvironment(float3(0,1,0),day,.05+.24*day);
   float direct=day*(.28+.28*pow(saturate(dot(sun.xyz,ray/d)),3))*nearbyVisibility(p,float3(0,1,0));
   float3 local=artificial(p,-ray/d);
   float3 haze=patch.z==3?float3(.64,.33,.18):float3(.43,.62,.86);
   tint.rgb=lerp(haze*day,tint.rgb*(ambient+direct+.5*local),trans);
 }else tint.a*=trans;
 o.color=float4(display(tint.rgb).rgb,tint.a);
 o.params=float4(axis.w,r,phase,fade);
 return o;
}
float fxHash(float2 p){
 float3 q=frac(float3(p.xyx)*float3(.1031,.103,.0973));
 q+=dot(q,q.yzx+33.33);
 return frac((q.x+q.y)*q.z);
}
float fxNoise(float2 p){
 float2 i=floor(p),f=frac(p); f=f*f*(3-2*f);
 return lerp(lerp(fxHash(i),fxHash(i+float2(1,0)),f.x),
             lerp(fxHash(i+float2(0,1)),fxHash(i+1),f.x),f.y);
}
float4 psParticle(ParticleV i):SV_Target{
 float2 uv=i.uv;
 float r2=dot(uv,uv);
 if(i.params.x!=9 && i.params.x!=16)clip(1-r2);
 float z=sceneDepth.Load(int3(i.clip.xy,0));
 float dz=.08/max(z,1.e-9)-.08/max(i.clip.z,1.e-9);
 float a=i.color.a*i.params.w*saturate(dz/max(.015,.38*i.params.y));
 float kind=i.params.x;
 [branch] if(kind==16||kind==17){
   float opacity=i.color.a*saturate(dz/max(.015,.26*i.params.y));
   if(kind==16){
     float cap=max(.00001,i.params.w);
     float endFade=smoothstep(0,2*cap,1-abs(uv.y));
     float core=saturate(1-uv.x*uv.x);
     opacity*=core*core*endFade;
   }else{
     // Stable source coordinates keep the vapor texture attached in stereo.
     float grain=fxNoise(uv*float2(2.2,5)+i.params.z*37);
     opacity*=smoothstep(0,.86,1-r2)*(.5+.65*grain);
   }
   return float4(i.color.rgb*opacity,opacity);
 }
 if(kind==13){
   float age=i.params.z;
   float h=uv.y*.5+.5;
   float2 st=float2(uv.x*4,h*9-age*5);
   float coarse=fxNoise(st);
   float fine=fxNoise(st*4.7);
   float width=.36+.42*h*h+.14*age;
   float x=abs(uv.x+.19*(coarse-.5));
   float body=1-smoothstep(.18,.95,x/width+.55*(.52-fine));
   float breakup=smoothstep(.26,.83,age)*.65+h*.21;
   a*=body*smoothstep(0,.17,h)*smoothstep(0,.12,1-h)
      *smoothstep(breakup-.24,breakup+.18,coarse*.48+fine*.52);
   return float4(i.color.rgb*a*(.72+.36*fine),a);
 }
 if(kind==14){
   float2 st=uv*(9+4*i.params.z);
   float grain=fxNoise(st)*.55+fxNoise(st*3)*.45;
   float foam=smoothstep(.15,.68,grain-.46*r2-.28*i.params.z);
   float opacity=i.color.a*foam*(1-smoothstep(.52,1,r2))*saturate((dz+.012)/.028);
   return float4(i.color.rgb*opacity,opacity);
 }
 if(kind==11 || kind==12){
   float radial=sqrt(r2);
   float grain=fxNoise(uv*6);
   float coverage=kind==11?
     (1-smoothstep(.018,.085,abs(radial-.86+.035*grain)))*(.6+.4*grain)
     +.37*(1-smoothstep(.015,.065,abs(radial-.61))):
     1-smoothstep(.46,.98,radial+.28*grain);
   float opacity=coverage*i.color.a*saturate((dz+.012)/.028);
   return float4(i.color.rgb*opacity,opacity);
 }
 if(kind==9){
   float edge=1-smoothstep(.42,.85,abs(uv.x));
   float glow=.12*exp2(-3*uv.x*uv.x);
   return float4(i.color.rgb*(edge+glow)*i.color.a*saturate((dz+.003)/.006),0);
 }
 if(kind==8){
   float core=1-smoothstep(.025,.085,r2);
   float halo=.36*exp2(-6*r2)+.05*exp2(-2*r2);
   return float4(i.color.rgb*(core+halo)*i.color.a*saturate((dz+.004)/.012),0);
 }
 if(kind==7){
   float lens=1-smoothstep(.07,.18,r2);
   float halo=.22*exp2(-5*r2);
   return float4(i.color.rgb*(lens+halo)*i.color.a*saturate(dz/.01),0);
 }
 if(kind==6){
   float core=exp2(-18*r2)+.16*exp2(-4*r2);
   return float4(i.color.rgb*core*i.color.a*i.params.w*saturate(dz/.015),0);
 }
 float2 q=uv*3+i.params.z*47;
 float t=bodies[0].z;
 if(kind==5){
   if(bodies[0].w==0)return 0;
   float2 st=i.clip.xy*bodies[0].xy;
   float2 bend=float2(fxNoise(q+float2(t,-6*t)),fxNoise(q*1.6+float2(0,-9*t)))-.5;
   float2 src=clamp(st+bend*bodies[0].xy*6*saturate(18*i.clip.w),bodies[0].xy,1-bodies[0].xy);
   float depth=sceneDepth.Load(int3(src/bodies[0].xy,0));
   a*=saturate(1-r2)*step(depth,i.clip.z);
   return float4(heatScene.SampleLevel(linearS,src,0).rgb*a,a);
 }
 if(kind==4 || kind==10){ // fine road mist and heavier droplets
   float grain=kind==4 ? .32+.66*fxNoise(q*1.7)+.48*fxNoise(q*8) : 1;
   a*=grain*(1-r2)*(1-r2);
   return float4(i.color.rgb*a,a);
 }
 if(kind==1){ // fragments
   a*=1-smoothstep(.55,.93,abs(uv.x)+.71*abs(uv.y));
   return float4(i.color.rgb*a,a);
 }
 if(kind==3){ // hot nozzle and wake of incandescent gas
   float core=exp2(-6*r2);
   a*=core*(1-r2);
   return float4(i.color.rgb*a,0);
 }
 q.y-=t*(kind==2?3.1:.24);
 float n=.62*fxNoise(q)+.26*fxNoise(q*2.7)+.12*fxNoise(q*6.1);
 if(kind==2){
   float fire=saturate(1-r2*1.2+(n-.55)*1.15);
   float3 flame=lerp(float3(1,.095,.006),i.color.rgb,pow(fire,4));
   float opacity=a*fire*(1-r2);
   return float4(flame*opacity,opacity*.71);
 }
 a*=smoothstep(.0,.85,1-r2)*saturate((n-.18)*1.6);
 return float4(i.color.rgb*a,a);
}
