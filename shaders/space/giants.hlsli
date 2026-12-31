// Orbital cloud tops. IDs use OrbitAtlas::targets, not the Body enum.
// Optical parameters and sub-map weather are illustrative RGB approximations.
// UV is planet-fixed, so an eye pair and distant moon observers see the
// same features even when sampling different levels of the system atlas.
float3 giantHazeTint(int id){
 if(id==2)return float3(.46,.56,.74);
 if(id==7)return float3(.77,.71,.55);
 return id==14?float3(.43,.83,.9):float3(.25,.48,.94);
}
// Effective atmospheric scale height relative to the equatorial radius.
float giantScale(int id){
 return id==2?.0004:id==7?.00095:id==14?.00115:.0008;
}
// Light just outside the projected ellipsoid. 'miss' is the closest
// approach in scaled coordinates. Damp unresolved haze by pixel area.
float3 giantHalo(int id,float3 miss,float m,float3 pole,float k,float3 lightDir,float width){
 float h=giantScale(id);
 if(m>=1+6*h+.5*width || m<.8)return 0;
 float3 n=normalize(miss+k*pole*dot(miss,pole));
 float daylight=smoothstep(-.06,.3,dot(n,lightDir));
 float optical=exp(-max(0.,m-1)/max(h,width*.5));
 return giantHazeTint(id)*(.15*daylight*optical*min(1.,h/max(width,1e-7)));
}
// Wrap before hashing, including the last interpolated cell at the seam.
float giantWeather(float2 uv,float2 cells){
 float2 p=uv*cells;
 float2 i=floor(p),f=frac(p);
 f=f*f*(3-2*f);
 uint2 x=uint2(frac((i.x+float2(0.25,1.25))/cells.x)*cells.x);
 uint2 y=uint2(i.y+float2(0,1));
 uint4 seed=(x.xyxy*73856093u)^(y.xxyy*19349663u);
 seed=(seed^(seed>>16))*2246822519u;
 float4 v=float4(seed&65535u)/65535.;
 float2 pair=lerp(v.xz,v.yw,f.x);
 return lerp(pair.x,pair.y,f.y);
}
// Perspective offset between the photographed deck and a thin veil
// one scale height above it. Angular displacement is bounded even for
// grazing rays. Use the same reversed-Z basis as the source atlas.
float2 giantVeilOffset(float3 n,float3 pole,float3 toward,float h){
 float3 east=cross(n,pole);
 float inv=rsqrt(max(dot(east,east),.0025));
 east*=inv;
 float3 north=cross(east,n);
 float u=saturate(dot(n,toward));
 float distance=(2*h)/(u+sqrt(u*u+2*h));
 return distance*float2(dot(toward,east)*(.15915494*inv),-dot(toward,north)*.31830989);
}
// Use opposing zonal flows on two independently wrapped upper layers.
// This avoids unbounded shear of the photographic map over long flights.
// Speeds are illustrative relative winds in turns per simulation second.
float3 giantClouds(int id,float3 tex,float2 uv,float mu,float view,float visibility,float width,
                   float3 n,float3 pole,float3 ray,float3 lightDir,float eyeR){
 float h=giantScale(id);
 float angular=width/max(.08,view);
 float polar=abs(2*uv.y-1);
 float detail=(1-smoothstep(.006,.028,angular))*(1-smoothstep(.85,.995,polar));
 float emission=0;
 if(detail>0){
   float seconds=lighting[225].w;
   float rate=(id==2?.32:id==7?1.03:id==14?1.14:2.45)*1e-6;
   float2 drift=frac(seconds*rate*float2(-1,.64));
   float plume=giantWeather(uv+float2(drift.x,0),float2(30,100));
   float2 flow=uv+float2(drift.y,0)+float2(.005,.004)*(plume-.5);
   float streak=giantWeather(flow,float2(60,330));
   float fine=1-smoothstep(.001,.009,angular);
   float bands=giantWeather(float2(.5,flow.y),float2(1,156));
   // Light and dark belts in the upper cloud layer. Preserve the
   // photographed storms beneath this subtle contrast modulation.
   tex*=1+detail*((plume-.5)*.050+(bands-.5)*(id==7?.105:.058)+(streak-.5)*.12*fine);
   // Close approaches resolve high cloud ribbons and soft shadows
   // displaced onto the lower deck along the solar direction. Keep the
   // distant atlas free of these extra samples and fade polar pinching.
   float closeWeight=detail*(1-smoothstep(.00085,.0031,angular))*(1-smoothstep(1.25,3.5,eyeR));
   [branch]if(closeWeight>0 && mu>0){
     float2 cell=float2(360,980);
     float2 origin=flow+float2(.0016*(bands-.5),.0009*(streak-.5));
     float2 viewShift=giantVeilOffset(n,pole,-ray,h);
     float2 sunShift=giantVeilOffset(n,pole,lightDir,h);
     float cover=giantWeather(origin+viewShift,cell);
     float projected=giantWeather(origin+sunShift,cell);
     float fade=closeWeight*smoothstep(0,.18,mu);
     float shadow=smoothstep(.52,.92,projected);
     float ice=smoothstep(.51,.88,cover);
     tex*=1-.13*shadow*fade;
     tex=lerp(tex,lerp(giantHazeTint(id),1,.55),.17*ice*fade);
   }
   if(id==14 || id==15){
     float bright=smoothstep(.56,.88,plume)*smoothstep(.68,.94,streak);
     tex+=float3(.57,.85,1)*bright*detail*fine*(id==15?.14:.045);
   }else if(polar>.50){
     // A dim, body-fixed polar oval, strongest on the unlit side.
     float lon=6.2831853*uv.x;
     float center=id==2?.805+.066*cos(lon+.7):.838+.013*sin(lon*2);
     // Stable body-fixed oval with slow travelling bright sectors.
     // Integral azimuth harmonics preserve the longitude seam.
     float sector=sin(7*lon+6.2831853*frac(seconds/137.)+2.3*streak);
     float pulse=sin(3*lon-6.2831853*frac(seconds/53.)+plume);
     center+=.0021*sector;
     float spread=.008+.008*streak;
     float d=(polar-center)/spread;
     emission=detail*exp2(-d*d)*(.004+.014*plume)*(1+.37*sector+.21*pulse)*(1-smoothstep(-.16,.065,mu));
   }
 }
 // Slant path through a thin layer above the reflective deck. The
 // spherical grazing limit keeps the column finite at the horizon.
 float column=rsqrt(saturate(view)*saturate(view)+1.6*h);
 float tau=id==2?.024:id==7?.043:.036;
 float opacity=1-exp(-tau*column);
 float daylight=smoothstep(-.065,.22,mu);
 float3 cloud=tex*(.012+1.35*visibility*pow(saturate(mu),.72));
 float3 haze=giantHazeTint(id)*(visibility*daylight*(.36+.25*saturate(mu)));
 return lerp(cloud,haze,opacity)+float3(.30,.86,1)*emission;
}
