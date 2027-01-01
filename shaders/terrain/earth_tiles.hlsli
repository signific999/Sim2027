// Every ET01 slice has a 512-pixel interior and four pixels of gutter.
// The table and its color pages are published together between frames.
Texture2DArray<float4> earthDetail : register(t73);
Texture2D<float4> earthWindows : register(t74);
float3 earthTileColor(float3 parent,float2 ll,float2 airportUV,float airportFeather){
    float2 dx=ddx(ll),dy=ddy(ll),ax=ddx(airportUV),ay=ddy(airportUV);
    int count=int(earthWindows.Load(int3(0,0,0)).x);
    // The streamer may prefetch on descent. Fade using the current view,
    // independently of prediction and the time an upload finishes.
    float altitude=geo.z/max(1.,lighting[airBase+11].w);
    [loop]for(int i=0;i<count;i++){
        float4 geoTile=earthWindows.Load(int3(0,i+1,0));
        float4 window=earthWindows.Load(int3(1,i+1,0));
        float4 info=earthWindows.Load(int3(2,i+1,0));
        bool airport=info.y>0;
        float2 pixel=(airport?airportUV*float2(16384,11264):(ll-geoTile.xy)*geoTile.zw);
        float2 p=pixel-window.xy*512;
        float2 edge=min(p,window.zw*512-p);
        if(any(edge<=0))continue;
        float2 d1=airport?ax*float2(16384,11264):dx*geoTile.zw;
        float2 d2=airport?ay*float2(16384,11264):dy*geoTile.zw;
        float lod=log2(max(1.,max(length(d1),length(d2))));
        float2 tile=floor(p/512);
        float slice=info.x+tile.y*window.z+tile.x;
        float2 uv=(p-tile*512+4)/520;
        float4 color=earthDetail.SampleLevel(linearS,float3(uv,slice),min(2.,lod));
        float fade=smoothstep(0.,64.,min(edge.x,edge.y))*(1-smoothstep(1.,2.,lod));
        fade*=1-smoothstep(.75*info.z,info.z,altitude);
        if(airport){
            float2 ramp=smoothstep(.002,lerp(.155,.032,airportFeather),min(airportUV,1-airportUV));
            fade*=ramp.x*ramp.y;
        }
        parent=lerp(parent,color.rgb,fade*color.a);
    }
    return parent;
}
