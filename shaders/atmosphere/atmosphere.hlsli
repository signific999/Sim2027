// World-anchored regions. A denser overlapping region wins, so fog does
// not double in strength along a shared edge. Height integration is analytic.
Texture2D<float4> regionField:register(t94);
Texture2D<float4> airImage:register(t95);
RWTexture2D<float4> airOut:register(u8);
float layerWeight(float4 layer,float valleys,float3 field,float a,float b){
 float bottom=lerp(field.z,field.x,valleys);
 float cap=layer.y>0?layer.y:bottom+layer.z;
 return layer.x*lerp(1.,field.y,valleys)*layerFraction(.5+(cap-a)/layer.w,.5+(cap-b)/layer.w);
}
float2 poolAnchor(){
 float2 delta=geo.xy-patch.xy;
 delta.x-=360*round(delta.x/360);
 float2 cells=round(float2(patch.x+180,90-patch.y)*240);
 return .5+(delta*float2(240,-240)-frac(-cells*.25)*4)/2048;
}
float2 poolScale(){
 return float2(1/max(.04,cos(radians(geo.y))),-1)*(240./(2048*111195.));
}
float airDensity(float2 q,float a,float b){
 float edge=max(abs(q.x-.5),abs(q.y-.5));
 [branch]if(edge>=.48)return 0;
 float3 field=basinField.SampleLevel(linearS,q,0).xyz;
 float4 opt=lighting[airBase+1];
 float density=layerWeight(lighting[airBase],opt.x,field,a,b);
 [branch]if(opt.z>0){
    float4 coverage=regionField.SampleLevel(linearS,q,0);
    [unroll]for(int k=0;k<4;k++)
       density=max(density,coverage[k]*layerWeight(lighting[airBase+2+k],lighting[airBase+6][k],field,a,b));
 }
 return density*(1-smoothstep(.39,.48,edge));
}
float3 rayForAir(float2 pixel,float2 size){
 float2 uv=pixel/size;
 float2 angle=lerp(frustum.xz,frustum.yw,float2(uv.x,1-uv.y));
 return forwardAxis.xyz+rightAxis.xyz*angle.x+upAxis.xyz*angle.y;
}
float3 scatterLamps(float3 ray,float limit,float density,int quality){
 float3 sum=0;
 // Integrate only the intersected portion of finite-range lamp volumes.
 // Depth limits the shaft independently for the left and right eye.
 [loop]for(int j=0;j<(int)lighting[airBase+8].x;j++){
    uint index=(uint)lighting[airBase+9+j/4][j%4];
    float4 source=lighting[index],axis=lighting[index+1],power=lighting[index+2];
    float3 p=source.xyz-eyeOffset();
    float t=dot(p,ray);
    float half2=source.w*source.w-dot(p,p)+t*t;
    if(half2<=0)continue;
    float span=sqrt(half2);
    float lo=max(0,t-span),hi=min(limit,t+span);
    if(hi<=lo)continue;
    // Clip the sphere interval to the forward cone before integrating.
    // Uniform steps across the entire range turn a narrow spot into rings.
    if(axis.w>=0){
       float c2=axis.w*axis.w;
       float d=dot(axis.xyz,ray),e=dot(axis.xyz,p);
       float A=d*d-c2,B=c2*t-d*e,C=e*e-c2*dot(p,p);
       if(d>1e-6)lo=max(lo,e/d);
       else if(d< -1e-6)hi=min(hi,e/d);
       else if(e>0)continue;
       float disc=B*B-A*C;
       if(abs(A)<1e-6){
          if(abs(B)<1e-6){if(C<0)continue;}
          else if(B>0)lo=max(lo,-.5*C/B);
          else hi=min(hi,-.5*C/B);
       }else if(disc>0){
          // Stable quadratic roots even for a ray nearly parallel to a side.
          float q=-B-(B<0?-1:1)*sqrt(disc);
          float u=q/A,v=C/q;
          if(A<0){lo=max(lo,min(u,v));hi=min(hi,max(u,v));}
          else if(d>0)lo=max(lo,max(u,v));
          else hi=min(hi,min(u,v));
       }else if(A<0)continue;
       if(hi<=lo)continue;
    }
    // Integrate the softened inverse-square factor exactly in angular
    // coordinates. Sample the slowly varying cone edge and extinction.
    float lateral=sqrt(1+max(0,-power.w)+max(0,dot(p,p)-t*t));
    float a0=atan((lo-t)/lateral),a1=atan((hi-t)/lateral);
    int count=quality*3+3;
    float da=(a1-a0)/count;
    float amount=0;
    [loop]for(int m=0;m<count;m++){
        float d=clamp(t+lateral*tan(a0+(m+.5)*da),lo,hi);
        float3 v=ray*d-p;
        float r2=dot(v,v);
        float cone=axis.w<0?1:smoothstep(axis.w,lerp(axis.w,1,.25),dot(axis.xyz,v)*rsqrt(max(.001,r2)));
        float fall=saturate(1-r2/(source.w*source.w));
        amount+=cone*fall*fall*exp(-density*d);
    }
    sum+=power.rgb*(.12*density*da/lateral*amount);
 }
 return min(sum,5.);
}
float4 integrateAir(float3 ray,float distanceM,int quality){
 float4 opt=lighting[airBase+1],switches=lighting[airBase+7];
 if(distanceM<3)return float4(0,0,0,1);
 float3 eye=eyeOffset();
 float2 anchor=poolAnchor()+eye.xz*poolScale();
 float2 slope=ray.xz*poolScale();
 float bend=dot(ray.xz,ray.xz)/12742000.;
 float fade=(1-smoothstep(35000.,60000.,geo.z))*smoothstep(3,12,distanceM);
 float day=smoothstep(-.12,.18,sun.y);
 float mu=saturate(dot(ray,sun.xyz)),glare=pow(mu,8);
 float3 tint=opt.y==1 || opt.y==0?float3(.57,.51,.43):opt.y==4?float3(.49,.63,.81):float3(.68,.73,.78);
 float trans=1,prev=0,height=geo.z+eye.y;
 float3 result=0;
 int steps=quality==0?12:quality==1?12:quality==2?22:34;
 // Quadratic spacing resolves the foreground. From above, concentrate
 // samples instead near the far end where the ground layer is located.
 float downward=smoothstep(.025,.42,-ray.y)*smoothstep(600,3000,geo.w);
 float2 llScale=float2(poolScale().x,-poolScale().y)*(2048./240.);
 [loop]for(int i=1;i<=steps;i++){
    float f=float(i)/steps;
    float t=distanceM*lerp(f*f,f*(2-f),downward);
    float next=geo.z+eye.y+t*(ray.y+t*bend);
    float mid=.5*(prev+t);
    float density=airDensity(anchor+slope*mid,height,next)*fade;
    float optical=density*(t-prev);
    [branch]if(optical>.000001){
       float3 samplePos=eye+ray*mid;
       float occlusion=1;
       if(quality>0 && sun.y>0){
           if(switches.x>0)occlusion=ridgeVisibility(samplePos);
           if(switches.y>0 && occlusion>.01)occlusion*=cloudShadow(samplePos);
       }
       float3 hue=lerp(tint,float3(.39,.57,.81),1-exp(-mid/39000));
       float3 direct=lerp(hue,float3(.92,.46,.21),glare*(1-smoothstep(.01,.35,sun.y)));
       float3 light=direct*(.002+day*(.52+.24*glare));
       if(quality>0 && sun.y>0 && (switches.x+switches.y)>0){
          float phase=.23+.29*glare+.58*pow(mu,42);
          light+=direct*day*smoothstep(0,.055,sun.y)*(phase*occlusion-(.23+.21*glare));
       }
       [branch]if(quality>0 && switches.z>0 && sun.y<-.025){
          float2 ll=geo.xy+samplePos.xz*llScale;
          float2 uv=(ll+float2(180,-90))/float2(360,-180);
          light+=cityUplight(uv,.5*(height+next))*(.065*(1-smoothstep(-.16,-.025,sun.y)));
       }
       float absorbed=1-exp(-optical);
       result+=trans*absorbed*light;
       trans*=1-absorbed;
    }
    prev=t;height=next;
    if(trans<.002)break;
 }
 if(quality>0 && switches.w>0 && lighting[airBase+8].x>0){
    float nearHeight=geo.z+eye.y;
    float probe=min(45.,distanceM*.45);
    float fog=airDensity(anchor+slope*probe,nearHeight,nearHeight+2*probe*ray.y)*fade;
    if(fog>0)result+=scatterLamps(ray,distanceM,fog,quality);
 }
 return float4(result,trans);
}
float4 marchAir(float2 pixel,float2 size,float z,int quality){
 float3 dir=rayForAir(pixel,size);
 return integrateAir(normalize(dir),min(105000.,.08*length(dir)/max(1.e-8,z)),quality);
}
// A cloud is a separate radiance source. Only integrate the air between
// that source and the eye. Skip detached ground fog for rays entirely above it.
float4 cloudAir(float4 source,float3 ray,float distanceM){
 float w=orbitWeight();
 float table=tableWeight();
 [branch]if(table>0 && source.a>=.0001){
   float3 air=tableAir(source.rgb,source.a,ray,distanceM);
   [branch]if(table<1)air=lerp(orbitAir(source.rgb,source.a,ray,distanceM),air,table);
   source.rgb=air;
 }else if(w>0 && source.a>=.0001){
   float3 orbital=orbitAir(source.rgb,source.a,ray,distanceM);
   source.rgb=lerp(source.rgb,orbital,w);
 }
 [branch]if(source.a<.0001 || lighting[airBase+12].x==0)return source;
 float4 layer=lighting[airBase],opt=lighting[airBase+1];
 float d=min(105000.,distanceM);
 if(opt.z==0 && layer.y>0 && geo.z+eyeOffset().y+min(0.,ray.y*d)>layer.y+.5*layer.w)return source;
 float4 air=integrateAir(ray,d,(int)opt.w);
 return float4(source.rgb*air.a+source.a*air.rgb,source.a);
}
uint airStep(uint quality){return 5-quality;}
[numthreads(8,8,1)]
void csVolume(uint3 id:SV_DispatchThreadID){
 uint w,h;sceneDepth.GetDimensions(w,h);
 uint quality=(uint)lighting[airBase+1].w;
 uint stride=airStep(quality);
 uint2 p=id.xy*stride;
 if(p.x>=w || p.y>=h)return;
 p=min(p+stride/2,uint2(w,h)-1);
 airOut[id.xy]=marchAir(p+.5,float2(w,h),sceneDepth.Load(int3(p,0)),quality);
}
float4 backgroundAir(float2 pixel){
 float4 opt=lighting[airBase+1];
 [branch]if((lighting[airBase].x<=0 && opt.z==0) || frustum.x>=frustum.y)return float4(0,0,0,1);
 uint w,h;sceneDepth.GetDimensions(w,h);
 float z=sceneDepth.Load(int3(int2(pixel),0));
 float4 volume=0;
 [branch]if(opt.w==0)volume=marchAir(pixel,float2(w,h),z,0);
 else{
    // Bilateral reconstruction avoids spreading background shafts across
    // cockpit edges, signs and near silhouettes. No temporal history.
    int stride=airStep((uint)opt.w);
    float2 r=(pixel-.5-float(stride/2))/stride;
    float2 a=frac(r);
    float total=0;
    [unroll]for(int j=0;j<4;j++){
       int2 offset=int2(j%2,j/2);
       int2 index=clamp(int2(floor(r))+offset,0,(int2(w,h)-1)/stride);
       int2 p=min(index*stride+stride/2,int2(w,h)-1);
       float tap=sceneDepth.Load(int3(p,0));
       float diff=abs(z-tap)/max(.000002,max(z,tap));
       float2 b=lerp(1-a,a,float2(offset));
       float weight=b.x*b.y*saturate(1-4*diff);
       volume+=airImage.Load(int3(index,0))*weight;
       total+=weight;
    }
    if(total>.02)volume/=total;
    else volume=marchAir(pixel,float2(w,h),z,0);
 }
 return volume;
}
