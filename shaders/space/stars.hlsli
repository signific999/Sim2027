// Sorted HYG stars. Root scratch holds reciprocal viewport, cutoff and exposure.
Texture2D<float4> starTable:register(t28);
struct StarV {
 float4 clip:SV_Position;
 float2 uv:TEXCOORD0;
 nointerpolation float4 light:TEXCOORD1;
};
StarV vsStar(uint vertex:SV_VertexID,uint instance:SV_InstanceID){
 StarV o=(StarV)0;
 o.clip=float4(0,0,0,-1);
 int2 address=int2(2*(instance%512),instance/512);
 float4 record=starTable[address],motion=starTable[address+int2(1,0)];
 float3 j2000=normalize(record.xyz+motion.xyz*lighting[227].w);
 float3 dir=j2000.x*lighting[226].xyz+j2000.y*lighting[227].xyz+j2000.z*lighting[228].xyz;
 float z=dot(dir,forwardAxis.xyz);
 if(z<=0)return o;
 float2 slope=float2(dot(dir,rightAxis.xyz),dot(dir,upAxis.xyz))/z;
 float2 ndc=(2*slope-frustum.xz-frustum.yw)/(frustum.yw-frustum.xz);
 if(any(abs(ndc)>1.08))return o;
 // Planet discs drawn by the sky pass have no depth. Test the actual
 // angular radii separately from terrain, which uses reverse Z.
 if(lighting[228].w==44){
    float4 site=lighting[ridgeBase+2];
    float h=max(.1,lighting[225].y-site.w);
    if(dir.y<-sqrt(h*(2*site.x+h))/(site.x+h))return o;
 }
 if(lighting[228].w==43||lighting[228].w==44){
   [loop]for(int j=0;j<int(lighting[224].x);++j){
     if(lighting[228].w==44 && j==int(lighting[224].y))continue;
     float4 body=lighting[211+j];
     float3 pole=lighting[223].xyz;
     float k=j==0?1/lighting[223].w-1:0;
     float3 center=body.xyz+k*pole*dot(body.xyz,pole);
     float3 d=normalize(dir+k*pole*dot(dir,pole));
     if(dot(center,d)>0 && length(cross(d,center))<body.w)return o;
   }
 }else [unroll]for(int k=0;k<3;k++){
   float4 body=lighting[211+5*k];
   if(k+1==int(patch.z) && geo.z<12*radius)continue;
   float3 miss=cross(dir,body.xyz);
   if(dot(body.xyz,dir)>0 && dot(miss,miss)<body.w*body.w)return o;
 }
 float air=patch.z==2?0:exp(-max(0,geo.z)/10500.);
 float horizon=dir.y+sqrt(saturate(1-pow(radius/(radius+max(0,geo.z)),2)));
 float extinction=air*1.8*(1-smoothstep(0,.36,horizon));
 float cutoff=bodies[0].z;
 float magnitude=record.w+extinction;
 float visible=smoothstep(0,1.2,cutoff-magnitude)*bodies[0].w;
 visible*=1-smoothstep(.996,.99998,dot(dir,sun.xyz));
 if(visible<=0)return o;
 // Compressed flux keeps bright stars distinct on an SDR display.
 float zoom=1.24/(frustum.w-frustum.z);
 float apparent=magnitude-clamp(2.5*log10(max(1.,zoom)),0,9);
 float intensity=min(1.95,1.04*exp2(-.67*apparent))*visible;
 float bv=motion.w;
 float3 tint=lerp(float3(.56,.72,1),float3(1,.98,.95),smoothstep(-.33,.47,bv));
 tint=lerp(tint,float3(1,.47,.21),smoothstep(.47,1.85,bv));
 float bright=saturate((2.35-apparent)*.31);
 float extent=1.6+bright*3.8;
 float2 uv=float2((vertex==1||vertex==2||vertex==4)?1:-1,(vertex==2||vertex==4||vertex==5)?1:-1);
 o.clip=float4(ndc+uv*extent*2*bodies[0].xy,0,1);
 o.uv=uv*extent;
 o.light=float4(tint*intensity,bright);
 return o;
}
float4 psStar(StarV i):SV_Target{
 float r2=dot(i.uv,i.uv);
 float bright=i.light.w;
 // Distribute faint points across pixel boundaries for smooth head motion.
 float2 weights=saturate(1-abs(i.uv));
 float profile=lerp(sqrt(weights.x*weights.y),exp2(-r2/.52),bright)
              +.025*bright*bright*exp2(-.30*r2);
 float3 c=i.light.rgb*profile;
 // Decode sRGB for OpenXR targets with hardware encoding, including
 // the linear toe where the faintest stars would otherwise disappear.
 c=lerp(c/12.92,pow((c+.055)/1.055,2.4),step(.04045,c));
 return float4(c,0);
}
