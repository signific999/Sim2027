// Constant inputs let DXC evaluate the real geometry without a GPU.
static const float4 bodies[8]={
    (float4)0,(float4)0,(float4)0,(float4)0,(float4)0,
    float4(0,0,0,INFLUENCE),(float4)0,float4(12,0,.8,0)
};
static const float4 geo=0,sun=float4(.36,.8,-.48,0);
Texture2D<float4> foliage;
SamplerState linearS,anisotropicS;
float rand01(uint x){return .5;}
#include "terrain/flora.hlsli"

uint check():SV_Target{
    float3 p,n;
    float2 uv;
    uint m;
    treeVertex(0,1,.5,1,-1,10,p,n,uv,m);
    if(p.y>=0 || m!=Bark)return 1;
    float3 root=p;
    displacePlant(float3(1,0,0),p);
    if(any(root!=p))return 2;

    // Check both ring and vertical seams of the trunk under wind.
    treeVertex(7,1,.5,1,1,10,p,n,uv,m);
    float3 ring=p;
    treeVertex(8,1,.5,-1,-1,10,p,n,uv,m);
    if(any(abs(p-ring)>1e-5))return 3;
    treeVertex(95,7,.5,1,1,10,p,n,uv,m);
    if(p.y<6 || m!=Fan)return 4;
    treeVertex(94,5,.5,1,1,10,p,n,uv,m);
    if(m!=Palm)return 5;
    treeVertex(5,0,.5,1,1,10,p,n,uv,m);
    ring=p;
    treeVertex(6,0,.5,-1,-1,10,p,n,uv,m);
    if(any(abs(p-ring)>1e-5))return 15;
    treeVertex(87,0,.5,1,1,10,p,n,uv,m);
    if(m!=Spruce || p.y<9)return 6;
    treeVertex(87,1,.5,1,1,10,p,n,uv,m);
    if(m!=LeafCluster || p.y<9)return 12;
    float w;
    crownProfile(2,float3(0,-5,30),10,1,.5,1,1,false,p,n,uv,w);
    if(abs(uv.x/w-.5)>.0001 || abs(uv.y/w-.5)>.0001)return 13;
    if(branchCoverage(float3(0,-2,16),12)!=0 || branchCoverage(float3(0,-2,3),12)!=1)return 14;

    if(branchCoverage(float3(0,-28,0),12)!=1 || branchCoverage(float3(0,-72,0),12)!=0)return 16;
    treeVertex(36,0,.5,0,-1,10,p,n,uv,m);
    if(m!=Spruce || abs(uv.x-.5)>.0001 || uv.y!=1)return 17;
    float3 joint=p;
    treeVertex(36,0,.5,0,1,10,p,n,uv,m);
    if(length(p-joint)<1 || uv.y!=0)return 18;

    understoryVertex(0,1,.5,1,1,1,p,n,uv,m);
    float3 fold=p;
    understoryVertex(1,1,.5,1,-1,1,p,n,uv,m);
    if(m!=Fern || any(abs(p-fold)>1e-5))return 7;
    displacePlant(float3(0,12,0),p);
    displacePlant(float3(12,0,0),p);
    if(any(abs(p-fold)>1e-5))return 8;
    displacePlant(float3(1,0,0),p);
    if(INFLUENCE==0 ? any(p!=fold) : (p.x<=fold.x || p.y>=fold.y))return 9;
    if(samplePlant(Palm,float2(.5,.5)).a!=1 || samplePlant(Palm,float2(0,.05)).a!=0)return 10;
    int halfTurn=180*16384;
    if(plantLongitudeKey(halfTurn,halfTurn)!=-halfTurn ||
       plantLongitudeKey(-halfTurn-1,halfTurn)!=halfTurn-1)return 11;
    // Existing trees remain in the upper row. The new row starts at litter.
    if(any(plantUV(1,.5)!=float2(.375,.25)) ||
       any(plantUV(4,.5)!=float2(.125,.75)) ||
       any(plantUV(7,.5)!=float2(.875,.75)))return 19;
    understoryVertex(0,1,.1,1,1,1,p,n,uv,m);
    if(m!=GrassClump)return 20;
    understoryVertex(0,1,.9,1,1,1,p,n,uv,m);
    if(m!=Nettle)return 21;
    understoryVertex(0,5,.5,1,1,1,p,n,uv,m);
    if(m!=TropicalLeaf)return 22;
    // Dry leaves conform to the slope at both ends, curl at the seam
    // and have the same attachment regardless of the disturbance source.
    float2 slope=float2(.24,-.18);
    litterVertex(0,.5,1,1,.15,slope,p,n,uv);
    fold=p;
    litterVertex(1,.5,1,-1,.15,slope,p,n,uv);
    if(any(abs(p-fold)>1e-5) || p.y-dot(p.xz,slope)<=.009)return 23;
    litterVertex(1,.5,1,1,.15,slope,p,n,uv);
    if(abs(p.y-dot(p.xz,slope)-.009)>1e-5 || uv.y!=0)return 24;
    return 0;
}
