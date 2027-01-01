// Detailed plants are generated from the same height and 8-bit seed as
// their distant impostors. Offsets are in units of plant height, east/up/north.
// Input species: 0 conifer, 1 broadleaf, 5 tropical, 7 fan. The pixel
// material numbers below live only in ClutterV, outside the packed kinds.
static const uint Bark=7, Spruce=8, LeafCluster=9, Palm=10, Fan=11, Fern=12;
static const uint Litter=13, GrassClump=14, Nettle=15, TropicalLeaf=16;

int plantLongitudeKey(int col,int halfTurn){
    return col>=halfTurn?col-2*halfTurn:col< -halfTurn?col+2*halfTurn:col;
}

float plantNoise(float2 q){
    // The caller uses power-of-two octaves. Mask the integer coordinates
    // before hashing, so a rebase or longitude wrap cannot move the grain.
    int2 cell=int2(floor(q));
    float2 f=smoothstep(0,1,frac(q));
    uint2 a=uint2(cell&1023),b=uint2((cell+1)&1023);
    return lerp(lerp(rand01(a.x+a.y*1024),rand01(b.x+a.y*1024),f.x),
                lerp(rand01(a.x+b.y*1024),rand01(b.x+b.y*1024),f.x),f.y);
}

float3 floraFloor(float3 c,float2 deltaLL,float d,float pixelSize){
    // Avoid adding fractional degrees to an absolute longitude. Repeat
    // over 64 angular cells (roughly 435 m north/south). Both sine terms
    // have integer periods across that seam, as does the litter lattice.
    float2 cells=float2(int2(geo.xy*16384)&63)+deltaLL*16384.;
    float2 a=cells*(6.2831853/64.);
    float canopy=.5+.25*sin(dot(a,float2(31,17)))+.25*sin(dot(a,float2(-9,48)));
    float cover=plantNoise(cells*16);
    float clods=plantNoise(cells*128);
    float grit=lerp(plantNoise(cells*512),.5,smoothstep(.004,.024,pixelSize));
    float moss=smoothstep(.38,.82,cover*.7+clods*.3+.35*(grit-.5));
    float3 soil=lerp(float3(.094,.059,.032),float3(.054,.083,.023),moss);
    soil*=.38+.38*clods+.86*grit;
    float2 grid=cells*47;
    uint2 cell=uint2(int2(floor(grid))+3008)%3008;
    float seed=rand01(cell.x+cell.y*3008);
    float2 q=frac(grid)-.5+(frac(seed*float2(11,43))-.5)*.28;
    float2 axis=float2(cos(seed*6.28),sin(seed*6.28));
    float2 blade=float2(dot(q,axis),dot(q,float2(-axis.y,axis.x)));
    blade.y+=.17*blade.x*blade.x;
    float thin=frac(seed*13)>.6?.026:.075;
    float shape=length(blade/float2(.11+.22*seed,thin))+.46*(grit-.5);
    float litter=(1-smoothstep(.43,1,shape))*(1-smoothstep(.003,.017,pixelSize))*clods;
    soil=lerp(soil,float3(.21,.112,.036)*(.27+seed),litter);
    float shade=smoothstep(.001,.023,min(c.g-c.r*1.18,c.g-c.b*1.35));
    return lerp(c,soil*(1-.42*canopy),shade*.86*(1-smoothstep(13,54,d)));
}

float3 radialPlant(float a) { return float3(cos(a),0,sin(a)); }

// The closest active source uses the same camera-relative axes as the
// plant anchor. A negative reach marks downwash, positive wheel contact.
void displacePlant(float3 anchor,inout float3 local){
    float4 source=bodies[5];
    if(source.w==0)return;
    float3 away=anchor-source.xyz;
    float reach=abs(source.w);
    float d=length(away.xz);
    float strength=1-smoothstep(.15*reach,reach,d);
    strength*=1-smoothstep(.32*reach,reach,abs(away.y));
    strength*=source.w<0?.7+.13*sin(bodies[7].z*10-d*3):1;
    float bend=max(0.,local.y)*strength;
    local.xz+=away.xz/max(.24,d)*(.67*bend);
    local.y-=.54*bend;
}

// A single continuous bend field keeps the roots fixed and branch
// attachments together. The clock and wind are shared by both eyes.
float3 bendPlant(float3 p,float seed,bool smallPlant){
    float2 wind=bodies[7].xy;
    float seconds=bodies[7].z;
    float2 drift=wind/max(12.,length(wind));
    float gust=.6+.28*sin(seconds*1.7+seed*6.28)+.12*sin(seconds*4.1+seed*17);
    float bend=saturate(p.y);
    p.xz+=drift*gust*bend*bend*(smallPlant?.19:.042);
    return p;
}

float3 plantAxis(float y,float seed){
    return float3(0,y,0)+radialPlant(seed*33)*(.065*(seed-.5)*max(0,y));
}

// Identical proportions and atlas keys on either side of the handoff.
float treeHalfWidth(uint species,float seed){
    return species==0?.245+.044*frac(seed*17):.41;
}
uint evergreenTile(float seed){return uint(round(seed*255))%6;}

// Keep the photographic silhouette until individual shoots are resolvable.
// This distance uses the shared stereo origin. A steep flight path also
// reveals the branches, without enabling the expensive layer from orbit.
float branchCoverage(float3 anchor,float height){
    float lateral=length(anchor.xz)/height;
    float vertical=max(0.,abs(anchor.y/height+.5)-.5);
    // A near-vertical look through the crown needs the horizontal boughs
    // even when the eye is more than one height above the leader.
    float steep=1-smoothstep(.2,.9,lateral/max(.1,vertical));
    return max(1-smoothstep(.68,1.31,length(float2(lateral,vertical))),
               steep*(1-smoothstep(1.5,3.,vertical)));
}

// Four bands folded forward at the centre. The ridge carries depth but
// every vertex samples the original card plane using homogeneous UVs.
// Only used outside the close crown, never wrapped around the trunk.
void crownProfile(uint face,float3 anchor,float height,uint species,float seed,float u,float v,
                  bool shadow,out float3 offset,out float3 n,out float2 uv,out float photoW){
    float2 axis=shadow?-sun.xz:anchor.xz;
    float dist=length(axis);
    float2 away=dist>1e-5?axis/dist:float2(0,1);
    float2 right=float2(away.y,-away.x);
    n=float3(-away.x,0,-away.y);
    float x=float(face%2+(u>0))-1;
    float t=(face/2+(v>0))*.25;
    float halfWidth=treeHalfWidth(species,seed);
    float ridge=species==0?1-t*t:4*t*(1-t);
    float depth=-halfWidth*(1-abs(x))*.72*ridge;
    photoW=shadow?1.:1.+depth*height/max(dist,height*.55);
    float h=t*1.065-.065;
    float y=shadow?h:h*photoW+anchor.y/height*(photoW-1);
    float2 side=right*(halfWidth*x);
    if(shadow)side+=away*((.5-t)*halfWidth);
    float2 horizontal=side+away*depth;
    offset=height*float3(horizontal.x,y,horizontal.y);
    uv=float2(.5+x*.5,1-t)*photoW;
}

// Conifers use a six-sided trunk and shorter root meshes to free twelve
// more faces for their narrower sprays. Other trees retain the original wood.
uint firstBough(uint species){return species==0?36:48;}
static const uint firstProfile=88;

// World-fixed boughs follow a spiral up the leader. Each plane
// carries a whole forked bough from its attachment to the terminal bud.
// Vary the roll around its stem to show both the undersides and edges.
void treeBough(uint b,uint species,float seed,float u,float t,
               out float3 p,out float3 n,out float2 uv,out uint material){
    float vigor=frac(seed*23.7+b*.75488);
    float j=frac(seed*9.31+b*.56984);
    float a=seed*6.2831853+b*2.399963+.45*(vigor-.5);
    float3 axis=radialPlant(a);
    float3 side=float3(axis.z,0,-axis.x);
    float rank=(b+.75*j)/(firstProfile-firstBough(species));
    float roll=(rand01(uint(seed*255+.5)*53+b)-.5)*2.78;
    if(species==0){
        uint tile=evergreenTile(seed);
        // Open firs carry long pendant branches, dense spruces sweep up.
        float hanging=tile==2?1.:tile==1?.67:tile==0?.35:0.;
        float base=tile==5?.19:tile==2?.305:tile==1?.16:.115;
        float y=lerp(base,.965,rank);
        float taper=1-.91*rank+(.10+.11*hanging)*sin(rank*3.14159);
        if(tile==2)taper*=.83;
        if(tile==0)taper*=.92;
        float span=treeHalfWidth(0,seed)*(.84+.28*vigor)*taper;
        float rise=span*(.36*rank+.26*j-.17-hanging*.58*(1-rank))+.016;
        float3 stem=axis*span+float3(0,rise,0);
        float3 up=normalize(cross(side,stem));
        float3 across=side*cos(roll)+up*sin(roll);
        float width=span*(tile==0||tile==2?.34:tile==1?.44:.51);
        p=plantAxis(y,seed)+stem*t+across*(u*width);
        n=normalize(axis*.24+float3(0,.94,0)+side*.18*sin(roll));
        uv=float2(.5+(j<.5?-u:u)*.5,1-t);
        material=Spruce;
    }else{
        // Spread clusters over the crown. Turn the upper tips inward and
        // the lower ones out so individual planes cannot form tall spikes.
        float z=rank*2-1;
        float y=.566+.269*z;
        float radial=.282*sqrt(saturate(1-z*z));
        float3 center=plantAxis(y,seed)+axis*radial*(.85+.15*j);
        float turn=(vigor-.5)*.65;
        float3 across=side*cos(turn)+axis*sin(turn);
        float3 tilt=normalize(float3(0,1,0)-axis*(1.6*z));
        p=center+(.136+.038*vigor)*(u*across+(2*t-1)*tilt);
        n=normalize(axis*.32+float3(0,.93,0));
        uv=float2(.5+u*.5,1-t);
        material=LeafCluster;
    }
}

// Each tree uses 96 quads. No per-tree heap or CPU traversal.
void treeVertex(uint face,uint species,float seed,float u,float v,float height,
                out float3 p,out float3 n,out float2 uv,out uint material){
    bool needle=species==0, palm=species==5, fan=species==7;
    float phase=seed*6.2831853, t=v*.5+.5;
    float trunkRadius=(.011+.008*frac(seed*43))*(palm?1.38:1.);
    material=Bark;
    uv=float2(u*.5+.5,1-t);
    uint sides=needle?6:8;
    if(species<2 && face>=firstBough(species)){
        treeBough(face-firstBough(species),species,seed,u,t,p,n,uv,material);
    }else if(face<3*sides){
        // Three tapered sections with a flared foot.
        uint ring=face/sides+(v>0);
        float y=ring==0?-.08:ring==1?.055:ring==2?.37:needle?.98:.84;
        float r=trunkRadius*(ring==0?2.4:ring==1?1.2:ring==2?.78:.11);
        uint edge=face%sides+(u>0);
        float stepAngle=6.2831853/sides;
        p=plantAxis(y,seed)+r*radialPlant(phase+(edge%sides)*stepAngle);
        n=radialPlant(phase+(face%sides+.5)*stepAngle);
        uv=height*float2(edge*trunkRadius*stepAngle,y);
    }else if(face<(needle?24:36)){
        // Three asymmetrical buttresses. The distal ends disappear into the soil.
        if(needle)face=24+((face-18)/2)*4+face%2;
        float part=frac(seed*29+floor(face*.25)*.71);
        float3 axis=radialPlant(phase+(face/4)*2.0943951+part*.63);
        float3 side=float3(axis.z,0,-axis.x);
        float signSide=face%2==0?1:-1;
        float ridge=u>0?1:0;
        float reach=(palm?.142:.082)*(.57+.66*part);
        float s=needle?t:(face/2%2+t)*.5;
        float y=lerp(-.053,lerp(palm?.147:.051,-.019,s*(2-s)),ridge);
        float width=signSide*trunkRadius*(1-ridge)*(1-.72*s);
        p=axis*lerp(.003,reach,s)+side*(width+part*.017*sin(s*3.14))+float3(0,y,0);
        n=normalize(side*signSide+float3(0,.55,0)+axis*.32);
        uv=height*float2(s*reach,y);
    }else{
        // Four woody limbs, each with three solid sides. The same
        // endpoints seed four groups of twelve leaves or sprays.
        if(needle)face+=12;
        bool wood=face<48;
        uint limb=wood?(face-36)/3:(face-48)/12;
        float3 axis=radialPlant(phase+limb*1.57079633);
        float3 side=float3(axis.z,0,-axis.x);
        float y=(needle?.21:.29)+.068*limb+.12*frac(seed*31+limb*.33);
        float3 start=plantAxis(y,seed);
        float spread=.64+.63*frac(seed*17+limb*.61);
        float3 end=plantAxis(needle?y+.022:.62+.043*limb+.09*spread,seed)+axis*spread*(needle?.15:palm?.11:.173);
        if(needle){
            // Grow the four woody spars inside real boughs rather than
            // letting them protrude through the gaps between sprays.
            uint b=6+limb*6;
            float3 direction;
            float2 unusedUV;
            uint unusedMaterial;
            treeBough(b,0,seed,0,0,start,direction,unusedUV,unusedMaterial);
            treeBough(b,0,seed,0,.74,end,direction,unusedUV,unusedMaterial);
            side=normalize(float3(end.z-start.z,0,start.x-end.x));
        }
        if(wood){
            float a=(face%3+(u>0))*2.0943951;
            float3 up=normalize(cross(side,end-start));
            p=lerp(start,end,t)+(side*cos(a)+up*sin(a))*trunkRadius*lerp(.56,.10,t);
            n=normalize(side*cos((face%3+.5)*2.0943951)+up*sin((face%3+.5)*2.0943951));
            uv=height*float2(u*trunkRadius,t*length(end-start));
        }else if(palm && face%12==11){
            // Long hanging stems from the major joints.
            p=end+side*(u*.0025)+float3(0,-t*(.31+.07*limb),0);
            uv=height*float2(u*.0025,t*.4);
            n=axis;
        }else{
            float a=phase+(face%12)*2.399963+limb*.73;
            float3 dir=radialPlant(a);
            float3 across=float3(dir.z,0,-dir.x);
            float rise=-.17+.034*(face%12);
            if(fan)rise=-.012+.022*(face%12);
            float vigor=.71+.41*frac(seed*37+face*.32);
            p=end+(dir*(t*(fan?.14:.244))+float3(0,rise*t,0)+across*u*(palm?.074:.125))*vigor;
            n=normalize(dir*.53+float3(0,.84,0));
            material=palm?Palm:Fan;
        }
    }
    p=bendPlant(p,seed,false)*height;
}

// The second atlas row supplies dead and living leaves. All tiles have
// the petiole or root at bottom centre. Leave a gutter for the mip chain.
float2 plantUV(uint tile,float2 uv){
    return (float2(tile%4,tile/4)+clamp(uv,.004,.996))*float2(.25,.5);
}

// Five curled leaves around a single surface anchor. Their bases inherit
// the ground slope, independently of the viewer or prevailing wind.
void litterVertex(uint face,float seed,float u,float v,float size,float2 slope,
                  out float3 p,out float3 n,out float2 uv){
    uint i=face/2;
    float t=(face%2+(v>0))*.5;
    float3 axis=radialPlant(seed*6.283185+i*2.399963);
    float3 side=float3(axis.z,0,-axis.x);
    float scale=size*(.53+.47*frac(seed*23+i*.31));
    float curl=.05+.11*frac(seed*11+i*.71);
    float3 shift=radialPlant(seed*53+i*4.17)*size*(.2+2.1*frac(seed*29+i*.43));
    p=shift+axis*(scale*t)+side*(u*scale*.225);
    p.y=dot(p.xz,slope)+.009+scale*curl*(1-abs(2*t-1));
    n=normalize(float3(-slope.x,1,-slope.y)+axis*(face%2==0?-curl:curl));
    uv=float2(u*.5+.5,1-t);
}

// Twenty quads. Keep close leaf clusters rooted at the camera-independent
// cell point and give each a smooth arc along each of its five fronds.
void understoryVertex(uint face,uint species,float seed,float u,float v,float height,
                      out float3 p,out float3 n,out float2 uv,out uint material){
    uint index=face/4;
    float3 axis=radialPlant(seed*6.2831853+index*2.399963);
    float3 side=float3(axis.z,0,-axis.x);
    float t=(face%4+(v>0))*.25;
    float vigor=frac(seed*53+index*.371);
    float spread=.28+.14*index+.21*vigor;
    float y=t*(1.06-.16*index+.26*vigor)+.88*t*(1-t)-.09;
    material=species==6?GrassClump:species==1?(seed<.31?GrassClump:seed>.76?Nettle:Fern):
             species==5?(seed<.26?Fern:seed>.73?Nettle:TropicalLeaf):Fan;
    float width=material==Fern?.115:material==Nettle?.39:material==TropicalLeaf?.18:.19;
    if(material==GrassClump){
        // Tuck five overlapping grass fans into a small tussock.
        p=axis*(.026+.18*vigor+.10*t)+float3(0,t*(.62+.34*vigor)-.085,0)+side*(u*.72);
    }else{
        p=axis*(t*spread)+float3(0,y,0)+side*(u*width*lerp(.38,1,saturate(t*3))+.09*t*t*(vigor-.5));
    }
    n=normalize(axis*(.16*index-1.06-.88*(1-2*t))+float3(0,spread,0));
    uv=float2(u*.5+.5,1-t);
    p=bendPlant(p,seed,true)*height;
}

// Shared depth/color silhouettes. No alpha lookup for the woody surfaces.
float4 samplePlant(uint material,float2 uv){
    if(material==Bark)return 1;
    if(material==Spruce || material==LeafCluster){
        float tile=material==Spruce?0:2;
        // Retain small cutouts at oblique angles, especially when looking up.
        float4 branch=foliage.Sample(anisotropicS,(clamp(uv,.012,.988)+float2(tile,0))*float2(.25,.5));
        if(material==LeafCluster)branch.rgb*=float3(.27,.51,.17);
        return branch;
    }
    if(material>=Fern)return foliage.Sample(linearS,plantUV(3+material-Fern,uv));
    // Large tapered leaves with a raised midrib and paired secondary veins.
    float x=abs(2*uv.x-1);
    float t=1-uv.y;
    float width=saturate(4*t*(1-t));
    float veins=frac(t*16-x*1.65);
    float ridge=1-smoothstep(.008,.045,x);
    float cut=material==Palm?.21*smoothstep(.78,.99,veins):.09*sin(t*25);
    float alpha=step(x,width*(1-cut)+.016);
    float3 base=material==Palm?float3(.042,.136,.025):float3(.215,.029,.107);
    float vein=smoothstep(.72,.96,veins);
    return float4(base*(.67+.36*t+.55*ridge+.19*vein+.22*(1-x)),alpha);
}

float3 barkColor(float2 uv,float seed,float d){
    // Bark coordinates in metres. Drop the narrow furrows first.
    float2 q=uv*float2(20,4)+seed*33;
    q.x+=.43*sin(q.y)+.19*sin(q.y*3.7);
    float ridges=plantNoise(q);
    float grain=.37*(plantNoise(q*float2(3.3,5.2))-.5);
    grain+=.85*(ridges-.5);
    float3 bark=lerp(float3(.066,.043,.027),float3(.177,.124,.076),seed);
    return bark*(1+grain*(1-smoothstep(7,32,d)));
}
