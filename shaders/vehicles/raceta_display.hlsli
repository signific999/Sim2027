// Raceta display list. Six 50 x 17 tile grids, with the HUD spanning two grids.
// Each tile indexes a short ordered list of analytic primitives and SDF glyphs.
static const uint bridgeBase=treadBase+4097+512*320/4+16;
float rcGlyph(int2 p){
 p=clamp(p,0,int2(383,239));
 uint packed=asuint(lighting[bridgeBase+8+p.y*24+(p.x>>4)])[p.x/4%4];
 return float((packed>>(8*(p.x%4)))&255)-128;
}
float rcField(float2 uv){
 int2 q=(int2)floor(uv);
 float2 t=frac(uv);
 return lerp(lerp(rcGlyph(q),rcGlyph(q+int2(1,0)),t.x),
             lerp(rcGlyph(q+int2(0,1)),rcGlyph(q+1),t.x),t.y)/16.;
}
float3 rcInk(uint panel,float2 p,float aa){
 float3 ink=panel>=4?0:float3(.022,.048,.09);
 uint2 tile=uint2(clamp(p,float2(0,0),float2(1199.99,panel==4?679.99:339.99))/float2(24,20));
 uint2 span=uint2(lighting[bridgeBase+5768+850*panel+tile.y*50+tile.x].xy);
 [loop] for(uint j=span.x;j<span.y;j++){
   uint id=uint(lighting[bridgeBase+j/4][j%4]);
   float4 a=lighting[bridgeBase+id],b=lighting[bridgeBase+id+1];
   float2 v=p-a.xy;
   float d;
   if(b.x>=32){
      if(any(v<0)||any(v>=a.zw))continue;
      uint ch=(uint)b.x-32;
      float2 uv=float2((ch%16)*24,(ch/16)*40)+clamp(v/a.zw*float2(24,40)-.5,0,float2(23,39));
      d=-rcField(uv)*a.w/40.;
   }else if(b.x==0){
      float2 q=abs(v)-a.zw;
      d=max(q.x,q.y);
   }else if(b.x==1){
      d=length(v-a.zw*saturate(dot(v,a.zw)/max(.0001,dot(a.zw,a.zw))))-b.y;
   }else{
      d=length(v)-a.z;
      if(b.y>0)d=abs(d)-b.y;
   }
   uint rgb=uint(b.z);
   float3 col=float3(rgb>>16,(rgb>>8)&255,rgb&255)/255.;
   float alpha=saturate(.5-(d-(panel>=4?.5:.09)*aa)/aa)*b.w;
   ink=lerp(ink,col,alpha);
 }
 return ink;
}
float4 rcHud(float3 pos){
 float3 r=normalize(pos-eyeOffset());
 float4 basis=lighting[bridgeBase];
 float theta=atan2(dot(r,lighting[bridgeBase+3].xyz),dot(r,lighting[bridgeBase+2].xyz));
 float elevation=asin(clamp(dot(r,lighting[bridgeBase+4].xyz),-1,1));
 float2 p=float2(600+theta*1270,340-elevation*1270);
 float aa=clamp(max(length(ddx(p)),length(ddy(p))),.75,5.);
 float3 ink=0;
 if(all(p>=0)&&all(p<float2(1200,680)))ink=rcInk(4,p,aa);
 else if(lighting[bridgeBase+1].x>1 && abs(p.y-95)<16 && abs(p.x-600)>600){
   float hdg=degrees(theta)+basis.z;
   float tick=abs(frac(hdg/5+.5)-.5)*110.83;
   float h=abs(hdg-15*round(hdg/15))<.3?15:6;
   ink=float3(.27,.91,.85)*saturate(.5-max(tick-1.1,abs(p.y-95)-h)/aa);
 }
 clip(max(ink.r,max(ink.g,ink.b))-.20);
 return display(ink*ink*basis.w*lerp(.74,1.95,smoothstep(-.07,.18,sun.y)));
}
