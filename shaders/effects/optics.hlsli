// Tangent plane in aircraft axes. Only the aperture is at mesh depth.
float stroke(float2 p,float2 a,float2 b){
 float2 v=b-a;
 return length(p-a-v*saturate(dot(p-a,v)/dot(v,v)));
}
float readout(float2 p,float value,int places,int padding=1){
 p/=0.0054;
 int k=int(floor(.5-p.x/1.55));
 if(k<0 || k>=places)return 1;
 p.x+=1.55*k;
 float v=floor(abs(value)+.5);
 float base=pow(10.,float(k));
 if(base>v && k>=padding){
   if(value<0 && base<=10*v)return stroke(p,float2(-.48,0),float2(.48,0))*.0054;
   return 1;
 }
 static const uint masks[10]={63,6,91,79,102,109,125,7,127,111};
 uint mask=masks[int(floor(v/base))%10];
 float d=10;
 [unroll]for(int j=0;j<3;j++){
   float y=1-j;
   if(mask & (j==0?1:j==1?64:8))d=min(d,stroke(p,float2(-.44,y),float2(.44,y)));
 }
 float2 q=float2(abs(p.x)-.5,abs(p.y)-.5);
 if(mask & (p.x>0?(p.y>0?2:4):(p.y>0?32:16)))
    d=min(d,length(float2(q.x,max(0,abs(q.y)-.44))));
 return d*.0054;
}
// Opposed tapes. Evaluate only the nearest graduation and major label.
float flightTape(float2 p,bool altitude,float value){
 if(abs(p.y)>.066 || (!altitude && value<150))return 1;
 float2 q=float2(abs(p.x)-.052,p.y);
 float d=stroke(float2(q.x,abs(q.y)),float2(-.009,.004),float2(-.002,0));
 float units=value/(altitude?200:10);
 float tick=round(units+q.y/.009);
 float y=(tick-units)*.009;
 if(altitude || tick>=15)
   d=min(d,stroke(q,float2(0,y),float2(fmod(abs(tick),5)==0?.007:.0035,y)));
 float major=round((units+q.y/.009)/5);
 float label=major*(altitude?10:50);
 if(altitude || label>=150)
   d=min(d,readout(p-float2(altitude?.081:-.064,(major*5-units)*.009),label,4));
 return d;
}
float tapeFlight(float2 p,float3 f,float3 up,float2 velocity,bool moving,float load){
 float2 a=abs(p);
 // Fixed W waterline and upper cross.
 float2 h=float2(a.x,p.y);
 float d=stroke(h,float2(0,0),float2(.005,-.006));
 d=min(d,stroke(h,float2(.005,-.006),float2(.010,0)));
 d=min(d,stroke(h,float2(.010,0),float2(.020,0)));
 float2 g=abs(p-float2(0,.040));
 d=min(d,min(stroke(g,float2(0,0),float2(.007,0)),stroke(g,float2(0,0),float2(0,.007))));
 if(a.x<.043 && p.y<.066 && p.y>-.125){
   float2 v=p-velocity;
   if(moving){
     d=min(d,abs(length(v)-.005));
     d=min(d,stroke(float2(abs(v.x),v.y),float2(.005,0),float2(.014,0)));
     d=min(d,stroke(v,float2(0,.005),float2(0,.011)));
   }
   float2 axis=up.xy/max(.00001,length(up.xy));
   float pitch=asin(clamp(dot(normalize(float3(p,1)),up),-1.,1.));
   float k=round(pitch/.08726646);
   float2 l=float2(dot(moving?v:p,float2(axis.y,-axis.x)),pitch-k*.08726646);
   float2 b=float2(abs(l.x),l.y);
   if(k==0)d=min(d,stroke(b,float2(.015,0),float2(.040,0)));
   else{
     if(k>0 || frac((b.x-.013)*100)<.60)
       d=min(d,stroke(b,float2(.013,0),float2(.027,0)));
     d=min(d,stroke(b,float2(.027,0),float2(.027,-sign(k)*.006)));
     d=min(d,readout(l-float2(sign(l.x)*.035+(abs(k)>1?.004:0),0),abs(k)*5,2));
   }
 }
 if(a.x>.042)d=min(d,flightTape(p,p.x>0,p.x>0?bodies[3].w:bodies[0].w));
 if(a.x<.083 && p.y>.066){
   float heading=atan2(f.x,f.z)*57.29578;
   float t=heading+p.x/.005;
   float tick=round(t/2)*2;
   float x=(tick-heading)*.005;
   d=min(d,stroke(p,float2(x,.078),float2(x,fmod(abs(tick),10)==0?.088:.083)));
   float major=round(t/10);
   float labelX=(major*10-heading)*.005;
   if(abs(labelX)<.075)
     d=min(d,readout(p-float2(labelX+.004,.098),fmod(major+36,36),2,2));
   d=min(d,stroke(h,float2(0,.076),float2(.005,.069)));
 }
 if(p.y<-.07 && p.x<0)d=min(d,readout(p-float2(-.063,-.083),load*10,3,2));
 return d;
}
// Windscreen format. Angular dimensions estimated from the pilot photograph.
// The hidden speed ribbon mirrors the altitude ribbon, with 10 kt minor ticks.
float ribbonDigits(float2 p,float value,int places,int padding=1){
 const float scale=.52;
 return scale*readout(p/scale,value,places,padding);
}
// Fixed decimal column with a separate sign for fractional negative loads.
float flightDataRow(float2 q,bool mach,float value){
 float2 a=abs(q);
 float d=stroke(float2(a.x,q.y),float2(.002, -.0028),float2(.002,.0028));
 if(mach){
   d=min(d,stroke(float2(a.x,q.y),float2(.002,.0028),float2(0,0)));
 }else{
   d=min(stroke(q,float2(-.002,-.0028),float2(-.002,.0028)),
         stroke(float2(q.x,a.y),float2(-.002,.0028),float2(.002,.0028)));
   d=min(d,stroke(q,float2(.002,-.0028),float2(.002,0)));
   d=min(d,stroke(q,float2(.002,0),float2(0,0)));
 }
 float base=mach?100:10;
 float v=floor(abs(value)*base+.5);
 float whole=floor(v/base);
 if(value<0 && v>0){
   float x=whole>=10?.005:.0095;
   d=min(d,stroke(q,float2(x-.0014,0),float2(x+.0014,0)));
 }
 d=min(d,ribbonDigits(q-float2(.015,0),whole,2));
 d=min(d,length(q-float2(.0185,-.0025))-.00025);
 d=min(d,ribbonDigits(q-float2(mach?.0265:.022,0),fmod(v,base),mach?2:1,mach?2:1));
 return d;
}
float ribbonFlight(float2 p,float3 f,float3 up,float2 velocity,bool moving){
 float2 h=float2(abs(p.x),p.y);
 float d=stroke(h,float2(.009,0),float2(.054,0));
 d=min(d,stroke(h,float2(.054,0),float2(.055,-.009)));
 // Fixed cross below a moving scale marked in tens of degrees.
 float2 crosshair=abs(p-float2(0,.118));
 d=min(d,stroke(crosshair,float2(0,0),float2(.009,0)));
 d=min(d,stroke(crosshair,float2(0,0),float2(0,.008)));
 if(p.y>.119 && h.x<.073){
   float heading=atan2(f.x,f.z)*57.29578;
   float t=heading+p.x/.0045;
   float major=round(t/10);
   float x=(major*10-heading)*.0045;
   if(abs(x)<.063){
     d=min(d,ribbonDigits((p-float2(x+.00265,.135))*.82,fmod(major+36,36),2,2)/.82);
     d=min(d,stroke(p,float2(x,.121),float2(x,.127)));
   }
   float minor=x+(p.x>x?.0225:-.0225);
   d=min(d,stroke(p,float2(minor,.122),float2(minor,.124)));
 }
 if(h.x>.074 && abs(p.y-.022)<.082){
   bool alt=p.x>0;
   float2 q=float2(h.x-.093,p.y-.022);
   d=min(d,stroke(float2(q.x,abs(q.y)),float2(-.012,.004),float2(-.004,0)));
   float units=alt?bodies[3].w/200:bodies[0].w/10;
   float tick=round(units+q.y/.012);
   float y=(tick-units)*.012;
   if(alt || tick>=0)
     d=min(d,stroke(q,float2(0,y),float2(fmod(abs(tick),5)==0?.006:.0015,y)));
   float major=round((units+q.y/.012)/5);
   float labelY=(major*5-units)*.012;
   if(abs(labelY)<.074 && (alt || major>=0))
     d=min(d,ribbonDigits(p-float2(alt?.119:-.107,labelY+.022),alt?major:major*50,4));
 }
 if(p.x<-.074 && p.y<-.061){
   d=min(d,flightDataRow(p-float2(-.108,-.074),false,bodies[6].w));
   d=min(d,flightDataRow(p-float2(-.108,-.088),true,abs(bodies[4].z)));
 }
 if(h.x<.073 && p.y<.041 && p.y>-.135){
   float2 axis=up.xy/max(length(up.xy),.00001);
   float angle=asin(clamp(dot(normalize(float3(p,1)),up),-1.,1.));
   float rung=round(angle/.08726646);
   float2 l=float2(dot(moving?p-velocity:p,float2(axis.y,-axis.x)),angle-rung*.08726646);
   float2 b=float2(abs(l.x),l.y);
   if(rung==0){
     d=min(d,stroke(b,float2(.016,0),float2(.066,0)));
   }else{
     if(rung<0)b.y+=(b.x-.016)*tan(-rung*.04363323);
     if(rung>0 || frac((b.x-.016)/.015)<.63)
       d=min(d,stroke(b,float2(.016,0),float2(.046,0)));
     d=min(d,stroke(b,float2(.046,0),float2(.046,-sign(rung)*.007)));
     d=min(d,ribbonDigits(l-float2(sign(l.x)*.059+(abs(rung)>1?.0022:0),0),abs(rung)*5,2));
   }
 }
 if(moving){
   float2 v=p-velocity;
   d=min(d,abs(length(v)-.006));
   d=min(d,stroke(float2(abs(v.x),v.y),float2(.006,0),float2(.015,0)));
   d=min(d,stroke(v,float2(0,.006),float2(0,.013)));
 }
 return d;
}
// F-16 navigation display. Tangent-plane angles remain common to both eyes.
float falconBox(float2 q,float2 halfSize){
 float2 e=abs(q)-halfSize;
 return length(max(e,0))+abs(min(max(e.x,e.y),0.));
}
float falconTape(float2 p,bool alt,float value){
 float2 q=float2(abs(p.x)-.051,p.y+.034);
 float d=1;
 if(abs(q.y)>.034)return d;
 // Pointer boxes face inward. Scales read tens of knots or hundreds of feet.
 float units=value/(alt?100.:10.);
 float spacing=.0055;
 float tick=round(units+q.y/spacing);
 float y=(tick-units)*spacing;
 float major=round((units+q.y/spacing)/5)*5;
 float labelY=(major-units)*spacing;
 if(abs(q.y)>.006){
   d=min(d,stroke(q,float2(0,y),float2(fmod(abs(tick),5)==0?.006:.003,y)));
   if(abs(labelY)<.030 && abs(labelY)>.009 && major>=0){
     float labelX=alt?.070:-.061;
     d=min(d,ribbonDigits(p-float2(labelX,labelY-.034),major,alt?3:2,alt?3:2));
   }
 }
 float2 a=float2(q.x,abs(q.y));
 float w=alt?.026:(value>=999.5?.025:.021);
 d=min(d,stroke(a,float2(.001,0),float2(.005,.0048)));
 d=min(d,stroke(a,float2(.005,.0048),float2(w,.0048)));
 d=min(d,stroke(a,float2(w,0),float2(w,.0048)));
 return min(d,ribbonDigits(p-float2(alt?.074:-.060,-.034),value,alt?6:4));
}
float falconFlight(float2 p,float3 f,float4 nav,float4 cue){
 float2 v=bodies[4].xy;
 bool moving=bodies[4].z>0;
 float2 a=abs(p);
 float d=min(stroke(a,0,float2(.005,0)),stroke(a,0,float2(0,.005)));
 float2 axis=nav.xy/max(.00001,length(nav.xy));
 float2 right=float2(axis.y,-axis.x);
 float pitch=asin(clamp(dot(normalize(float3(p,1)),nav.xyz),-1.,1.));
 float k=round(pitch/.08726646);
 float2 l=float2(dot(p-(moving?v:0),right),pitch-k*.08726646);
 float2 b=float2(abs(l.x),l.y);
 if(p.y>-.124 && p.y<.097 && a.x<.051){
   if(k==0)d=min(d,stroke(b,float2(.015,0),float2(.049,0)));
   else{
     if(k>0 || frac((b.x-.012)*145)<.62)
       d=min(d,stroke(b,float2(.012,0),float2(.033,0)));
     d=min(d,stroke(b,float2(.033,0),float2(.033,-sign(k)*.004)));
     d=min(d,ribbonDigits(l-float2(sign(l.x)*.038+.002,-sign(k)*.003),abs(k)*5,2));
   }
 }
 if(moving){
   float2 q=p-v;
   d=min(d,abs(length(q)-.0039));
   d=min(d,stroke(float2(abs(q.x),q.y),float2(.0039,0),float2(.013,0)));
   d=min(d,stroke(q,float2(0,.0039),float2(0,.010)));
 }
 float heading=atan2(f.x,f.z)*57.29578;
 float bearing=bodies[2].w;
 float offset=frac((bearing-heading+180)/360)*360-180;
 if(abs(cue.z)>.01){
   if(cue.z>0 && all(abs(cue.xy)<float2(.049,.12))){
     float2 h=abs(p-cue.xy);
     d=min(d,.7071*abs(h.x+h.y-.004));
   }
   if(moving){
     float2 q=p-v-float2(clamp(offset*.002,-.032,.032),0);
     d=min(d,abs(length(q)-.0022));
     d=min(d,stroke(q,float2(0,.0035),float2(0,.012)));
   }
 }
 if(a.x>.050)d=min(d,falconTape(p,p.x>0,p.x>0?bodies[3].w:bodies[0].w));
 // Lower heading scale, boxed heading and steerpoint bearing caret.
 if(a.x<.036 && p.y<-.065 && p.y>-.099){
   float2 q=p-float2(0,-.078);
   float tick=round((heading+p.x/.0026)/2)*2;
   float x=(tick-heading)*.0026;
   d=min(d,stroke(q,float2(x,.006),float2(x,fmod(abs(tick),10)==0?.012:.009)));
   d=min(d,falconBox(q,float2(.008,.0046)));
   d=min(d,ribbonDigits(q-float2(.0043,0),fmod(round(heading)+360,360),3,3));
   float tens=round((heading+p.x/.0026)/10);
   float tx=(10*tens-heading)*.0026;
   if(abs(tx)>.014 && abs(tx)<.030)d=min(d,ribbonDigits(q-float2(tx+.002,0),fmod(tens+36,36),2,2));
   if(abs(cue.z)>.01){
     float2 h=q-float2(clamp(offset*.0026,-.030,.030),-.009);
     d=min(d,stroke(float2(abs(h.x),h.y),float2(0,.002),float2(.003,-.002)));
   }
 }
 if(p.x<-.043){
   d=min(d,flightDataRow(p-float2(-.070,-.078),true,abs(bodies[4].z)));
   d=min(d,flightDataRow(p-float2(-.070,-.088),false,cue.w));
   float2 q=p-float2(-.068,-.098);
   d=min(d,stroke(float2(abs(q.x),q.y),float2(.002,-.003),float2(.002,.003)));
   d=min(d,stroke(q,float2(-.002,.003),float2(.002,-.003)));
   q.x-=.007;
   d=min(d,stroke(float2(abs(q.x),q.y),float2(.0023,-.003),float2(0,.003)));
   d=min(d,stroke(q,float2(-.0014,-.0007),float2(.0014,-.0007)));
   q.x-=.007;
   d=min(d,stroke(float2(abs(q.x),q.y),float2(.0023,.003),float2(0,-.003)));
 }
 if(p.x>.041 && p.y<-.068){
   float2 q=p-float2(.061,-.078);
   d=min(d,falconBox(q,float2(.013,.0047)));
   d=min(d,ribbonDigits(q-float2(.009,0),nav.w,5));
   q.x+=.017;
   d=min(d,stroke(q,float2(-.002,-.003),float2(-.002,.003)));
   d=min(d,stroke(q,float2(-.002,.003),float2(.002,.003)));
   d=min(d,stroke(q,float2(.002,.003),float2(.002,0)));
   d=min(d,stroke(q,float2(-.002,0),float2(.002,0)));
   d=min(d,stroke(q,float2(0,0),float2(.002,-.003)));
   if(abs(cue.z)>.01){
     d=min(d,ribbonDigits(p-float2(.055,-.089),fmod(round(bearing),360),3,3));
     d=min(d,stroke(p,float2(.058,-.092),float2(.061,-.086)));
     d=min(d,ribbonDigits(p-float2(.072,-.089),abs(cue.z),3,3));
     d=min(d,ribbonDigits(p-float2(.072,-.099),bodies[1].w,2,2));
   }
 }
 return d;
}
float4 opticalGlass(float3 ray,float4 glass){
 float3 f=bodies[1].xyz, r=-bodies[2].xyz, u=bodies[3].xyz;
 float2 p=float2(dot(ray,r),dot(ray,u))/max(.1,dot(ray,f));
 float aa=max(.00015,.55*max(length(ddx(p)),length(ddy(p))));
 if(dot(ray,f)<.9 || any(abs(p)>.19))return glass;
 float4 nav=bodies[5],cue=bodies[6];
 float2 a=abs(p);
 int mode=int(bodies[4].w);
 float d=1;
 if(mode==4){
   // Fixed ring and cross, plus six ranging diamonds around the gyro dot.
   float2 q=p-cue.xy;
   d=min(length(q)-.00055,abs(length(p)-.035));
   d=min(d,stroke(a,float2(.032,0),float2(.043,0)));
   d=min(d,stroke(a.yx,float2(.032,0),float2(.043,0)));
   [unroll]for(int k=0;k<6;k++){
     float t=k*1.04719755;
     float2 axis=float2(cos(t),sin(t));
     float2 h=abs(q-axis*nav.w);
     d=min(d,abs(h.x+h.y-.0025)*.7071);
   }
 }else{
   float2 velocity=bodies[4].xy;
   // The Falcon normally uses cue.z for waypoint distance and nav.w
   // for radar height. Keep altitude and suppress waypoint-only symbology
   // when the aircraft supplies a missile sight direction instead.
   bool storeSight=bodies[7].x<0;
   if(mode==5)d=falconFlight(p,f,nav,storeSight?float4(0,0,0,cue.w):cue);
   else if(mode==2){
     d=ribbonFlight(p,f,nav.xyz,velocity,bodies[4].z>0);
   }else{
     d=tapeFlight(p,f,nav.xyz,velocity,bodies[4].z>0,cue.w);
   }
   if(cue.z>0&&(mode!=5||storeSight))d=min(d,abs(length(p-cue.xy)-(storeSight?.012:nav.w)));
   // Fixed practice sight in the combiner tangent plane. Keep navigation
   // and radar cue channels intact. A boxed count indicates armed feed.
   float3 gun=bodies[7].xyz;
   if(gun.x<0){
     // Missile sight. I/R, count, master arm box and lock underline.
     float2 q=p-float2(0,.034);
     if(abs(q.x)<.021 && abs(q.y)<.014)d=1;
     float2 t=q+float2(.011,0);
     d=min(d,readout(q-float2(.011,0),gun.y,2,2));
     if(abs(gun.z)<1.5){
       d=min(d,stroke(t,float2(0,-.005),float2(0,.005)));
       d=min(d,stroke(float2(t.x,abs(t.y)),float2(-.003,.005),float2(.003,.005)));
     }else{
       d=min(d,stroke(t,float2(-.003,-.005),float2(-.003,.005)));
       d=min(d,stroke(float2(t.x,abs(t.y-.0025)),float2(-.003,.0025),float2(.003,.0025)));
       d=min(d,stroke(t,float2(.003,0),float2(.003,.005)));
       d=min(d,stroke(t,float2(-.003,0),float2(.003,-.005)));
     }
     if(gun.x<-1){
       float2 border=abs(q)-float2(.018,.008);
       d=min(d,abs(max(border.x,border.y)));
     }
     if(gun.z>0)d=min(d,stroke(q,float2(-.018,-.011),float2(.018,-.011)));
   }else if(gun.x>0){
     // Clear a small window in the pitch ladder behind the counter.
     float2 q=p-float2(0,.034);
     if(abs(q.x)<.019 && abs(q.y)<.013)d=1;
     d=min(d,readout(q-float2(.008,0),gun.y,3,3));
     if(gun.x>1){
       float2 border=abs(q)-float2(.016,.008);
       d=min(d,abs(max(border.x,border.y)));
       if(gun.y>0){
         d=min(d,abs(length(p)-.011));
         d=min(d,stroke(a,float2(.009,0),float2(.015,0)));
         d=min(d,stroke(a.yx,float2(.009,0),float2(.015,0)));
       }
     }
     if(gun.z>.01)d=min(d,stroke(q,float2(-.016,-.011),float2(-.016+.032*gun.z,-.011)));
   }
 }
 float width=mode==5?clamp(.66*aa,.00039,.00060):.00083;
 float ink=1-smoothstep(width-aa,width+aa,d);
 if(mode==5)return lerp(glass,float4(.49,1,.64,1),ink);
 if(mode==2){
   // Windshield projection: softer edge and lower peak contrast.
   // Mix in premultiplied space, then restore straight alpha for glass blending.
   float light=.50*(1-smoothstep(.00095-aa*1.35,.00095+aa*1.35,d));
   float alpha=light+(1-light)*glass.a;
   return float4(lerp(glass.rgb*glass.a,float3(.46,.92,.51),light)/alpha,alpha);
 }
 float3 phosphor=mode==4?float3(1,.57,.095):float3(.21,1,.39);
 return lerp(glass,float4(phosphor,1),ink);
}
