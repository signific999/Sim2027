// Site-independent lunar and Martian samples in sixteenths of a camera cell.
// Per-row longitude strides are powers of two that divide a complete turn.
// Wrap the key, not the offset. Both eyes share the centre-camera draw lists.
void populateSurface(uint3 id){
 uint level=(uint)bodies[6].z;
 uint layer=id.z;
 bool plants=layer>=3,tree=layer==3;
 uint material=(uint)bodies[2].x;
 float rate=tree?bodies[0].x:bodies[0].z;
 if(!level || rate<=0 || (!plants && !material))return;
 int pitch=(patch.z==2?2:1)*(layer==0?1:layer==1?4:layer==2?16:tree?32:4);
 float cellM=radians(1./262144.)*radius;
 float reach=pitch*cellM*(level==1?18:level==2?27:36)*bodies[2].w;
 if(geo.w>reach+10)return;
 int2 baseCell=int2(geo.xy*16384)*16;
 float2 fraction=float2(cellFraction&65535,cellFraction>>16)/4096.;
 int2 origin=baseCell+int2(fraction);
 int row=((origin.y+90*262144)/pitch+(int)id.y-40)*pitch-90*262144;
 if(row< -90*262144 || row>=90*262144)return;
 float latitude=radians((row+.5*pitch)/262144.);
 int stride=pitch*(int(1)<<min(10,(int)ceil(-log2(max(.0001,cos(latitude))))));
 const int halfTurn=180*262144;
 int col=((origin.x+halfTurn)/stride+(int)id.x-40)*stride-halfTurn;
 int keyX=col;
 if(keyX< -halfTurn)keyX+=2*halfTurn;
 if(keyX>=halfTurn)keyX-=2*halfTurn;
 uint seed=asuint(keyX)*73856093u^asuint(row)*19349663u^(layer+19)*83492791u;
 // Concentrate fragments in related 20-40 metre patches.
 uint patchKey=asuint(keyX>>7)*1973u^asuint(row>>7);
 float richness=.38+1.18*rand01(patchKey);
 float chance=layer==0?.25:layer==1?.14:layer==2?.058:tree?.84:.44;
 if(rand01(seed)>chance*rate*richness*bodies[2].y)return;
 float2 jitter=.08+.84*float2(rand01(seed+1),rand01(seed+2));
 precise float2 delta=(float2(int2(col,row)-baseCell)+float2(stride,pitch)*jitter-fraction)/262144.;
 float2 ll=(float2(keyX,row)+float2(stride,pitch)*jitter)/262144.;
 float2 a=radians(delta);
 float lat=radians(geo.y+fraction.y/262144.),dst=lat+a.y;
 float2 hs=gridSin(.5*a),sine=gridSin(a);
 float drop=2*(hs.y*hs.y+cos(lat)*cos(dst)*hs.x*hs.x);
 float2 en=float2(sine.x*cos(dst),sine.y+2*sin(lat)*cos(dst)*hs.x*hs.x);
 if(length(en)*radius>reach)return;
 if(aerialOrigin.x!=0){
    float2 site=radians(ll-aerialOrigin)*radius*float2(cos(radians(aerialOrigin.y)),1);
    if(all(abs(site)<float2(350,290)))return;
    // Match the wind-exposed loose sand patches used by the Mars
    // surface model. Keep loose dust visible between buried fragments.
    if(material==2 && !plants && all(abs(site)<3060)){
       float sand=.38+.44*sin(site.x/188+site.y/105)+.31*cos(site.y/81-site.x/127);
       float blend=1-smoothstep(2510,3060,max(abs(site.x),abs(site.y)));
       if(rand01(seed+9)<blend*smoothstep(.4,.95,sand)*.72)return;
    }
 }
 precise float2 residual=(float2(int2(keyX,row)-int2(ll*262144.))+float2(stride,pitch)*jitter)/262144.;
 // Account for fractions still represented in ll near the prime meridian.
 residual-=frac(abs(ll*262144.))*sign(ll)/262144.;
 float h=planetHeight(ll,true,residual)*32767;
 if(aerialOrigin.x!=0)h=explorationHeight(ll,h,residual);
 float3 p=float3(en.x*(radius+h),h-geo.z-(radius+h)*drop,en.y*(radius+h));
 float d=length(p);
 if(d>=reach)return;
 float size=rand01(seed+3);
 float height=(layer==0?.014+.038*size:layer==1?.048+.089*size:
               layer==2?.10+.19*size:tree?6+17*size:.26+1.14*size)*bodies[2].z;
 if(!plants && material==5)height*=layer==2?6:1.4;
 Instance item;
 item.fadeAndSeason=packFade(1-smoothstep(.72*reach,reach,d));
 uint kind=plants?(bodies[6].w==3?7:5):6;
 uint units=plants?50:1000;
 item.data=float4(p,float(kind*2097152u+((uint)max(1.,round(height*units))<<8)+(seed&255)));
 item.ground=plants?0:material;
 emitObject(plants?(tree?11:7):12+layer,item);
}
