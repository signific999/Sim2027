// The light volume stays in vehicle space. Keep this layout in sync with GPU::cabin.
static const uint bakeBase=bridgeBase+768*544/4;
static const uint probeBase=bakeBase+128*40*20;
static const uint cab=probeBase+4*64*32;
bool cabinMesh(){return bodies[1].w==2 && lighting[cab].w>0;}
float3 toCab(float3 v){
 return mul(float3x3(lighting[cab+1].xyz,lighting[cab+2].xyz,lighting[cab+3].xyz),v);
}
float3 cabPos(float3 v){return toCab(v-lighting[cab].xyz);}
float4 cabSlice(uint k,float2 t){
 return lerp(lerp(lighting[k],lighting[k+1],t.x),lerp(lighting[k+128],lighting[k+129],t.x),t.y);
}
float4 irradiance(float3 p){
 float3 u=clamp(p*4+float3(56,20,10),0,float3(126.99,38.99,18.99));
 uint3 j=uint3(u);float3 t=frac(u);
 uint k=bakeBase+j.x+128*j.y+5120*j.z;
 return lerp(cabSlice(k,t.xy),cabSlice(k+5120,t.xy),t.z);
}
int cabinZone(float x){return x>6?0:x>-3?1:x>-10.9?2:3;}
float3 lampTint(int zone){
 float4 tint=lighting[cab+5];
 return zone==3?lighting[cab+6].rgb:tint.rgb;
}
// Gate the ground probe by altitude. In vacuum a reflected ray can see
// the planet only below its depressed limb. Keep direct solar glints separate.
float3 flightEnv(float3 r,float3 pos,float3 low,float blur){
 float h=max(0,geo.z+pos.y),R=lighting[cab+1].w;
 float air=lighting[cab+2].w;
 float nearAir=air>0?exp(-h/max(1,air)):0;
 float limb=r.y+sqrt(saturate(1-pow(R/(R+h),2)));
 float day=smoothstep(-.12,.16,sun.y);
 float3 ground=lighting[cab+3].w*float3(.17,.18,.19)*day;
 float3 orbital=ground*(1-smoothstep(-.015,.015,limb));
 float3 base=lerp(orbital,low,nearAir);
 return lerp(base,sceneryReflection(r,base,blur,pos),1-smoothstep(300,2300,h));
}
float3 cabReflection(float3 pos,float3 r,float3 outside){
 float3 p=cabPos(pos),d=toCab(r);
 int z=cabinZone(p.x);
 float3 center=float3(z==0?13:z==1?1:z==2?-6:-12,0,z==3?-.45:z==0?0:.25);
 float3 halfBox=float3(z==0?7:z==1?5:z==2?4:1.8,z==3?1.4:3.8,z==3?1.1:1.8);
 float3 o=clamp(p-center,-halfBox+.01,halfBox-.01);
 float3 t=(halfBox-sign(d)*o)/max(.0001,abs(d));
 float3 v=normalize(o+d*min(t.x,min(t.y,t.z)));
 float2 uv=float2(atan2(v.y,v.x)*10.185916+31.5,clamp(asin(clamp(v.z,-1,1))*10.185916+15.5,0,30.999));
 uint x=uint(floor(uv.x)+64)&63;
 uint a=probeBase+2048*z+64*uint(uv.y);
 uint k=a+x,l=a+((x+1)&63);
 float4 s=lerp(lerp(lighting[k],lighting[l],frac(uv.x)),lerp(lighting[k+64],lighting[l+64],frac(uv.x)),frac(uv.y));
 return s.rgb*lampTint(z)*lighting[cab+4][z]*.55+outside*(.035+.965*s.a);
}
float3 cabinLight(float3 pos,float3 normal,float3 ray,float3 paintColor,float3 lit,float emission,bool lampMaterial){
 float3 p=cabPos(pos);
 if(abs(p.y)>4.75||p.x< -13.9||p.x>17.5||p.z< -2.35||p.z>2.16)return lit;
 float3 n=toCab(normal);
 if(dot(n,toCab(ray))>0)n=-n;
 float4 gain=lighting[cab+4];
 int zone=cabinZone(p.x);
 float4 weights=irradiance(p+n*.13)*gain;
 float3 pool=dot(weights.xyz,1.xxx)*lighting[cab+5].rgb+weights.w*lampTint(3);
 float3 add=paintColor*pool*(.28+.72*saturate(.4+.6*n.z));
 // Closest point on the relevant rectangular diffuser for a broad specular response.
 float3 r=reflect(toCab(ray),n);
 float x=p.x>10?12:p.x>6?8.33:p.x>1.5?3.63:p.x>-3?-.57:p.x>-6.4?-5.08:p.x>-10.9?-7.26:-12.03;
 float y=x==12?.77:x< -10?.52:x< -7?2.95:0;
 float3 q=float3(x,p.y<0?-y:y,x==12?1.5:x< -10?.76:x< -7?1.62:x>6?1.77:1.95)-p;
 float2 w=y>0?.24:float2(1,.26);
 q.xy+=clamp(r.xy*max(0,dot(q,r))-q.xy,-w,w);
 add+=pool*.29*pow(saturate(dot(normalize(q),r)),38)*saturate(q.z*6);
 // The two rear diffusers use a dim atlas region. Their physical output
 // follows the airlock circuit independently of the texture's emission mask.
 bool diffuser=lampMaterial && abs(p.x+12.03)<.34 && abs(abs(p.y)-.52)<.19 && abs(p.z-.76)<.065;
 if(diffuser){
   float pulse=lighting[cab+6].w;
   float3 radiance=lampTint(3)*(1+.28*pulse);
   return max(0,lit-paintColor*emission)*.19+add+gain.w*1.65*radiance;
 }
 if(emission>0 && p.z>1.26 && abs(p.y)<3.52 && p.x<12.45){
   lit-=paintColor*emission;
   lit=lit*.19+lampTint(zone)*gain[zone]*emission*3.8;
 }
 return lit+add;
}
