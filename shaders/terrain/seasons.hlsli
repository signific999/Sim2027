// Earth only. Geographic longitude/latitude in degrees and graded elevation
// in MSL metres. GPU::seasonBase follows the fixture banks.
static const uint seasonBase=913092;
// Keep headroom for direct sun in the fixed-exposure renderer.
static const float3 snowTint=float3(.435,.49,.55);
float seasonWeight(float2 ll){
 if(lighting[seasonBase+2].y==0)return 0;
 float4 area=lighting[seasonBase+1];
 if(area.z<=0)return 1;
 // Half-angle distance avoids cancellation near the centre and wraps at 180.
 float2 delta=ll-area.xy;
 delta.x-=360*round(delta.x/360);
 float2 h=sin(radians(delta)*.5);
 float a=h.y*h.y+cos(radians(ll.y))*cos(radians(area.y))*h.x*h.x;
 float km=12742*asin(sqrt(saturate(a)));
 return 1-smoothstep(area.z-area.w,area.z,km);
}
float winterPhase(float latitude){
 return lighting[seasonBase].w*sign(latitude)*smoothstep(15,35,abs(latitude));
}
float localWinter(float2 ll){
 return winterPhase(ll.y)*seasonWeight(ll);
}
float3 dormantGrass(float3 color,float winter){
 float luminance=dot(color,float3(.2126,.7152,.0722));
 return lerp(color,float3(1.2,.94,.59)*luminance,saturate(winter));
}

// x,y = snow and wetness; z = local winter; w = maximum snow after fade.
// A latitude proxy for snowline, independent of cloud presets. Apply the
// geographic fade to the coverage only, so it cannot move the snowline.
// Same chronological water-equivalent budget as DynamicWeather::History.
// Chord distances remain stable for small cells and cross the dateline.
static const uint stormBase=913123;
// Layout matches GPU::prepareClimate. A horizontal profile is independent
// of height. The moving thermal area uses an exact chord-distance mask.
static const uint thermalBase=stormBase+38;
float2 thermalUV(float2 delta){
 delta.x-=360*round(delta.x/360);
 float2 d=min(abs(delta),4.);
 float2 q=min(d*16,1.)+saturate((d-.0625)/.4375)+saturate((d-.5)/1.1875)+saturate((d-1.6875)/2.3125);
 return 4+sign(delta)*q;
}
float4 thermalLookup(uint first,float2 f){
 return lerp(lerp(lighting[first],lighting[first+2],f.x),
             lerp(lighting[first+18],lighting[first+20],f.x),f.y);
}
// Reuse precipitation, storm tracks and climate lookups for the four
// material balances. Deck and vegetation passes consume only one lane.
struct PavingState { float2 asphalt,concrete,runway; };
float2 stormSurface(float2 ll,float elevation,float4 cell,bool bridge,bool thermal,out PavingState paving){
 float2 a=radians(ll);
 float3 p=float3(cos(a.y)*cos(a.x),cos(a.y)*sin(a.x),sin(a.y));
 float4 air=lighting[stormBase+1];
 float4 snow=0,water=0;
 float4 grid=lighting[thermalBase];
 float2 uv=thermalUV(ll-grid.xy);
 uint2 tile=min((uint2)uv,7u);
 float2 blend=uv-tile;
 float pool=saturate((grid.z-elevation)/600.);
 float4 anomaly=lighting[thermalBase+1];
 [loop]for(int i=0;i<(int)cell.x;i++){
    float4 origin=lighting[stormBase+2+3*i],v=lighting[stormBase+3+3*i];
    float2 duration=lighting[stormBase+4+3*i].xy;
    float amount=origin.w,arrival=0,departure=1;
    [branch]if(cell.y>0){
        float3 d=p-origin.xyz;
        float t=dot(d,v.xyz)/max(1e-18,dot(v.xyz,v.xyz));
        float km=6371*length(d-v.xyz*t);
        float reach=sqrt(max(0,cell.y*cell.y-km*km))/max(.000001,duration.y);
        arrival=saturate(t-reach);departure=saturate(t+reach);
        amount*=smoothstep(0,cell.z,cell.y-km)*(departure-arrival);
    }
    float phase=(v.w-elevation)*air.x*.001;
    float4 temperature=phase;
    if(thermal){
       uint band=thermalBase+2+i*163;
       uint first=band+1+2*(tile.y*9+tile.x);
       float4 layer=thermalLookup(first,blend);
       float4 front=lighting[band];
       float weight=1;
       if(anomaly.x>0)weight=smoothstep(0,anomaly.y,anomaly.x-6371*length(p-front.xyz));
       float ambient=layer.x+front.w*weight-layer.y*pool-air.x*elevation*.001;
       phase=ambient-layer.z;
       float4 offsets=thermalLookup(first+1,blend);
       temperature=ambient+float4(bridge?offsets.z:layer.w,offsets.xyw);
    }
    float frozen=smoothstep(-.5*cell.w,.5*cell.w,-phase*1000/air.x);
    snow+=amount*frozen;
    float4 thaw=min(snow,max(0,temperature)*.35*duration.x);
    snow-=thaw;
    float4 loss=duration.x/air.y;
    float liquid=amount*(1-frozen);
    if(thermal)loss*=clamp((temperature+2)/12,0,3);
    water=max(0,water-arrival*loss);
    water=clamp(water+liquid+thaw-(liquid>0?0:(departure-arrival)*loss),0,26);
    water=max(0,water-(1-departure)*loss);
 }
 // Ice retains a sheen even when liquid spray is suppressed by tire physics.
 snow=saturate(snow/3);water=saturate(water);
 paving.asphalt=float2(snow.y,water.y);
 paving.concrete=float2(snow.z,water.z);
 paving.runway=float2(snow.w,water.w);
 return float2(snow.x,water.x);
}
float4 seasonalSurface(float2 ll,float height,bool bridge,out PavingState paving){
 paving=(PavingState)0;
 float influence=seasonWeight(ll);
 if(influence<=0)return 0;
 float4 settings=lighting[seasonBase];
 float winter=winterPhase(ll.y);
 // Positive width selects calendar mode, negative selects a fixed line.
 float4 cell=lighting[stormBase];
 [branch]if(cell.x>0){
    float2 state;
    [branch]if(lighting[thermalBase].w>0)state=stormSurface(ll,height,cell,bridge,true,paving);
    else{
       PavingState unused;
       state=stormSurface(ll,height,cell,false,false,unused);
       paving.asphalt=paving.concrete=paving.runway=state;
    }
    return float4(state,winter,state.x);
 }
 float signedWidth=lighting[seasonBase+2].x;
 float lineM=signedWidth>0?
    settings.x-105*max(abs(ll.y)-20,0)-lerp(1450,880,saturate(winter))*winter:settings.x;
 float halfBandM=.5*abs(signedWidth);
 float snow=settings.y*smoothstep(-halfBandM,halfBandM,height-lineM);
 paving.asphalt=paving.concrete=paving.runway=influence*float2(snow,settings.z);
 return influence*float4(snow,settings.z,winter,settings.y);
}
float4 seasonalSurface(float2 ll,float height){
 PavingState unused;
 return seasonalSurface(ll,height,false,unused);
}
float2 surfaceConditions(float2 ll,float height){
 PavingState unused;
 return seasonalSurface(ll,height,true,unused).xy;
}

// Maximum linear diffuse loss, applied before blending paint and snow.
static const float wetAsphalt=.70,wetConcrete=.45,wetPaint=.25,wetGravel=.50,wetDirt=.55;
float wetDiffuse(float wetness,float loss){
 return 1-loss*wetness*(1+.55*(1-wetness));
}
float frost(float2 p);
float2 seasonGround(float2 ll,float height,float3 up,float3 normal,float footprintM,inout float3 color,out PavingState paving){
 float4 state=seasonalSurface(ll,height,false,paving);
 float green=smoothstep(.01,.33,(color.g-max(color.r,color.b))/max(.01,color.g));
 color=dormantGrass(color,state.z*green);
 color*=1-.33*state.y;
 [branch]if(state.x>0){
   // Project the pole onto the tangent plane. Pole-facing slopes hold snow longer.
   float3 pole=float3(0,sin(radians(geo.y)),cos(radians(geo.y)));
   float aspect=dot(normal,pole-up*dot(up,pole))*sign(ll.y);
   float retention=smoothstep(.48,.88,dot(normal,up));
   // Stable mottling on a spherical projection with no dateline seam.
   float2 rad=radians(ll);
   float2 p=cos(rad.y)*float2(sin(rad.x),cos(rad.x))+sin(rad.y)*float2(.47,-.82);
   float variation=(frost(p*16000)-.5)*(1-smoothstep(100,400,footprintM));
   if(footprintM<45)
     variation+=.52*(frost(p*140000)-.5)*(1-smoothstep(9,45,footprintM));
   float fraction=state.x/max(.00001,state.w);
   float breakup=(variation+.65*aspect)*4*fraction*(1-fraction);
   float cover=retention*state.w*saturate(fraction+breakup);
   // Retain some of the imagery's luminance texture even under full cover.
   float relief=saturate(dot(color,float3(.21,.72,.07))*2.5);
   float3 snow=snowTint*(.84+.19*relief+.14*variation);
   color=lerp(color,snow,cover);
 }
 return state.xy;
}
