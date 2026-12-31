#ifndef PLANET_GEOLOGY
#define PLANET_GEOLOGY
// Site metres include the streamed chart offset. Never use eye-relative
// coordinates, elapsed time or the current page origin as a noise seed.
float geologySpan(float2 st){
 return max(length(ddx(st)),length(ddy(st)));
}
float geologyBand(float2 p,float frequency,float span){
 float weight=1-smoothstep(.19,.84,span*frequency);
 return (frost(p*frequency)-.5)*weight;
}
// Value and two analytic derivatives in lattice coordinates. Use the
// derivative of the interpolant instead of differencing neighbouring
// pixels, which changes the character of the relief with eye resolution.
float3 geoField(float2 p,float frequency,float span){
 float w=1-smoothstep(.17,.76,span*frequency);
 [branch]if(w<=0)return 0;
 float2 q=p*frequency;
 float2 i=floor(q),u=frac(q),v=u*u*(3-2*u);
 float2 g=6*u*(1-u);
 float a=frostHash(i),b=frostHash(i+float2(1,0));
 float c=frostHash(i+float2(0,1)),d=frostHash(i+1);
 float2 rows=lerp(float2(a,c),float2(b,d),v.x);
 return float3(lerp(rows.x,rows.y,v.y)-.5,g.x*lerp(b-a,d-c,v.y),g.y*(rows.y-rows.x))*w;
}
struct Geology {
 float province; // coarse sediment or ice coverage
 float chips;    // centimetre to metre texture
 float grain;
 float2 slope;
};
Geology geology(float2 st,float span){
 Geology g=(Geology)0;
 // Isotropic broad relief and a rotated medium layer break up the
 // alignment with the body-fixed lattice. Project gradients back to EN.
 float2 rot=float2(.8*st.x+.6*st.y,.8*st.y-.6*st.x);
 float3 coarse=geoField(st,.019,span);
 float3 middle=geoField(rot,.31,span);
 float3 fine=geoField(st,3.7,span);
 g.province=coarse.x;
 g.chips=middle.x;
 g.grain=.61*fine.x+.39*geologyBand(rot,17.,span);
 g.slope=.04*coarse.yz+.083*float2(.8*middle.y-.6*middle.z,.6*middle.y+.8*middle.z)+.12*fine.yz;
 return g;
}
float3 geoNormal(float3 n,Geology g,float strength){
 float3 bump=float3(g.slope.x,0,g.slope.y);
 return normalize(n-strength*(bump-n*dot(bump,n)));
}
// Colour and fine normal only. Leave the DEM, cast shadows, and collision
// surface unchanged. This process also keeps chart inspection modes clean.
float3 regolithVariation(Geology g,float frostFraction){
 float dust=g.province*.22+g.chips*.26+g.grain*.57;
 return 1+dust*lerp(float3(1.05,1,.94),float3(.70,.79,.87),frostFraction);
}
float3 frostDeposit(float id,float3 base,float3 n,Geology g,float2 st,float span){
 // Grooved Ganymede, impact-darkened Callisto, powdery Mimas,
 // cleaner Tethys, blue fault flanks on Dione and grey Rhea.
 float amount=id==6?.06:id==5?.20:id==8?.42:id==10?.54:id==11?.32:.25;
 float3 hue=id==6?float3(.85,.73,.66):id==8?float3(.99,.96,.91):
            id==10?float3(.86,.94,1):float3(.76,.87,1);
 float2 along=float2(.8*st.x+.6*st.y,.8*st.y-.6*st.x);
 float streak=geologyBand(along*float2(.18,1),id==5?.052:.022,span);
 float dust=smoothstep(.71,1,n.y+.31*g.province+.12*g.chips);
 float exposure=smoothstep(.10,.48,1-n.y+.23*g.province);
 float3 ground=base*(.84+.34*g.province+.23*g.chips+.42*g.grain);
 if(id==5)ground*=1+.41*streak;
 if(id==11)ground+=float3(.10,.15,.21)*exposure*smoothstep(-.19,.28,streak);
 float fresh=saturate(dust*(.68+.5*streak)+.08);
 return ground+amount*hue*fresh*(.22+.06*g.grain);
}
#endif
