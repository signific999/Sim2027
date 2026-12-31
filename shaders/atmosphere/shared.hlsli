#ifndef SIM_PLANET_AIR
#define SIM_PLANET_AIR

// Metres and inverse metres throughout. Directions are normalized unless
// transformed to a stretched space. Profiles choose densities, scattering
// coefficients, illumination and integration quality at the call site.

// Closest point on a forward ray to the centre of a spherical atmosphere.
// For a ray aimed away from the planet, the eye is the nearest sample.
float3 airClosest(float3 eye,float3 ray){
 return eye+ray*max(0.,-dot(eye,ray));
}

// Relative density above a reference surface, capped at unity below it.
float airFalloff(float height,float scaleHeight){
 return exp(-max(0.,height)/scaleHeight);
}

// Mean density relative to the eye along a locally flat exponential
// segment. q = -deltaHeight / scaleHeight. Avoid cancellation near level.
float airMeanDensity(float q){
 return abs(q)<.01 ? 1+.5*q : (exp(q)-1)/q;
}

// Slant column in metres of equivalent sea-level air. Integrate from
// the denser endpoint so even long descending segments cannot overflow.
// The local approximation is valid when curvature is small over the path.
float airLocalColumn(float path,float h0,float h1,float scaleHeight){
 float z0=max(0,h0),z1=max(0,h1);
 return path*airFalloff(min(z0,z1),scaleHeight)*airMeanDensity(-abs(z1-z0)/scaleHeight);
}

// Smoothly bound a grazing column by the length of a half tangent.
// Same spherical approximation as airSolarColumn on the ascending branch.
float airHalfColumn(float r,float mu,float H){
 float tangent=sqrt(1.5707963*r*H);
 float x=max(0,mu)*tangent/H;
 return tangent/(.5*x+sqrt(1+.25*x*x));
}

// Use dimensionless optical depth for spectrally neutral attenuation.
float airTransmission(float opticalDepth){
 return exp(-opticalDepth);
}
float airOpacity(float opticalDepth){
 return 1-airTransmission(opticalDepth);
}

// Intersect a finite viewing segment with the atmosphere. mid is the ray
// parameter of closest approach, foot2 the squared radius there, and dd
// the squared length of the transformed ray direction (one for a sphere).
// Opaque terrain supplies distanceM. Empty sky uses the reference sphere
// as a fallback occluder. Reject an empty interval before marching it.
float2 airChord(float R,float top,float distanceM,float mid,float foot2,float dd){
 float extent=sqrt(max(0,((R+top)*(R+top)-foot2)/dd));
 float start=max(0,mid-extent),finish=min(distanceM,mid+extent);
 if(distanceM>1e12 && mid>0 && foot2<R*R)
   finish=mid-sqrt(max(0,(R*R-foot2)/dd));
 return float2(start,finish);
}

// Two exponential density profiles. mu is the local solar zenith cosine.
// Reflect descending paths about their tangent. The solar half-angle in
// radians controls the width of the shadow transition at the horizon.
float2 airSolarColumn(float R,float sunRadius,float h,float mu,float2 H,float2 density,out float visible){
 float r=R+h;
 float tangent=h-r*(1-sqrt(saturate(1-mu*mu)));
 float horizon=-sqrt(saturate(h*(r+R)/(r*r)));
 visible=smoothstep(-sunRadius,sunRadius,mu-horizon);
 float2 halfLength=sqrt(1.5707963*r*H);
 float2 x=abs(mu)*halfLength/H;
 float2 up=density*halfLength/(.5*x+sqrt(1+.25*x*x));
 return mu>=0 ? up : max(0,2*halfLength*exp(-max(0,tangent)/H)-up);
}

// Rayleigh and Cornette-Shanks, normalized to unit spherical mean.
// u is the view/Sun cosine. Positive g favours forward scattering.
float2 airPhase(float u,float g){
 float phaseR=.75*(1+u*u);
 float phaseM=phaseR*2*(1-g*g)/((2+g*g)*pow(max(.0001,1+g*g-2*g*u),1.5));
 return float2(phaseR,phaseM);
}

float3 airTransmittance(float3 extinction,float ds){
 return exp(-extinction*ds);
}

// Accumulate homogeneous segments from near to far. Light is in-scattered
// radiance per metre. Initialize T to one and L to zero for the first step.
void airComposite(float3 extinction,float3 stepT,float3 light,inout float3 T,inout float3 L){
 L+=T*(1-stepT)*light/max(1e-15,extinction);
 T*=stepT;
}

#endif
