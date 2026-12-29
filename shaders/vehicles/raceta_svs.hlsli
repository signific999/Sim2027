// Synthetic terrain is evaluated after atmospheric extinction and tone mapping.
// The first eight bridge words are shared by the two eyes. Depth is per eye.
Texture2D<float> svsDepth:register(t97);
float svsStripe(float p,float w){
    float a=max(.00001,w);
    return saturate(1.15-abs(frac(p+.5)-.5)/a)*(1-smoothstep(.06,.20,a));
}
float svsGrid(float2 p,float2 width,float spacing){
    return max(svsStripe(p.x/spacing,width.x/spacing),svsStripe(p.y/spacing,width.y/spacing));
}
float3 svsOverlay(float3 color,float2 pixel){
    const uint base=airBase+16;
    float4 mode=lighting[base+1],loc=lighting[base+5],alert=lighting[base+6],nav=lighting[base+7];
    uint w,h;svsDepth.GetDimensions(w,h);
    int2 q=int2(pixel);
    float z=svsDepth.Load(int3(q,0));
    float3 dir=rayForAir(pixel,float2(w,h));
    float3 r=normalize(dir);
    float f=dot(r,lighting[base+2].xyz),side=dot(r,lighting[base+3].xyz);
    float pitch=dot(r,lighting[base+4].xyz);
    float3 p=eyeOffset()+dir*(.08/max(z,1e-8));
    float range=length(p);
    // Geographic anchor is reduced modulo the largest common grid period on CPU.
    float2 plane=loc.xy+p.xz*nav.x;
    // Use a power-of-two coarser grid where the Mercator scale grows.
    float polar=exp2(floor(log2(nav.x)+.5));
    plane/=polar;
    float height=loc.z+p.y+nav.w*dot(p.xz,p.xz)/max(1.,2*loc.w);
    float2 width=fwidth(plane);
    float dh=fwidth(height);
    float3 n=normalize(cross(ddx(p),ddy(p))+1e-12);
    if(n.y<0)n=-n;
    // Reject sky, cockpit, HUD glyphs, nearer traffic and all non-terrain geometry.
    if(z<=0 || sceneDepth.Load(int3(q,0))!=z || f<-.148 || abs(pitch)>.35)return color;
    float border=smoothstep(-.148,-.105,f)*(1-smoothstep(.31,.35,abs(pitch)));
    float fade=mode.z*border*(1-smoothstep(mode.w*.82,mode.w,range));
    float edge=max(abs(p.x),abs(p.z));
    if(nav.w==0)fade*=1-smoothstep(nav.y*.68,nav.y,edge);
    if(fade<=0)return color;
    float ridge=0;
    [unroll]for(int i=0;i<4;i++){
        int2 off=i==0?int2(0,-1):i==1?int2(1,0):i==2?int2(-1,0):int2(0,1);
        float other=svsDepth.Load(int3(clamp(q+off,0,int2(w,h)-1),0));
        ridge=max(ridge,smoothstep(.10,.42,1-other/z));
    }
    float grid=0,fill=0,contour=0;
    if(mode.y>=2){
        float2 spacing=range<350?float2(5,20):range<1400?float2(20,100):
                       range<7000?float2(100,500):float2(500,2000);
        float cut=range<350?250:range<1400?1000:range<7000?5000:20000;
        grid=lerp(svsGrid(plane,width,spacing.x),svsGrid(plane,width,spacing.y),smoothstep(.72,1.28,range/cut));
        grid*=1-smoothstep(40000.,50000.,range);
        if(mode.y>=3){
            float fine=svsStripe(height/10,dh/10);
            float medium=svsStripe(height/50,dh/50);
            float farLine=svsStripe(height/200,dh/200);
            contour=lerp(lerp(fine,medium,smoothstep(1000,2000,range)),farLine,
                         smoothstep(7500,12500,range))*smoothstep(.005,.15,dh);
            fill=.028+.082*saturate(dot(n,float3(-.46,.75,.47)));
        }
    }
    float3 tint=float3(.055,.88,.62);
    bool wet=false;
    [branch]if(nav.z==1 && n.y>.99){
        float2 ll=geo.xy+degrees(p.xz*float2(nav.x,1)/loc.w);
        ll.x-=360*floor((ll.x+180)/360);
        float2 uv=(ll+float2(180,-90))/float2(360,-180);
        float2 delta=ll-patch.xy;
        delta.x-=360*round(delta.x/360);
        float2 detailUV=delta*float2(240,-240)/2048+.5;
        float3 column=waterColumn(ll,uv,detailUV,height-.25);
        wet=column.y>0 && abs(column.x-height)<2;
    }
    if(nav.z==3 && abs(height)<.2 && n.y>.997)wet=true;
    if(wet)tint=float3(.045,.3,.95);
    float3 ink=tint*(fill+.22*grid)+float3(.035,.58,.67)*(.31*contour)
               +float3(.12,.91,1)*(.57*ridge);
    if(alert.w>0){
        float d=length(p.xz-alert.xy);
        float zone=1-smoothstep(alert.z*.52,alert.z,d);
        float3 hazard=alert.w>=2?float3(1,.035,.012):float3(1,.43,.015);
        ink=lerp(ink,hazard*(.12+.55*ridge+.35*grid),zone);
    }
    return color+(1-saturate(color))*ink*fade;
}
