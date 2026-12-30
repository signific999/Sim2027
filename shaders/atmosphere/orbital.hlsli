// 0 = previous Sim2027, 1 = Earth, 2 = GlobeDemo optical parameters.
// All modes use the simulator's exposure and WGS84 geometry.
float orbitMode(){
#ifdef ORBITAL_AIR
 return ORBITAL_AIR;
#else
 return lighting[airBase+13].y;
#endif
}
float orbitWeight(){
 return orbitMode()==0 || patch.z!=1 ? 0 : smoothstep(20000.,65000.,geo.z);
}

// Ozone peaks at 25 km and falls to zero at 10 and 40 km. Interpolate
// density in squared radius. Each chord then has a quadratic density
// profile whose mean we can evaluate exactly. z2 holds signed squares from
// tangency to the three shell crossings (negative for a missed shell).
float ozoneOutbound(float3 z,float3 z2){
 const float3 radii=6378137.+float3(10000,25000,40000);
 float2 span2=15000.*(radii.xy+radii.yz);
 float2 mean2=(z.xy*z.xy+z.xy*z.yz+z.yz*z.yz)/3.;
 float2 density=saturate(float2(mean2.x-z2.x,z2.z-mean2.y)/span2);
 return dot(z.yz-z.xy,density);
}
float ozoneToSun(float h,float mu){
 float r=6378137.+h;
 float s=r*mu;
 float3 dz=float3(10000,25000,40000)-h;
 float3 z2=s*s+dz*(2*r+dz);
 float3 z=sqrt(max(0,z2));
 float outward=ozoneOutbound(max(abs(s),z),z2);
 return mu<0 ? max(0,2*ozoneOutbound(z,z2)-outward) : outward;
}

// Approximate the exponential atmosphere's slant column. At the horizon
// the half-column tends to sqrt(pi*R*H/2). Reflect descending paths
// about their tangent, subtracting the outbound column beyond the sample.
float2 solarColumn(float h,float mu,float2 H,float2 density,out float visible){
 float r=6378137.+h;
 float tangent=h-r*(1-sqrt(saturate(1-mu*mu)));
 float horizon=-sqrt(saturate(h*(r+6378137.)/(r*r)));
 visible=smoothstep(-.00465,.00465,mu-horizon);
 float2 halfLength=sqrt(1.5707963*r*H);
 float2 x=abs(mu)*halfLength/H;
 float2 up=density*halfLength/(.5*x+sqrt(1+.25*x*x));
 return mu>=0 ? up : max(0,2*halfLength*exp(-max(0,tangent)/H)-up);
}

// Integrate one segment in order from the eye. The orbital quadrature and
// the lower-atmosphere table use the same Sun visibility and optical depths.
void scatterSegment(float h,float mu,float grazingCos,float ds,float2 H,
                    float3 betaR,float betaM,float3 betaO,bool ozone,bool demo,
                    float phaseR,float phaseM,float local,float forward,
                    inout float3 T,inout float3 L){
 float2 rho=exp(-h/H);
 float visible;
 float2 column=solarColumn(h,mu,H,rho,visible);
 float3 sunDepth=betaR*column.x+betaM*column.y;
 [branch]if(ozone)sunDepth+=betaO*ozoneToSun(h,mu);
 float3 beam=visible*exp(-sunDepth);
 float3 r=betaR*rho.x;
 float m=betaM*rho.y;
 // Ozone absorbs on the return path too, without scattering light.
 float3 extinction=r+m+betaO*saturate(1-abs(h-25000.)/15000.);
 float3 stepT=exp(-extinction*ds);
 float3 bands=demo ? 1 : lerp(1,float3(.78,1.20,1.38),smoothstep(.025,.32,mu));
 float3 light=beam*(phaseR*r*bands+phaseM*m);
 if(!demo){
   // Calibrate the red excess of grazing sunlight. Near the surface the
   // extra warm component is confined to the forward scattering lobe.
   float lowSun=1-smoothstep(.02,.13,mu);
   float grazing=1-smoothstep(.065,.165,abs(grazingCos));
   float lower=1-smoothstep(12500.,23500.,h);
   float twilight=lowSun*grazing*lower*lerp(1,forward,local);
   float warm=max(0,beam.r-beam.b);
   light+=phaseR*r*twilight*float3(2.5*warm,.66*warm,-.74*beam.b);
   // Approximate diffuse skylight in the lower atmosphere. Direct sunlight
   // still vanishes in Earth's shadow, leaving a cool twilight gradient.
   float3 diffuse=lerp(float3(.0015,.003,.006),float3(.062,.105,.20),smoothstep(-.17,.07,mu));
   light+=local*diffuse*(r+m);
 }
 L+=T*(1-stepT)*light/max(1e-15,extinction);
 T*=stepT;
}

// Return premultiplied radiance through the finite segment [eye, distanceM].
// Use a large distance for empty sky. Stretch the polar coordinate to map
// the reference ellipsoid to a sphere, retaining world metres along the ray.
float3 orbitAir(float3 source,float opacity,float3 ray,float distanceM){
 const float R=6378137., e2=.00669438;
 float3 axis=float3(0,sin(radians(geo.y)),cos(radians(geo.y)));
 float N=R*rsqrt(1-e2*axis.y*axis.y);
 float3 p=float3(0,N+geo.z,0)-axis*(N*e2*axis.y);
 float stretch=rsqrt(1-e2)-1;
 p+=axis*(stretch*dot(axis,p));
 float3 d=ray+axis*(stretch*dot(axis,ray));
 float dd=dot(d,d), mid=-dot(p,d)/dd;
 float3 foot=p+mid*d;
 bool demo=orbitMode()==2;
 // The editor's clear-air switch removes weather aerosols only. Every
 // Earth ray still encounters molecules between the observer and its hit.
 float aerosol=lighting[airBase+12].y>0 ? 0 : max(0,lighting[airBase+12].w);
 bool ozone=!demo && lighting[airBase+13].z>0;
 // Approximate broad RGB absorption coefficients in m^-1 for 300 DU.
 // Profile and cross-section reference: Bruneton, atmosphere/demo/demo.cc.
 float3 betaO=ozone ? float3(1.52,1.46,.14)*1e-6 : 0;
 float top=demo ? R*.025 : 100000.;
 float2 H=float2(8200,1200);
 float3 betaR=float3(5.8,13.5,33.1)*1e-6;
 // Background aerosol above the regional weather layers. Keep the
 // forward lobe broad enough to preserve detail near the sunlit limb.
 float betaM=3e-6*aerosol, g=.60, energy=.54;
 int count=demo ? 4 : 6;
 if(demo){
   H=top*.25;
   betaR=12.566371*.0015/top/pow(float3(.650,.570,.475),4);
   betaM=12.566371*.0025/top;
   g=.98;
   energy=10./12.566371;
 }
 float extent=sqrt(max(0,((R+top)*(R+top)-dot(foot,foot))/dd));
 float start=max(0,mid-extent), finish=min(distanceM,mid+extent);
 [branch]if(finish<=start)return source;
 // At a silhouette the terrain mesh can end just short of the ellipsoid.
 // Keep the foreground air in those pixels, stopping at sea level.
 if(distanceM>1e12 && mid>0 && dot(foot,foot)<R*R)
   finish=mid-sqrt(max(0,(R*R-dot(foot,foot))/dd));
 float u=clamp(dot(ray,sun.xyz),-1.,1.);
 float phaseR=.75*(1+u*u);
 float phaseM=phaseR*2*(1-g*g)/((2+g*g)*pow(max(.0001,1+g*g-2*g*u),1.5));
 float3 T=1, L=0;
 float pivot=clamp(mid,start,finish);
 // Concentrate intervals at minimum altitude on both halves of a limb ray.
 [loop]for(int side=0;side<2;side++){
   float span=side==0 ? pivot-start : finish-pivot;
   if(span<=0)continue;
   // GlobeDemo uses one midpoint, Earth uses two ordered Gauss points.
   [loop]for(int k=0;k<(demo ? count : 2*count);k++){
     int j=demo ? k : k/2;
     float a=float(side==0 ? count-1-j : j)/count, b=a+1./count;
     float ds=.5*span*(b*b-a*a);
     float t=pivot+(side==0 ? -.5 : .5)*span*(a*a+b*b);
     if(demo)ds*=2;
     else t+=((k&1)==0 ? -.57735027 : .57735027)*ds;
     float3 q=p+t*d;
     float h=max(0,length(q)-R);
     float3 normal=normalize(q+axis*(stretch*dot(axis,q)));
     float mu=dot(normal,sun.xyz);
     scatterSegment(h,mu,dot(normal,ray),ds,H,betaR,betaM,betaO,ozone,demo,
                    phaseR,phaseM,0,1,T,L);
   }
 }
 return source*T+opacity*energy*L;
}
