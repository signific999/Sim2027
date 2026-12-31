// Effective RGB dust profile. Local extinction includes a shallow dusty
// boundary layer. Above it the same residual column colours the visible
// surface and the limb. These are visual parameters, independent of drag.
static const float marsDustH=10500.;
static const float marsDustR=3396190.;
float marsDustTau(float dust){
 return .075+.19*dust*dust;
}
// Illustrative RGB approximation, normalized to unity in the forward
// direction. The narrow blue core and broad dust halo share the same
// angle and solar slant column in sky, terrain haze and reflected views.
float marsPhase(float mu,float g){
 float a=1-g;
 float q=a*a/(a*a+2*g*(1-saturate(mu)));
 return q*sqrt(q);
}
float marsSunDepth(float h,float elevation,float dust){
 return marsDustTau(dust)*airFalloff(h,marsDustH)*
        airHalfColumn(marsDustR+h,elevation,marsDustH)/marsDustH;
}
float marsTwilight(float depth,float elevation){
 // The transition moves to a higher Sun in dusty conditions. Retain the
 // warm midday sky, and limit blue scattering after sunset.
 return smoothstep(.25,1.35,depth)*(1-smoothstep(.04,.33,elevation))*
        smoothstep(-.10,.01,elevation);
}
float3 marsHalo(float3 base,float mu,float h,float elevation,float dust,float day,float glow){
 float depth=marsSunDepth(h,elevation,dust);
 float blue=marsTwilight(depth,elevation);
 float scatter=airOpacity(depth)*airFalloff(h,marsDustH);
 float core=marsPhase(mu,.86);
 float broad=marsPhase(mu,.70);
 float3 tint=lerp(float3(1,.78,.56),float3(.33,.61,1),blue);
 float3 halo=tint*(.30*core+.18*broad)*day*glow;
 float3 twilight=float3(.21,.46,.85)*(.16+.72*day);
 return lerp(base,twilight,blue*scatter*(.68*core+.32*broad))+
        halo*scatter*(1.65-.86*blue);
}
float3 marsLimb(float3 tint,float tangentHeight,float solar,float dust,float dy,float h){
 float halfPath=airHalfColumn(marsDustR,0,marsDustH);
 float b=dy*(marsDustR+h);
 float lengthM=b>0 ? airHalfColumn(marsDustR+h,dy,marsDustH)
                    : halfPath*(1+smoothstep(0,2*halfPath,-b));
 float tau=marsDustTau(saturate(dust))*airFalloff(tangentHeight,marsDustH)*lengthM/marsDustH;
 return tint*.65*smoothstep(-.045,.15,solar)*airOpacity(tau);
}
float3 marsSurfaceAir(float3 color,float path,float day,float h0,float h1,float mu,float dust,float sunMu,float elevation){
 float column=airLocalColumn(path,h0,h1,marsDustH);
 float veil=(.79+.18*dust)*airOpacity(column*(1./24500+dust*dust/4600));
 // Tint the in-scattered light only. Nearby objects retain their own
 // albedo. Keep the orbital limb tied to its local solar elevation.
 float3 tint=float3(.7,.38,.21);
 [branch]if(sunMu>.80 && h0<25000 && abs(elevation)<.33){
    float blue=marsTwilight(marsSunDepth(h0,elevation,dust),elevation);
    float amount=blue*marsPhase(sunMu,.79)*smoothstep(.8,.9,sunMu);
    tint=lerp(tint,float3(.27,.52,.86),amount);
 }
 float3 local=lerp(color,tint*day,veil);
 // From orbit the observer can be in vacuum while the far endpoint
 // remains under a full column of dust. Include spherical curvature,
 // and subtract the observer's outgoing tail on short slant paths.
 float weight=smoothstep(4500.,25000.,h0);
 [branch]if(weight<=0)return local;
 float r=marsDustR+h1;
 float eyeMu=(r*mu+path)/max(1.,marsDustR+h0);
 float surface=airHalfColumn(r,mu,marsDustH)*airFalloff(h1,marsDustH);
 float tail=airHalfColumn(marsDustR+h0,eyeMu,marsDustH)*airFalloff(h0,marsDustH);
 float depth=marsDustTau(dust)*clamp(surface-tail,0,path)/marsDustH;
 float3 high=lerp(color,float3(.85,.45,.27)*(.65*day),airOpacity(depth));
 return lerp(local,high,weight);
}
