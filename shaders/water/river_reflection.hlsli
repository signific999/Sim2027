// Approximate the radiance along a reflected ray. The shared valley map
// resolves distant slopes but misses narrow banks and tree crowns entirely.
// Project two canopy heights onto the RIV1 shore field. Both eyes sample
// the same world positions, with no screen history or extra scene pass.
float riverBankCover(float2 grid,float shoreRadius){
 float2 edge=min(grid,2047.-grid);
 float valid=smoothstep(0.,4.,min(edge.x,edge.y));
 float2 post=clamp(grid,0.,2047.)+.5+float2(2048,4096+int(demBounds.w)/5);
 float d=regionalDEM.SampleLevel(linearS,post*float2(1./4096,demWindow.w),0)*3276.7;
 return valid*(1-smoothstep(-shoreRadius,shoreRadius,d+2.));
}

float3 riverReflection(float3 skyLight,float3 receiver,float3 reflected,float2 delta,float shore,float day){
 float visible=roadSkyVisibility(receiver,reflected);
 // Soften grazing rays through the horizon, including downward wave facets.
 // Retain diffuse skylight on the distant mountains.
 float3 hills=float3(.062,.093,.113)*day+skyLight*.075;
 float3 light=lerp(hills,skyLight,visible*smoothstep(-.06,.12,reflected.y));
 float2 direction=reflected.xz/max(.14,reflected.y);
 float reach=15.*length(direction);
 [branch]if(shore<reach+6. && reach>1.){
   float2 rayLL=direction*float2(rcp(max(.15,cos(radians(geo.y)))),1.)/111320.;
   precise float2 offset=(geo.xy-riverGrid.xy)+delta;
   offset.x-=360*round(offset.x/360);
   float2 scale=riverGrid.zw*float2(1,-1);
   float shoreRadius=min(6.,1.75+.055*reach);
   float low=riverBankCover((offset+rayLL*6.)*scale,shoreRadius);
   float high=riverBankCover((offset+rayLL*15.)*scale,shoreRadius);
   // The lower probe covers narrow islands even if the upper one clears
   // them. Use the same regional photography as the vegetation pass.
   float2 probe=delta+rayLL*lerp(15.,6.,low);
   float3 page=terrainIslandPage(geo.xy+probe,probe);
   float3 bank=float3(.042,.065,.046);
   [branch]if(page.z>0){
     float3 rgb=islandPaint(page,.5);
     float leafy=smoothstep(-.005,.015,rgb.g-max(rgb.r*1.18,rgb.b*1.35));
     bank=lerp(bank,min(rgb,.22)*lerp(.7,.38,leafy),smoothstep(.003,.015,rgb.g));
   }
   float cover=lerp(high*.7,1.,low)*smoothstep(1.,4.,reach);
   light=lerp(light,day*bank,cover);
 }
 return light;
}
