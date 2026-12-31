// Pele's local caldera is authored, not measured. The vent sits on its
// southern floor at (272,360) m in the same site chart as Io.height.
// Static relief provides the emissive receiver. No object-space billboard.
static const float2 peleVent=float2(272,360);
float pelePulse(float seconds){
 return .88+.085*sin(seconds*1.07)+.035*sin(seconds*3.43+1.4);
}
float3 peleLava(float3 ground,float2 st,float h,float3 n,float span){
 float2 q=st-peleVent;
 float r2=dot(q,q);
 [branch]if(r2>400.*400.)return ground;
 float clock=lighting[225].w;
 float2 channel=float2(dot(q,float2(.8,-.6)),dot(q,float2(.6,.8)));
 float warp=frost(q*.027);
 channel.y+=19*(warp-.5)+8*sin(channel.x*.047);
 float distance=length(channel*float2(.50,1.3));
 // Broken cooling rafts drift slowly across hotter undercrust. Filter
 // unresolved fissures into a nonzero emission rather than flashing points.
 float pool=1-smoothstep(37,48,distance+12*(warp-.5)+12*smoothstep(-48,-31,h));
 float2 drift=q+float2(-.32,.13)*clock;
 float cracks=1-smoothstep(.025,.084,abs(frost(drift*.12+warp)-.5));
 float noise=frost(drift*.052+warp);
 float exposed=lerp(max(.84*cracks,smoothstep(.48,.84,noise)),.31,smoothstep(1.,5.,span));
 float fire=pool*(.035+.965*max(exposed,1-smoothstep(0,18,length(q))));
 float3 emission=fire*lerp(float3(2.3,.11,.003),float3(7,1.34,.067),fire);
 // Broad light from the spray and molten pool, with inverse-square rolloff.
 float3 toward=float3(-q.x,-21-h,-q.y);
 float range2=max(1.,dot(toward,toward));
 float lit=saturate(dot(n,toward*rsqrt(range2)))*5600/(range2+2400);
 lit*=1-smoothstep(215,375,length(q));
 return ground*(1-.91*pool)+pelePulse(clock)*(emission+lit*float3(.68,.108,.016));
}
float3 pelePlume(float3 color,float3 ray,float limit){
 float3 origin=lighting[225].xyz+eyeOffset();
 origin.xz=siteCoord(origin.xz)-peleVent;
 float dist=length(origin);
 [branch]if(dist>12000.)return color;
 // Sample the vent once, including the same tangent-page curvature as the
 // visible surface. The source extends into the terrain to hide its seam.
 origin.y-=iceHeight(peleVent-siteCoord(float2(0,0)))-2;
 // Bound the entire fountain. The ray terminates on the first terrain hit.
 float3 centre=origin-float3(0,700,0);
 float t0=-dot(ray,centre);
 float3 closest=centre+t0*ray;
 float discriminant=1450.*1450.-dot(closest,closest);
 [branch]if(discriminant<=0)return color;
 float width=sqrt(discriminant);
 float lo=max(0.,t0-width),hi=min(limit,t0+width);
 [branch]if(hi<=lo)return color;
 float clock=lighting[225].w;
 // Ballistic ejecta. For an eruption speed near 68 m/s and local gravity
 // of 1.796 m/s^2, the upper envelope is a paraboloid with a 1.29 km apex.
 // Integrate a dilute, broad fan of bright particles under this surface.
 float lit=sun.w<0?0:smoothstep(-.01,.08,sun.y);
 float depth=0;
 // Only the crown can touch heights of 560 to 1342 m. Cull that
 // interval against both terrain and sphere before the six samples.
 float vy=abs(ray.y)>1.e-7?ray.y:1.e-7;
 float2 slab=(float2(555.,1344.)-origin.y)/vy;
 float start=max(lo,min(slab.x,slab.y));
 float endCap=min(hi,max(slab.x,slab.y));
 float ds=(endCap-start)/6.;
 [branch]if(ds>0){
 [loop]for(int j=0;j<6;j++){
    float3 p=origin+ray*(start+(j+.5)*ds);
    float r2=dot(p.xz,p.xz);
    float ceiling=1287.-r2/5148.;
    float layer=1-abs(p.y-ceiling+155.)/210.;
    if(layer<=0||r2>1850000.)continue;
    float age=sqrt(max(0.,2*length(p)/1.796));
    float plume=frost(p.xz*.0032+float2(0,.30)*(clock-age));
    float edge=1-smoothstep(680000.,1850000.,r2);
    depth+=ds*.0011*layer*layer*edge*(.38+plume)*pelePulse(clock-age);
 }
 }
 // Dense ascending throat. Analytic projected width keeps the small source
 // visible at shallow angles without ray marching at metre resolution.
 // Give the vertical axis a small finite weight so looking directly
 // down the vent cannot flip the closest point to the opposite cap.
 float t=clamp(-(dot(origin.xz,ray.xz)+.0144*(origin.y-335.)*ray.y)/
               (dot(ray.xz,ray.xz)+.0144*ray.y*ray.y),lo,hi);
 float3 p=origin+t*ray;
 float z=clamp(p.y,0.,1287.);
 float age=(68.-sqrt(max(0.,4624.-3.592*z)))/1.796;
 float jetWidth=14.+12.*age;
 float pulse=pelePulse(clock-age);
 float dust=frost((p.xz+.32*z)/jetWidth+float2(.28,.16)*(age-clock));
 float r=length(p.xz)/jetWidth;
 float jet=exp2(-r*r*1.95)*smoothstep(-3.,12.,p.y)*(1-smoothstep(960,1330,p.y));
 jet*=smoothstep(0.,jetWidth,hi-lo)*pulse*(.65+.69*dust);
 depth+=jet*(1.6-.93*saturate(z/800.));
 float strength=(1-exp(-depth))*(1-smoothstep(6400.,12000.,dist));
 float3 grains=float3(.54,.48,.38)*(.008+lit*(.44+.45*pow(saturate(dot(ray,sun.xyz)),5)));
 float3 embers=float3(3.1,.55,.028)*jet*exp(-z/93.);
 return lerp(color,grains+embers,strength);
}
