// Opaque near-field populations. Size classes use 5/6/8 sides and 1/2/3
// bands plus a crown, i.e. 45/90/168 vertices per indirect instance.
// Metres, +Y up. A buried skirt tolerates a grade at the anchor point.
// Only the object seed and its material influence the shape, even in shadows.
void geologyVertex(uint vertex,uint group,float seed,float height,uint material,
                   inout float3 p,out float3 normal,out float2 uv){
 uint bands=group-11u,sides=group==12?5u:group==13?6u:8u;
 // Large crystals share the same budget as large rocks. Seven faces
 // with two bands on the parent and one on a tilted daughter crystal
 // give 105 + 63 vertices. Each one has a separately buried skirt.
 bool pair=material==5 && group==14;
 bool daughter=pair && vertex>=105;
 if(pair){
    sides=7;bands=daughter?1u:2u;
    if(daughter)vertex-=105;
 }
 uint stride=6u*bands+3u;
 uint side=vertex/stride,corner=vertex%stride;
 bool cap=corner>=6u*bands;
 uint k=corner%6u;
 // Quad triangles (bottom-left, top-left, bottom-right) and
 // (bottom-right, top-left, top-right). All cap fans share one tip.
 uint ring=corner/6u+(!cap&&(k==1||k>=4)?1u:0u);
 uint edge=(side+(k==2||k==3||k==5?1u:0u))%sides;
 float t=float(ring)/bands;
 float arc=2*pi/sides;
 float a=edge*arc;
 float2 radial=float2(cos(a),sin(a));
 uint key=uint(round(seed*255))*97u;
 float wear=rand01(key+17),bias=rand01(key+23);
 float flaw=rand01(key+edge)-.5;
 float chip=rand01(key+34+edge+ring*8u)-.5;
 float2 axes=float2(.91+.33*bias,.63+.31*wear);
 float rise=.72,shoulder=.38,rough=.44;
 float burial=.07+.25*wear;
 // 1 lunar, 2 oxidised dust, 3 basalt, 4 ice, 5 crystal, 6 sediment,
 // 7 woody debris, 8 sulfur, 9 salt and 10 obsidian.
 if(material==1 || material==2){
    // Interleave slab-like chips and fresher angular blocks.
    axes*=float2(1.11+.19*wear,1.14);
    rise=.72+.15*bias;
    shoulder=.24+.16*wear;
    if(material==2)burial+=.11;
 }
 if(material==3 || material==4 || material==9){
    rise=.86;shoulder=.18;rough=.28;
 }
 if(material==5 || material==10){
    axes*=material==5?.32:.57;
    if(daughter)axes*=.72;
    shoulder=.09;rough=.12;burial=.06;
 }
 if(material==6 || material==7){
    axes=material==7?float2(2.17,.32):float2(1.34,.81);
    rise=.83;shoulder=.21;rough=.19;burial=.29;
 }
 float extent=1+rough*(flaw+.35*chip)-shoulder*t*t;
 float2 lateral=radial*axes*extent;
 float y=ring==0?-.62:t*rise+rough*(.31*flaw+.24*chip);
 if(cap && k==1){lateral=0;y=1;}
 // The tilt is identical on both sides of the wrap and at every tip.
 lateral+=float2(.24*bias-.12,.16*wear-.08)*t;
 if(daughter){
    lateral+=float2(.27+.39*t,.14*wear);
    y*=.43+.4*bias;
    if(!ring)y=-.62;
 }
 float angle=seed*2*pi;
 float cs=cos(angle),sn=sin(angle);
 float2x2 rot=float2x2(cs,-sn,sn,cs);
 float2 xz=mul(rot,lateral);
 float3 local=height*float3(xz.x,y-burial,xz.y);
 p+=local;
 float mid=(side+.5)*arc;
 float2 outward=mul(rot,float2(cos(mid),sin(mid))/axes);
 float slope=cap?(1-shoulder)/(1-rise):2*shoulder*(corner/6u+.5)/(bands*rise);
 normal=normalize(float3(outward.x,slope,outward.y));
 // Anchor the texture to the stone. It stays fixed across a camera rebase.
 uv=height*float2(lateral.x+.52*lateral.y,y+.13*lateral.y);
}

float3 geologyColor(float seed,uint material,float2 uv,float3 normal,float distance){
 float3 color=float3(.26,.255,.25);
 if(material==2)color=float3(.34,.136,.061);
 if(material==3)color=float3(.086,.075,.071);
 if(material==4)color=float3(.43,.66,.8);
 if(material==5)color=lerp(float3(.19,.073,.35),float3(.42,.37,.77),seed);
 if(material==6)color=float3(.38,.238,.126);
 if(material==7)color=float3(.119,.063,.028);
 if(material==8)color=lerp(float3(.52,.18,.022),float3(.89,.72,.22),seed);
 if(material==9)color=float3(.73,.68,.61);
 if(material==10)color=float3(.038,.028,.056);
 float cover=saturate(normal.y);
 float span=geologySpan(uv);
 // Weathering, strata and fresh chips all lose contrast before undersampling.
 float grain=0;
 [branch]if(distance<44 && span<.11){
    float2 q=uv+float2(4.1,-7.3)*seed;
    grain=.39*geologyBand(q,8.,span)+.24*geologyBand(q,51.,span);
    grain*=1-smoothstep(19,44,distance);
 }
 if(material==6||material==7||material==2){
    float phase=uv.y*(material==7?155:53)+seed*9;
    grain+=.13*sin(phase)*(1-smoothstep(.42,2.,fwidth(phase)));
 }
 if(material==1)color=lerp(color,float3(.36,.352,.344),.72*cover);
 if(material==2)color=lerp(color,float3(.5,.223,.103),.61*cover);
 if(material==4 || material==9)color=lerp(color,float3(.88,.92,.96),.65*cover);
 return saturate(color*(.65+.55*seed+.14*cover+grain));
}

// Colour only. Existing terrain controls elevation, contact and normals.
// Coordinates use the same site chart as the fine ground texture.
float3 geologicalGround(float3 base,float2 meters,float distance,uint material){
 float span=geologySpan(meters);
 [branch]if(material==0 || distance>=95 || span>=.55)return base;
 float2 uv=mul(float2x2(.8,-.6,.6,.8),meters);
 float beds=geologyBand(uv,.63,span);
 float grains=geologyBand(uv,7.3,span);
 float contrast=.18*beds+.32*grains;
 if(material==2 || material==6){
    // Crosswind ripples, weaker where the granular substrate is exposed.
    float phase=uv.y*23+4*beds+1.2*sin(uv.x*1.7);
    contrast+=.077*sin(phase)*saturate(.57+beds)*(1-smoothstep(.027,.103,span));
 }
 if(material==4 || material==9){
    float joint=abs(beds+.13*grains);
    contrast-=.27*(1-smoothstep(.006,.036,joint))*(1-smoothstep(.009,.08,span));
 }
 return base*(1+contrast*(1-smoothstep(37,95,distance))*(1-smoothstep(.25,.55,span)));
}
