// Static lighting on the two pressure habitats. The paired texture stores
// hemispherical occlusion and visibility-weighted area-light irradiance.
float3 stationFinish(float3 lit,float3 base,float3 p,float3 N,float3 eye,float2 uv,float fp,float tag){
 bool luna=patch.z==2;
 float2 bake=0;
 if(uv.x!=0 && uv.y>0){
    uint slot=(uint)bodies[3].w+95;
    bake=paint[NonUniformResourceIndex(slot)].SampleLevel(linearS,abs(uv),0).rg;
 }
 float occlusion=1-saturate(bake.r*1.48);
 float access=lerp(.14,1,occlusion*occlusion);
 float light=bake.g;
 float3 lamp=luna?float3(.79,.91,1):float3(1,.72,.41);
 float3 ambient=luna?float3(.69,.78,.87):float3(.83,.81,.8);
 // Preserve illuminated edges while allowing a darker contact core.
 float3 color=lit*lerp(ambient,1,.39)*lerp(.36,1,access);
 color+=lamp*base*light*(luna?.52:.46)*(.22+.78*access);
 float3 axis=abs(N);
 float2 pos=axis.z>.72?p.xy:float2(axis.x>axis.y?p.y:p.x,p.z);
 float gloss=pow(1-saturate(abs(dot(eye,N))),4);
 float metal=saturate((base.b-base.r+.015)*8);
 float fleck=0;
 if(fp<.08){
    fleck=soilDetail(pos*14,fp*7800);
    color*=1+fleck*(luna?.21:.105);
 }
 if(luna){
    bool floorPanel=N.z>.96 && p.z<15 && abs(p.z-.16-4*round((p.z-.16)/4))<.024;
    bool deck=N.z>.96 && abs(p.x+110)<30 && abs(p.y-95)<24 && abs(p.z)<.022;
    // Recessed gasket, burnished lip and paired countersunk fasteners.
    if(floorPanel || deck){
       float2 size=deck?float2(3,3):float2(1.2,1.8);
       float2 cell=frac((pos+float2(.07,.25))/size);
       float2 edge=min(cell,1-cell)*size;
       float d=min(edge.x,edge.y);
       float aa=clamp(fp*.63,.0008,.09);
       float mask=1-smoothstep(.025,.082,fp);
       float groove=1-smoothstep(.004-aa,.004+aa,d);
       float lip=1-smoothstep(.002,.003+aa,abs(d-.009));
       float r=length(edge-.044);
       float bolt=1-smoothstep(.012-aa,.012+aa,r);
       color*=1+mask*(.24*lip-.73*groove-.64*bolt);
       color+=mask*bolt*.027*(1-smoothstep(.004,.009,r));
       if(deck)color*=1+.46*soilDetail(pos*.75,fp*380);
    }
    float sheen=metal*(.011+.115*gloss)*(.26+light)*access;
    color+=sheen*float3(.82,.92,1);
 }else if(tag< -15.5){
    // Sealed boards. Offset end joints and grain along the length.
    float board=floor(pos.x*5.8);
    float2 wood=float2(pos.x*9,pos.y*.56+board*9);
    float fibers=soilDetail(wood,fp*4210);
    float endJoint=abs(frac((pos.y+board*1.47)/2.8)-.5);
    float end=(1-smoothstep(.001,.002+fp*.31,endJoint))*(1-smoothstep(.008,.031,fp));
    color*=1+.47*fibers-.36*end;
    color+=gloss*float3(.087,.057,.033)*access*(.18+light);
 }else if(tag> -14.5){
    // Fine basket weave only on the teal upholstery.
    if(base.g>base.r*1.6 && base.g>.29 && fp<.008){
        float2 thread=sin(pos*float2(1050,1130));
        color*=1+.138*thread.x*thread.y*(1-smoothstep(.001,.004,fp));
    }
    color+=gloss*.031*access*(.2+light);
 }
 // Filtered microrelief from local material coordinates. GGX sunlight
 // is restricted to open surfaces and attenuated in occluded recesses.
 if(uv.x<0){
    float field=soilDetail(pos*.72,fp*380);
    float drag=soilDetail(pos*float2(8,axis.z>.7?3:.67),fp*3900);
    float low=exp(-max(0,p.z)*1.3);
    float cover=saturate(.09+.32*saturate(N.z)+.35*low+.46*field+.38*drag+.21*bake.r);
    float3 sand=luna?float3(.36,.35,.34):float3(.63,.282,.126);
    float luma=dot(color,float3(.25,.65,.1));
    color=lerp(color,sand*(luma*1.91),cover*.72);
    color*=1+.24*drag+.2*field;
    float3 L=mul(float3x3(bodies[1].xyz,bodies[2].xyz,bodies[3].xyz),sun.xyz);
    float3 T=normalize(cross(N,axis.z>.8?float3(0,1,0):float3(0,0,1)));
    float3 M=normalize(N+.14*(T*fleck+cross(N,T)*drag));
    float3 H=normalize(L-eye+1.e-6);
    float nl=saturate(dot(M,L)),nv=saturate(-dot(M,eye));
    float a2=pow(clamp(.58-.23*metal+.36*cover+.21*fleck,.32,.94),4);
    float den=1+(a2-1)*pow(saturate(dot(M,H)),2);
    float vis=.5/max(.01,nv*sqrt(nl*nl*(1-a2)+a2)+nl*sqrt(nv*nv*(1-a2)+a2));
    float F=.04+.14*metal+.65*pow(1-saturate(dot(L,H)),5);
    color+=min(.37,F*vis*nl*a2/(3.14159*den*den))*access*smoothstep(.005,.13,luma)*smoothstep(0,.14,sun.y);
 }
 return color;
}

// Pressure glazing. Reflect the room lights by intersecting a reflected
// eye ray with their installation plane, independently for each eye.
float4 habitatPane(float3 p,float3 n,float3 view,float fp){
 bool moon=patch.z==2;
 bool fan=!moon && abs(length(p.xy)-15)<.15 && p.y<.1;
 if(fan)n=float3(normalize(p.xy),0);
 float3 r=reflect(view,n);
 bool room=moon?dot(view.xy,p.xy)>0:dot(view,n)>0;
 float mu=saturate(abs(dot(n,view)));
 float f=.028+.972*pow(1-mu,5);
 float2 st=float2(moon?(abs(n.x)>.5?p.y:p.x):p.x+.61*p.y,p.z);
 float smear=soilDetail(st*float2(13,2),fp*640);
 float z0=moon?floor((p.z-.16)/4)*4+.16:(p.z>5.14?5.14:.14);
 float h=p.z-z0;
 float edge=moon?min(min(h-.8,3.28-h),abs(frac(st.x/3+.5)-.5)*3):min(h-.55,4.62-h);
 float sill=(moon||fan)?exp(-max(0,edge)*16):0;
 float dust=saturate(.025+.11*smear+.41*sill);
 float day=smoothstep(-.09,.14,sun.y);
 float3 ground=moon?float3(.19,.18,.18):float3(.39,.17,.08);
 float3 skyTint=moon?float3(.001,.002,.005):lerp(float3(.76,.46,.28),float3(.27,.18,.14),saturate(r.z));
 float3 env=lerp(ground,skyTint,smoothstep(-.04,.04,r.z))*day;
 if(room){
    env=moon?float3(.064,.081,.097):float3(.17,.105,.064);
    if(r.z>.025 && (moon||fan)){
       float t=((moon?3.61:4.38)-h)/r.z;
       float2 q=p.xy+t*r.xy;
       float radialDist=length(q);
       float d=moon?abs(max(abs(q.x),abs(q.y))-11.42):
             abs(cos(17*atan2(q.y,q.x+.00001)))*radialDist/17;
       float width=clamp(fp*(1+t*.14)+.012,.012,.38);
       float hit=saturate(.5+(.036-d)/width)*min(1,.075/width);
       if(t>0 && (moon || (q.y<0 && radialDist>2 && radialDist<13.9)))
          env+=hit*(moon?float3(.94,1.1,1.24):float3(1.8,1.32,.78));
    }
 }else{
    float3 sunDir=mul(float3x3(bodies[1].xyz,bodies[2].xyz,bodies[3].xyz),sun.xyz);
    env+=day*4*exp(-900*dot(r-sunDir,r-sunDir));
 }
 // Two coated interfaces, plus a longer optical path at oblique angles.
 float alpha=2*f/(1+f)+dust*.42+.012/max(.4,mu);
 env=lerp(env*float3(.84,.97,1),ground*(day+.12),dust);
 return float4(display(env).rgb,min(.82,alpha));
}
