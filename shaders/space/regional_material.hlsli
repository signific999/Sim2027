float bilinearMetres(float4 h,float2 t){
 return lerp(lerp(h.x,h.y,t.x),lerp(h.z,h.w,t.x),t.y);
}
float surveyWord(int column,int row){
 return round(distantEarth.Load(int3(column,row,0)).r*32767);
}
// REG1 geographic bins and record layout match planet::appendRegions.
float regionDegree(int i,int row){
 return surveyWord(i,row)+surveyWord(i+1,row)/30000;
}
float regionPixel(int i,int row){return surveyWord(i&16383,row+(i>>14));}
// Brightness, feather weight and geological class. Void samples never
// contribute brightness. Leave uncovered locations on the global survey.
float3 regionalMaterial(float2 uv,int headerRow){
 int start=(int)surveyWord(16383,headerRow);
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
