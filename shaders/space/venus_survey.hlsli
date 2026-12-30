// t23 is the active system atlas. Venus packs signed metre heights in
// rows 0..2047, one 135x85 directory at 2048 and one 128x128 tile per row.
// See planet::venus::Stereo::pack. Linear addressing avoids tile-edge bleed.
bool venusSurveyEnabled(){return lighting[221].w>0;}
float surveyWord(int column,int row){
 return round(distantEarth.Load(int3(column,row,0)).r*32767);
}
float venusBase(int2 p){
 int y=clamp(p.y,0,4095);
 return surveyWord((p.x&8191)+(y&1)*8192,y>>1)-800;
}
float venusResidual(int2 p){
 int tile=(int)surveyWord((p.y>>7)*135+(p.x>>7),2048);
 if(tile==0)return 0;
 return surveyWord((p.y&127)*128+(p.x&127),2048+tile);
}
float bilinearMetres(float4 h,float2 t){
 return lerp(lerp(h.x,h.y,t.x),lerp(h.z,h.w,t.x),t.y);
}
float2 venusStereoPixel(float2 uv){
 float2 ll=float2(frac(uv.x)-.5,.5-saturate(uv.y));
 return (ll*float2(2*pi,pi)*venusR+float2(1690078.357,-8143885.385))*float2(1,-1)/1200-.5;
}
float2 venusSurvey(float2 uv){
 float2 pt=venusStereoPixel(uv);
 float2 xy=uv*float2(8192,4096)-.5;
 int2 i=(int2)floor(xy);
 float base=bilinearMetres(float4(venusBase(i),venusBase(i+int2(1,0)),
              venusBase(i+int2(0,1)),venusBase(i+1)),frac(xy));
 float residual=0;
 [branch]if(all(pt>=0)&&all(pt<float2(17251,10773))){
    i=(int2)floor(pt);
    residual=bilinearMetres(float4(venusResidual(i),venusResidual(i+int2(1,0)),
                      venusResidual(i+int2(0,1)),venusResidual(i+1)),frac(pt));
 }
 return float2(base,residual);
}
float venusHeight(float2 uv){
 float2 h=venusSurvey(uv);
 return h.x+h.y;
}
float3 venusNormal(float2 uv,float spacing){
 float dx=spacing/(2*pi*venusR*max(.003,abs(sin(pi*uv.y))));
 float dy=spacing/(pi*venusR);
 return normalize(float3(venusHeight(uv-float2(dx,0))-venusHeight(uv+float2(dx,0)),
                   2*spacing,venusHeight(uv+float2(0,dy))-venusHeight(uv-float2(0,dy))));
}
// REG1 geographic bins and record layout match planet::appendRegions.
float regionDegree(int i,int row){
 return surveyWord(i,row)+surveyWord(i+1,row)/30000;
}
float regionPixel(int i,int row){return surveyWord(i&16383,row+(i>>14));}
// Brightness, feather weight and geological class. Void samples never
// contribute brightness. Leave uncovered locations on the global survey.
float3 regionalMaterial(float2 uv){
 int start=(int)surveyWord(16383,2048);
 if(!start)return 0;
 float2 xy=float2(frac(uv.x)*360,saturate(uv.y)*180);
 int bin=min(179,int(xy.y))*360+int(xy.x);
 int link=(int)regionPixel(bin,start),dir=start+4;
 float3 result=0;
 [loop]while(link>0){
    int i=(int)surveyWord(link,dir);
    link=(int)surveyWord(link+1,dir);
    float2 origin=float2(regionDegree(i,dir)+180,90-regionDegree(i+2,dir));
    float2 delta=xy-origin;
    if(delta.x<0)delta.x+=360;
    float2 span=float2(regionDegree(i+4,dir),regionDegree(i+6,dir));
    if(any(delta<0)||any(delta>=span))continue;
    int w=(int)surveyWord(i+8,dir),h=(int)surveyWord(i+9,dir);
    float2 p=delta/span*float2(w,h)-.5;
    float2 edge=min(p,float2(w-1,h-1)-p);
    if(any(edge<=0))continue;
    int row=(int)surveyWord(i+11,dir),k=int(p.y)*w+int(p.x);
    if(!row){
        if(lighting[221].z==11 && result.z==0)
            result.y=max(result.y,smoothstep(0,60,min(edge.x,edge.y)));
        continue;
    }
    float4 v=float4(regionPixel(k,row),regionPixel(k+1,row),regionPixel(k+w,row),regionPixel(k+w+1,row));
    float2 t=frac(p);
    float valid=bilinearMetres(step(.5,v),t);
    if(valid<.001)continue;
    float weight=smoothstep(0,min(144.,.2*min(w,h)),min(edge.x,edge.y));
    float3 candidate=float3(bilinearMetres(v,t)/(255*valid),weight*valid,surveyWord(i+10,dir));
    // Overlapping FMAP strips share the same pixels. Prefer the interior
    // sample and retain the crater recipe as it feathers into the highlands.
    if(result.z==6 && candidate.z==5){
        float crater=result.y;
        result=lerp(candidate,result,crater);
        result.y=max(candidate.y,crater);
    }else if(result.z==0 || candidate.y>result.y)result=candidate;
    if(result.y>=1)return result;
 }
 return result;
}
float3 venusDiagnostic(float2 uv,float3 n,float h){
 float2 layers=venusSurvey(uv);
 int layer=(int)lighting[221].z;
 if(layer==11){
    float3 region=regionalMaterial(uv);
    return lerp((.035+.12*saturate((h+2400)/8200)).xxx,region.z>0?float3(.04,.85,.62):float3(.96,.55,.1),region.y);
 }
 if(layer==10){
    int row=(int)surveyWord(16382,2048);
    int2 p=int2(floor((venusStereoPixel(uv)+.5)/4));
    if(!row||any(p<0)||any(p>=int2(4313,2694)))return .08.xxx;
    int id=(int)surveyWord((p.y>>5)*135+(p.x>>5),2048);
    if(!id)return .08.xxx;
    int k=(id-1)*1024+(p.y&31)*32+(p.x&31);
    float score=surveyWord(k&16383,row+(k>>14));
    return score==0?.08.xxx:lerp(float3(.87,.23,.04),float3(.05,.65,.34),score/255);
 }
 if(layer==1)return saturate((layers.x+3000)/14000).xxx;
 if(layer==2)return float3(saturate(layers.y/500),.04,saturate(-layers.y/500));
 if(layer==3)return .5+.5*n;
 if(layer==7)return float3(.12,.12,.14);
 if(layer==4){
    float2 st=uv*float2(360,180);
    float2 dist=abs(frac(st+.5)-.5);
    return float3(1-smoothstep(0,.018,min(dist.x,dist.y)),frac(st.x),frac(st.y));
 }
 if(layer==6){
    float coverage=distantMars.SampleLevel(linearS,uv,0).a;
    // Gray for missing mask or missing material pack.
    if(abs(coverage-.5)<.01)return .32;
    return coverage>.5?float3(.07,.55,.42):float3(.94,.31,.07);
 }
 // Test the height before exposure, atmospheric compositing and gamma.
 // The readback uses saturated channels so it survives display conversion.
 if(layer==99){
    float errorM=abs(h-lighting[220].x);
    return float3(errorM>=1?1:0,errorM<1?1:0,errorM<.1?1:0);
 }
 // Local field plus interpolation and any procedural displacement.
 float difference=h-layers.x-layers.y;
 return float3(saturate(difference/10),.04,saturate(-difference/10));
}
