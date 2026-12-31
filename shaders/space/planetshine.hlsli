#ifndef SIM_AIRLESS_PLANETSHINE
#define SIM_AIRLESS_PLANETSHINE

// Outer moon lighting in the same relative units as systemSky. The system
// packet stores parent centres in equatorial radii, relative to the camera.
// Evaluate at the receiver so panning, stereo and flight cannot rotate the
// lighting with the camera. The broad source is unshadowed by local hills.
float3 giantReflection(float3 pointM,float3 radial,float3 normal){
 bool saturn=lighting[224].z==7;
 float3 parent=lighting[211].xyz-pointM*(saturn?1./60268000.:1./71492000.);
 float inv=rsqrt(max(1.,dot(parent,parent)));
 float3 dir=parent*inv;
 // Phase at the giant. When it blocks the Sun it presents its dark face.
 float mu=clamp(-dot(dir,sun.xyz),-1.,1.);
 float phase=max(0.,(sqrt(saturate(1-mu*mu))+(3.14159265-acos(mu))*mu)*.318309886);
 // Approximate a finite source at the horizon. Integrate clamped incidence
 // over a strip of half-width sin(angularRadius), hiding the far hemisphere.
 float incidence=dot(normal,dir);
 float rise=clamp(incidence+inv,0.,2*inv);
 float cosine=max(0.,incidence-inv)+.25*rise*rise/max(1.e-7,inv);
 float horizon=smoothstep(-inv,inv,dot(radial,dir));
 float3 tint=saturn?float3(1.10,1.,.81):float3(1.06,1.,.91);
 return tint*(.48*phase*inv*inv*cosine*horizon);
}
// Retain a small black-level floor plus diffuse reflection from adjacent
// sunlit terrain. Direct eclipses suppress the local sunlight contribution.
float3 satelliteFill(float3 pointM,float3 radial,float3 normal,float3 dayFill){
 float day=sun.w<0?0:smoothstep(-.01,.25,dot(radial,sun.xyz));
 return lerp(.0015,dayFill,day)+giantReflection(pointM,radial,normal);
}
#endif
