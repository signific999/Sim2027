// Tileable scan pairs, slice-major: albedo / AO and tangent XY / roughness / height.
Texture2DArray<float4> groundScans:register(t100);

bool hasGroundScans(){
    uint w,h,layers;
    groundScans.GetDimensions(w,h,layers);
    return w>1;
}

// A single filtered pair for surfaces with their own large-scale geology.
// Keep the native albedo and use the scan only for grain and microrelief.
void mineralGrain(inout float3 color,inout float3 n,float2 metres,float range,
                  float strength,float3 east,float3 north){
    float2 dx=ddx(metres),dy=ddy(metres);
    float amount=strength*(1-smoothstep(12.,36.,range))*
                 (1-smoothstep(.018,.105,max(length(dx),length(dy))));
    [branch]if(amount>0 && hasGroundScans()){
        float2 scale=float2(.375,-.375);
        float4 rock=groundScans.SampleGrad(repeatWater,float3(metres*scale,2),dx*scale,dy*scale);
        float4 relief=groundScans.SampleGrad(repeatWater,float3(metres*scale,5),dx*scale,dy*scale);
        float grain=dot(rock.rgb*rock.rgb,float3(.24,.65,.11));
        color*=lerp(1.,clamp(1+3.6*(grain-.224),.45,1.65)*lerp(.64,1.06,rock.a),amount);
        float2 slope=(relief.xy*2-1)*amount*(1.24-.42*relief.z);
        n=normalize(n+east*slope.x+north*slope.y);
    }
}

void siteGrain(Vertex i,inout float3 color,inout float3 n,float strength){
    // Reduce the moving page origin before adding local metres. A 128 m
    // wrap is 48 full repeat cycles, including across negative coordinates.
    float2 p=i.local+(roamingSurface()?fmod(patch.xy,128.):float2(0,0));
    mineralGrain(color,n,p,length(i.pos),lighting[2].z>0 && i.recess==0?strength:0.,
                 float3(1,0,0),float3(0,0,1));
}

// Integer cycles per 64 grid cells keep phase continuous across longitude
// wrapping, eye offsets and origin changes. Coordinates are east and north.
float2 floorCells(float2 deltaLL){
    return float2(int2(geo.xy*16384)&63)+deltaLL*16384.;
}

void scannedFloor(inout float3 base,inout float3 normal,float3 east,float3 north,
                  float2 p,float2 dx,float2 dy,uint layer,float amount){
    float2 uv=p*float2(1,-1);
    dx.y=-dx.y;dy.y=-dy.y;
    float4 color=groundScans.SampleGrad(repeatWater,float3(uv,layer),dx,dy);
    float4 bump=groundScans.SampleGrad(repeatWater,float3(uv,layer+3),dx,dy);
    // Two different scales and headings. Offset the blend by relief so
    // stones and leaves stay intact where neighbouring patches interlock.
    float2x2 turn=float2x2(.75,-.5,.5,.75);
    float2 q=mul(turn,uv)+float2(.32,.71);
    float second=layer==0?1:layer;
    float4 other=groundScans.SampleGrad(repeatWater,float3(q,second),mul(turn,dx),mul(turn,dy));
    float4 relief=groundScans.SampleGrad(repeatWater,float3(q,second+3),mul(turn,dx),mul(turn,dy));
    float blend=smoothstep(-.43,.43,sin(dot(p,float2(.785398,.392699)))-(layer==0?.35:0)+
                    .64*sin(dot(p,float2(-.392699,1.570796)))+1.6*(relief.w-bump.w));
    float2 slope=lerp(bump.xy*2-1,mul(turn,relief.xy*2-1)*1.1094,blend);
    color=lerp(color,other,blend);
    float rough=lerp(bump.z,relief.z,blend);
    float3 paint=color.rgb*color.rgb;
    if(layer==2){
        // Preserve regional mineral colour and survey-scale relief.
        float grain=dot(paint,float3(.24,.65,.11));
        paint=base*clamp(1+4.4*(grain-.224),.32,1.8);
    }else{
        paint*=layer==0?float3(.30,.33,.31):float3(.31,.46,.39);
        paint*=clamp(.76+dot(base,float3(.7,2.,.3)),.77,1.28);
    }
    base=lerp(base,paint*lerp(.5,1.08,color.a),amount);
    normal=normalize(normal+(east*slope.x+north*slope.y)*(amount*(1.45-.5*rough)));
}
