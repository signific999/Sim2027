// t75: MODIS cloud mosaic. t76: monthly sampled cloud fraction.
Texture2D<float> cloudMosaic:register(t75);
Texture2DArray<float> cloudClimate:register(t76);
float2 weatherUV(float3 unit){
 return float2(.5+atan2(unit.y,unit.x)/(2*pi),.5-asin(clamp(unit.z,-1.,1.))/pi);
}
// Linear Black Marble radiance. Broaden the footprint with altitude and
// fade before the upper decks. Heights are metres above sea level.
float3 cityUplight(float2 uv,float altitude){
 float km=max(0.,altitude)*.001;
 float radiance=nightMap.SampleLevel(linearS,float2(frac(uv.x),uv.y),.85+.32*km);
 return float3(1,.65,.40)*radiance*(1-smoothstep(1.,8.,km))/(1+.18*km);
}
float3 cloudUplight(float3 unit,float altitude,float solar){
 return cityUplight(weatherUV(unit),altitude)*(.018*(1-smoothstep(-.16,-.025,solar)));
}
// The override follows the ground position even when the observer is in orbit.
float naturalWeight(float3 unit){
 float4 anchor=lighting[cloudIndex+2], settings=lighting[cloudIndex+3];
 if(anchor.w!=1)return anchor.w*.5;
 float km=12742000*asin(saturate(.5*length(unit-anchor.xyz)));
 float f=saturate((km-settings.x)/settings.y);
 if(f>0 && f<1)f+=f*(1-f)*1.4*(cloudNoise(unit*63)-.5);
 return smoothstep(0.,1.,f);
}
// Return main coverage, marine deck, cirrus and convective potential.
// The observed monthly field remains fixed to geography. The synoptic
// mosaic moves and deforms continuously, independently of camera position.
float4 weatherField(float3 unit,float nat,float mip){
 float manual=lighting[cloudIndex].z;
 [branch]if(nat<=0)return float4(manual,0,0,0);
 float4 phase=lighting[cloudIndex+4];
 float2 uv=weatherUV(unit);
 float month=lighting[cloudIndex+3].z;
 float climate=.58;
 if(month>=0){
    float n=floor(month);
    float from=cloudClimate.SampleLevel(linearS,float3(uv,n),0);
    float to=cloudClimate.SampleLevel(linearS,float3(uv,n==11?0:n+1),0);
    climate=lerp(from,to,frac(month));
 }
 float latitude=abs(unit.z);
 float poles=1-smoothstep(.955,1.,latitude);
 float2 warp=float2(cloudNoise(unit*5.2+phase.yzz),cloudNoise(unit*6.4+phase.zzy))-.5;
 float trade=cos(unit.z*7.4);
 float2 flow=float2(phase.x+.039*phase.y*trade,.028*phase.z*trade)+warp*float2(.062,.045);
 // Latitude-dependent flow and a rotating displacement around
 // synoptic cells. Use a periodic longitude basis across the dateline.
 float2 advected=float2(uv.x+flow.x,saturate(uv.y+poles*flow.y));
 float front=cloudMosaic.SampleLevel(linearS,advected,mip);
 float bank=cloudMosaic.SampleLevel(linearS,advected,max(3.,mip));
 float wet=lerp(climate,front*.67+bank*.33,poles);
 float broad=cloudNoise(unit*32+lighting[cloudIndex+5].xyx);
 float primary=saturate(.025+.73*wet+.38*(climate-.4)+.22*(broad-.5));
 float tropical=1-smoothstep(.22,.65,latitude);
 float tower=smoothstep(.51,.86,primary)*(.24+.76*tropical);
 float cirrus=saturate(.7*front+.25*bank+.25*(broad-.4));
 float marine=0;
 [branch]if(lighting[cloudIndex+3].w>0){
    float sea=1-smoothstep(0.,120.,baseDEM.SampleLevel(linearS,uv,0)*32767.);
    marine=sea*smoothstep(.22,.72,primary)*(.4+.6*latitude);
 }
 return lerp(float4(manual,0,0,0),float4(primary,marine,cirrus,tower),nat);
}
float3 regionalProperties(float3 p){
 float3 u=normalize(p);
 float nat=naturalWeight(u);
 return float3(weatherField(u,nat,1).x,lerp(lighting[cloudIndex+1].z,1.,nat),nat);
}
float fieldCoverage(float3 p){
 if(lighting[cloudIndex+2].w==0)return lighting[cloudIndex].z;
 float3 u=normalize(p);
 return weatherField(u,naturalWeight(u),1).x;
}
// The march must include both decks. A single distant weather lookup
// can otherwise move the entire near field outside the local layer.
float2 marchBounds(){
 float2 custom=lighting[cloudIndex].xy;
 float mode=lighting[cloudIndex+2].w;
 if(mode==0)return custom;
 if(mode==2)return float2(3000,5000);
 return float2(min(custom.x,3000.),max(custom.y,5000.));
}
// Only the orbital sheet uses a single representative point.
float2 mainHeights(float3 ray){
 float4 layer=lighting[cloudIndex];
 if(lighting[cloudIndex+2].w==0)return layer.xy;
 float2 ref=cloudRange(ray,float2(3000,5000));
 float3 u=normalize(cloudFixed(float3(0,6371000+geo.z,0)+ray*(ref.x+.4*ref.y)));
 return lerp(layer.xy,float2(3000,5000),naturalWeight(u));
}
// Both detailed cells and the distant deck see the same twilight spectrum.
float3 cloudDeckTint(float elevation){
 return lerp(float3(1,.42,.2),float3(.94,.97,1),smoothstep(-.015,.28,elevation));
}
struct WeatherSlice {float t;float4 value;};
WeatherSlice sheet(float3 ray,float2 bounds,int kind,float mip,float limit){
 WeatherSlice s;
 float2 path=cloudRange(ray,bounds);
 s.t=path.x+.45*path.y;
 s.value=0;
 if(path.y<=0 || path.x>=limit)return s;
 float3 pointAt=cloudFixed(float3(0,6371000+geo.z,0)+ray*s.t);
 float3 u=normalize(pointAt);
 float nat=naturalWeight(u);
 if(nat<=0 && kind!=0)return s;
 float4 field=weatherField(u,nat,mip);
 float3 q=cloudOrigin()+cloudFixed(ray*s.t+eyeOffset());
 float fine=1-smoothstep(45000,180000,s.t);
 float pattern=cloudNoise(q/7000);
 float a=0;
 if(kind==0){
    float c=field.x;
    // At planetary scale filter the same banks before filtering individual cells.
    float bank=cloudBank(q,c);
    float detail=1-smoothstep(900000.,6000000.,s.t);
    float width=lerp(.23,.11,detail);
    float field=.56*c-.305+bank+detail*(.32*(cloudNoise(q/3600)-.5)+.11*(pattern-.5));
    a=smoothstep(-width,width,field);
    a=1-pow(max(1e-6,1-a),lerp(lighting[cloudIndex+1].z,1,nat));
    if(c<=0)a=0;
 }else if(kind==1){
    a=field.y*smoothstep(.12,.69,lerp(.55,pattern,fine))*.88;
 }else if(kind==2){
    float3 drifted=q+12000*(cloudNoise(q/31000)-.5);
    float wisps=cloudNoise(drifted/float3(34000,7300,8400));
    wisps=lerp(.54,wisps,1-smoothstep(55000,140000,s.t));
    a=field.z*lerp(.31,.54*smoothstep(.22,.78,wisps),fine);
 }else{
    a=field.w*lerp(.85,smoothstep(.26,.68,pattern),fine);
 }
 // Let distant sheets merge into the aerial haze near the horizon.
 if(kind!=0)a*=1-.88*smoothstep(35000,125000,s.t)*(1-smoothstep(12000,55000,geo.z));
 // Fade when traversing thin layers at their boundaries.
 a*=smoothstep(0.,.45*(bounds.y-bounds.x),path.y);
 float elevation=dot(u,cloudFixed(sun.xyz));
 float space=smoothstep(15000,60000,geo.z);
 float day=smoothstep(lerp(-.07,-.035,space),.15,elevation);
 a=lerp(a,1-(1-a)*(1-a),space*(1-day));
 float light=lerp(.009*(1-space),.38+.57*saturate(elevation*1.55),day);
 float3 color=cloudDeckTint(elevation)*light*(kind==1?.76:kind==3?1.08:.96);
 color*=.82+.28*pattern;
 if(kind==0 || kind==1)color*=1-.14*field.z*lighting[cloudIndex+3].w;
 [branch]if(kind==1 && lighting[airBase+7].z>0 && elevation<-.025 && a>0){
    float underside=smoothstep(-.15,.15,dot(u,cloudFixed(ray)));
    color+=cloudUplight(u,lerp(bounds.x,bounds.y,.45),elevation)*lerp(.08,.8,underside);
 }
 if(orbitMode()!=1)color=lerp(color,float3(.56,.69,.86)*(.012+.988*day),
    (1-exp2(-s.t/36500))*saturate(1-geo.z/15500));
 a*=saturate((limit-path.x)/max(1.,path.y));
 s.value=cloudAir(float4(color*a,a),ray,s.t);
 return s;
}
float4 overCloud(float4 front,float4 back){return front+(1-front.a)*back;}
void addSheet(inout float4 result,WeatherSlice s,float middle){
 result=s.t<middle?overCloud(s.value,result):overCloud(result,s.value);
}
