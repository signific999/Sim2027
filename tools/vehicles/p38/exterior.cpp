// P-38 material bake, Windows SDK / GDI+. Coordinates are in the original
// 1024-unit paint layout. Build and run via exterior.ps1 from the repo root.
#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
#pragma comment(lib,"gdiplus.lib")
using namespace Gdiplus;
using namespace std;
namespace fs=std::filesystem;
using U=uint32_t;
using F=float;
constexpr F pi=3.14159265f;
const fs::path home="vehicles/P38",src=home/"source/paint/liveries";
const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
F sq(F a){return a*a;}
F sat(F a){return clamp(a,0.f,1.f);}
F smooth(F a){a=sat(a);return a*a*(3-2*a);}
F mix(F a,F b,F k){return a+(b-a)*k;}
F hash2(int x,int y){
    U h=U(x)*0x85ebca6bu+U(y)*0xa511e9b3u;
    h=(h^(h>>16))*0x7feb352du; h=(h^(h>>15))*0x846ca68bu;
    return int((h^(h>>16))&65535)/32767.5f-1.f;
}
F noise(F x,F y){
    int i=int(floorf(x)),j=int(floorf(y));
    F u=smooth(x-i),v=smooth(y-j);
    return mix(mix(hash2(i,j),hash2(i+1,j),u),mix(hash2(i,j+1),hash2(i+1,j+1),u),v);
}
U channel(F x){return U(clamp(x+.5f,0.f,255.f));}
U rgb(F r,F g,F b){return 0xff000000|(channel(r)<<16)|(channel(g)<<8)|channel(b);}
struct Pixel {
    F r,g,b;
    Pixel()=default;
    Pixel(F r,F g,F b):r(r),g(g),b(b){}
    explicit Pixel(U c):r(F(c>>16&255)),g(F(c>>8&255)),b(F(c&255)){}
    Pixel operator+(Pixel d)const{return {r+d.r,g+d.g,b+d.b};}
    Pixel operator-(Pixel d)const{return {r-d.r,g-d.g,b-d.b};}
    Pixel operator*(F t)const{return {r*t,g*t,b*t};}
    F luma()const{return r*.27f+g*.62f+b*.11f;}
    U packed()const{return rgb(r,g,b);}
};
struct Surface{
    int w,h;
    vector<U> px;
    Surface(int w,int h):w(w),h(h),px(size_t(w)*h,0xff000000){}
    explicit Surface(fs::path path){
        Bitmap b(path.c_str());
        if(b.GetLastStatus()!=Ok)throw runtime_error("Cannot decode "+path.string());
        w=b.GetWidth();h=b.GetHeight();px.resize(w*h);
        Bitmap d(w,h,w*4,PixelFormat32bppARGB,(BYTE*)px.data());
        Graphics g(&d);
        g.SetCompositingMode(CompositingModeSourceCopy);
        if(g.DrawImage(&b,0,0,w,h)!=Ok)throw runtime_error("Read failed");
    }
    void save(fs::path file){
        Bitmap b(w,h,w*4,PixelFormat32bppARGB,(BYTE*)px.data());
        fs::create_directories(file.parent_path());
        auto tmp=file;tmp+=L".tmp";
        if(b.Save(tmp.c_str(),&png,nullptr)!=Ok)throw runtime_error("Write failed "+file.string());
        fs::rename(tmp,file);
    }
    U& at(int i,int j){return px[j*w+i];}
    Pixel get(int i,int j)const{return Pixel(px[clamp(j,0,h-1)*w+clamp(i,0,w-1)]);}
    // Shape-preserving reconstruction. Steepen transitions only at high
    // contrast paint boundaries, clamp to local range to avoid bright halos.
    Pixel paint(F x,F y)const{
        x=x*w/1024-.5f;y=y*h/1024-.5f;
        int i=int(floorf(x)),j=int(floorf(y));
        F u=x-i,v=y-j;
        Pixel q[4]; F lo=256,hi=-1;
        auto cubic=[](Pixel a,Pixel b,Pixel c,Pixel d,F t){
            return b+((c-a)+((a*2-b*5+c*4-d)+(b*3-c*3+d-a)*t)*t)*(t*.5f);
        };
        Pixel low(255,255,255),high(0,0,0);
        for(int m=0;m<4;m++){
            Pixel p[4];
            for(int n=0;n<4;n++){
                Pixel c=get(i+n-1,j+m-1);p[n]=c;
                if(m>0&&m<3&&n>0&&n<3){
                    F L=c.luma();lo=min(lo,L);hi=max(hi,L);
                    low={min(c.r,low.r),min(c.g,low.g),min(c.b,low.b)};
                    high={max(c.r,high.r),max(c.g,high.g),max(c.b,high.b)};
                }
            }
            q[m]=cubic(p[0],p[1],p[2],p[3],u);
        }
        Pixel c=cubic(q[0],q[1],q[2],q[3],v);
        F gain=smooth((hi-lo-13)/62)*(w==1024?1.05f:.57f);
        c=c+(c-(low+high)*.5f)*gain;
        return {clamp(c.r,low.r,high.r),clamp(c.g,low.g,high.g),clamp(c.b,low.b,high.b)};
    }
};
// The port and starboard forward 256 units each occupy half of a 2K decal
// sheet. Both derivatives retain the sign of the original tangent frame.
struct Sheet{
    bool nose;
    int n;
    F sx,sy;
    Sheet(bool detail):nose(detail),n(detail?2048:4096),sx(detail?8.f:4.f),sy(detail?6.4f:4.f){}
    F x(int i,int j)const{return (i+.5f)/sx+(nose&&j>=1024?768:0);}
    F y(int j)const{return (j%(nose?1024:4096)+.5f)/sy;}
};
struct Relief:Sheet{
    vector<F> z;
    Surface normal;
    Relief(bool nose):Sheet(nose),z(n*n),normal(n,n){}
    // Signed lap joint, with an inset groove, softly raised lip and a row
    // of flush heads. No lettering or color gradients feed the normal map.
    void line(F ax,F ay,F bx,F by,F depth=1,F rivet=1,F pitch=4.1f){
        if(nose){
            if(min(ay,by)>160||min(ax,bx)>260&&max(ax,bx)<764)return;
            if(min(ax,bx)>640){ax-=768;bx-=768;ay+=160;by+=160;}
        }
        F dx=bx-ax,dy=by-ay,len=hypotf(dx,dy);if(len<.01f)return;
        dx/=len;dy/=len;
        int x0=max(0,int((min(ax,bx)-3)*sx)),x1=min(n,int((max(ax,bx)+3)*sx));
        int y0=max(0,int((min(ay,by)-3)*sy)),y1=min(n,int((max(ay,by)+3)*sy));
        for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++){
            F x=(i+.5f)/sx-ax,y=(j+.5f)/sy-ay,t=x*dx+y*dy,d=y*dx-x*dy;
            if(abs(d)>2.6f||t<-.18f||t>len+.18f)continue;
            F edge=depth*(-.21f*expf(-sq(d/.218f))+.079f*expf(-sq((d-.35f)/.39f))-.042f*expf(-sq(d/1.2f)));
            if(rivet && t>.6f && t<len-.6f){
                F rr=sq(d-1.32f*rivet)+sq(remainderf(t-1.75f,pitch));
                if(rr<.45f)edge+=.255f*expf(-rr/.069f)-.135f*expf(-rr/.146f);
            }
            z[j*n+i]+=edge;
        }
    }
    void hatch(F x,F y,F w,F h,F radius=1.6f){
        F r=min({radius,w*.48f,h*.48f});
        F px=0,py=0;
        for(int k=0;k<=4;k++)for(int l=0;l<=(k==4?0:8);l++){
            F a=(k+l/8.f)*pi*.5f;
            F u=x+((k%4==0||k%4==3)?w-r:r)+cosf(a)*r;
            F v=y+(k%4<2?h-r:r)+sinf(a)*r;
            if(k||l)line(px,py,u,v,.8f,0);
            px=u;py=v;
        }
    }
    void structure(){
        for(int sign:{1,-1}){
            auto X=[&](F a){return sign>0?a:1024-a;};
            auto seam=[&](F a,F b,F c,F d,F depth=1,F row=1){line(X(a),b,X(c),d,depth,row*sign);};
            auto cover=[&](F a,F b,F w,F h){hatch(X(a+w*.5f)-w*.5f,b,w,h);};
            seam(15,93,15,132);seam(23,87,23,136);seam(68,66,69,148);
            seam(23,100,68,100);seam(23,118,68,118);seam(69,133,135,133,1,-1);
            seam(132,154,136,112);seam(136,112,209,66);
            seam(168,92,168,154);seam(168,112,252,112);
            seam(209,46,209,67);seam(209,67,275,63);seam(252,102,252,151);
            seam(252,151,331,146);seam(132,152,252,154);
            seam(319,108,319,148);seam(355,108,355,146);seam(414,101,414,130);
            seam(446,65,446,122);seam(355,141,446,112);seam(446,112,504,103);
            cover(105,140,18,7);cover(140,121,9,9);cover(172,145,18,8);
            cover(277,111,17,12);cover(41,78,23,9);
            if(nose)continue;
            // Wings. The two skins taper in opposite directions in U.
            for(F y:{0.f,135.f}){
                auto wing=[&](F a,F b,F c,F d,F k=1,F r=1){
                    auto W=[&](F x){return sign>0?x:672-x;};
                    line(W(a),b+y,W(c),d+y,k,r*sign,3.65f);
                };
                for(F x:{33,73,108,147,180,211,220,255,277,304,315}){
                    F start=664-.106f*x,stop=689+.205f*x;
                    wing(x,start,x,stop, x==211||x==255?1.f:.63f);
                }
                wing(33,669,211,649);wing(33,679,211,674);
                wing(33,674,211,669,.6f,-1);wing(211,674,319,672);
                wing(33,691,211,705);wing(211,705,256,711);wing(256,711,325,723);
                wing(33,692,211,728,.65f,-1);wing(211,728,323,751,.65f,-1);
                wing(256,650,302,641,.7f,-1);wing(301,640,317,670,.7f,-1);
                wing(46,735,111,750,.5f,1);
                auto wcover=[&](F x,F b,F w,F h){hatch(sign>0?x:672-x-w,y+b,w,h);};
                wcover(191,653,17,12);wcover(135,691,12,6);wcover(173,697,11,6);
                wcover(282,717,12,10);wcover(317,723,6,8);wcover(226,658,12,8);wcover(262,640,10,9);
                for(F x:{80.f,299.f,311.f}){
                    F v=x==311?693:669;
                    hatch((sign>0?x:672-x)-4,v+y-4,8,8,4);
                }
            }
        }
        if(nose)return;
        // The four nacelle/boom islands have independent offsets.
        for(int k=0;k<4;k++){
            int s=(k%2)?-1:1;
            F x0[]={215,719,308,719},y0[]={285,386,493,599};
            auto X=[&](F a){return x0[k]+a*s;};
            auto Y=[&](F a){return y0[k]+a;};
            auto l=[&](F a,F b,F c,F d,F v=1,F r=1){line(X(a),Y(b),X(c),Y(d),v,r*s);};
            auto port=[&](F x,F y,F w,F h){hatch(X(x+w*.5f)-w*.5f,Y(y),w,h);};
            for(F t:{47,76,144,228,250,326,418,502,538}){
                F top=-33-.018f*t,bottom=min(50.f,56.f-.13f*t);
                if(t>250)bottom=64-.155f*t;
                l(t,top,t,bottom);
            }
            l(0,0,144,0);l(0,-14,76,-14,.7f,-1);l(0,34,145,30);
            l(145,30,326,2);l(326,2,418,-6);l(418,-6,540,-20);
            l(145,0,228,-6,.65f);l(250,-27,326,-28);l(326,-28,418,-35);
            l(550,-46,550,8);l(597,-104,597,10);l(543,-80,628,-80,.7f);
            l(543,-44,630,-44);l(551,-14,620,-14);
            port(19,-11,38,7);port(92,34,19,11);port(179,-4,12,14);
            port(219,-5,31,17);port(384,-34,29,23);port(440,-33,32,24);
            port(568,-11,11,9);
            // Spinner joints and cooler intake fairings
            l(-10,-21,-10,23,.72f,1);
            F c[]={22,157,263,399};F u=c[k];
            for(F v:{190,212})line(u,v,u+94,v,.8f,1);
            for(F t:{12,54,85})line(u+t,181,u+t,223,.65f,1);
        }
        for(F top:{777,851}){
            for(F x:{704,739,787,839,894,947,978})line(x,top,x,top+57,.72f);
            line(686,top+15,998,top+15);
            line(677,top+43,1008,top+43,.85f,-1);
            hatch(812,top+9,14,9);hatch(856,top+9,14,9);
        }
        for(F x:{682,780,847,946})line(x,697,x+51,697,.6f);
        line(654,958,654,1010,.45f,0);
    }
    void build(){
        structure();
        #pragma omp parallel for
        for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            int p=j*n+i;
            F X=x(i,j),Y=y(j);
            F dx=(z[p+(i<n-1)]-z[p-(i>0)])*sx*.135f;
            F dy=(z[p+(j<n-1)*n]-z[p-(j>0)*n])*sy*.135f;
            // Rolled sheet grain and slight waviness between the frames.
            dx+=.011f*noise(X*.21f,Y*.16f)+.004f*hash2(i,j);
            dy+=.012f*noise(X*.08f,Y*.6f)+.006f*hash2(i+391,j);
            F scale=127.5f/sqrtf(1+dx*dx+dy*dy);
            normal.px[p]=rgb(127.5f-scale*dx,127.5f+scale*dy,127.5f+scale);
        }
    }
};


// Crisp paint layers at output resolution, with a separate mask from the
// airframe. All paths remain in the artists' original layout.
struct Ink{
    Surface layer;
    Bitmap dib;
    Graphics g;
    const Sheet &sheet;
    Ink(const Sheet& s):layer(s.n,s.n),dib(s.n,s.n,s.n*4,PixelFormat32bppARGB,(BYTE*)layer.px.data()),g(&dib),sheet(s){
        g.Clear(Color(0,0,0,0));g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.ScaleTransform(s.sx,s.sy);
    }
    void rect(F x,F y,F w,F h,U c){
        SolidBrush brush(Color(0xff000000|c));g.FillRectangle(&brush,x,y,w,h);
    }
    void disc(F x,F y,F r,U c){
        SolidBrush b(Color(0xff000000|c));g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
    void stroke(F x,F y,F X,F Y,F thick,U c){
        Pen p(Color(0xff000000|c),thick);g.DrawLine(&p,x,y,X,Y);
    }
    void type(const wchar_t *str,F x,F y,F w,F h,U color,F angle=0,F outline=0,U edge=0x242329,int style=FontStyleBold){
        FontFamily fam(wcsncmp(str,L"VIRGINIA",8)==0?L"Times New Roman":L"Arial");
        GraphicsPath p;
        if(p.AddString(str,-1,&fam,style,100,PointF(0,0),nullptr)!=Ok)throw runtime_error("Arial required");
        RectF b;p.GetBounds(&b);
        Matrix m;m.Translate(x,y);m.Rotate(angle);m.Scale(w/b.Width,h/b.Height);m.Translate(-b.X,-b.Y);
        p.Transform(&m);
        if(outline){Pen q(Color(edge|0xff000000),outline);q.SetLineJoin(LineJoinRound);g.DrawPath(&q,&p);}
        SolidBrush brush(Color(color|0xff000000));g.FillPath(&brush,&p);
    }
    void star(F x,F y,F r,F halfWidth,bool stripe=false,bool center=false){
        constexpr U navy=0x1c223b,white=0xeae9df;
        if(halfWidth>0){
            rect(x-halfWidth,y-r*.34f,2*halfWidth,r*.68f,navy);
            rect(x-halfWidth+1.9f,y-r*.22f,2*halfWidth-3.8f,r*.44f,white);
            if(stripe)rect(x-halfWidth+1.9f,y-r*.07f,2*halfWidth-3.8f,r*.14f,0xad2139);
        }
        disc(x,y,r,navy);
        PointF a[10];
        for(int k=0;k<10;k++){
            F ang=k*pi/5,rho=r*((k%2)?.337f:.88f);
            a[k]={x+rho*sinf(ang),y-rho*cosf(ang)};
        }
        SolidBrush b(Color(0xff000000|white));g.FillPolygon(&b,a,10);
        if(center)disc(x,y,r*.28f,0xb32a2b);
    }
    void wings(const string& id){
        if(id=="USAAFBF"||id=="USAAFDB"||id=="USAAFIB"||id=="itsybitsy"||id=="USAAFMM"||id=="USAAFSS"){
            F d=(id=="USAAFMM"||id=="USAAFSS")?1.f:0.f;
            star(97.8f+d,679.1f,16.1f,29.6f);star(99.2f+d,814,16.1f,29.6f);
            star(497.7f+d,277.5f,16.1f,29.6f);star(434.8f+d,593,16.1f,29.6f);
        }else if(id=="USAAFVM"){
            star(114,685,16.4f,29.7f);star(113,820,16.4f,29.7f);
            star(509,275,16.4f,29.7f);star(423,589,16.4f,29.7f);
        }else if(id=="Default"){
            star(108,687.5f,21.8f,40,true);star(564,820.5f,21.8f,40,true);
            star(502,273,19.4f,35.6f,true);star(434,587,19.4f,35.6f,true);
        }else if(id=="early"){
            star(114,677,21.6f,0,false,true);star(113,810,21.6f,0,false,true);
            star(513,277,21.6f,0,false,true);star(427,593,21.6f,0,false,true);
        }else if(id=="370FighterGroup"){
            star(107,679.5f,21.6f,39.6f);star(492,278,21.6f,40.6f);star(438,591,21.6f,40.6f);
        }
        if(id=="370FighterGroup")star(565,816,21.7f,40.6f);
        if(id=="USAAFGG"){
            for(auto p:{PointF(99,679),PointF(99,814),PointF(502,273),PointF(433,587)})
                star(p.X,p.Y,17,0,false,true);
        }
        if(id=="USAAFSK"){
            for(auto p:{PointF(98,680),PointF(99,816),PointF(497,276),PointF(435,594)}){
                rect(p.X-33,p.Y-6,66,12,0xd8d9d4);
                star(p.X,p.Y,16,0);
            }
        }
        if(id=="yippee"){
            for(auto p:{PointF(85,677),PointF(82,818),PointF(501,278),PointF(434,596)})
                star(p.X,p.Y,17.6f,33.4f);
        }
        if(id=="CAAF"){
            for(auto p:{PointF(99.75f,679),PointF(98.25f,817),PointF(509.25f,274.75f),PointF(423.75f,590.75f)}){
                F r=p.Y>640?15.6f:16.5f;
                disc(p.X,p.Y,r,0x2e516d);
                SolidBrush rust(Color(0xff884a35)),ivory(Color(0xffddd8ce));
                PointF tri[3]={{p.X-.865f*r,p.Y-.5f*r},{p.X+.865f*r,p.Y-.5f*r},{p.X,p.Y+r}};
                g.FillPolygon(&rust,tri,3);
                PointF pts[10];
                for(int i=0;i<10;i++){
                    F a=i*pi/5,b=r*(i%2?.086f:.232f);
                    pts[i]={p.X+b*sinf(a),p.Y-b*cosf(a)};
                }
                g.FillPolygon(&ivory,pts,10);
            }
        }
        if(id=="caccia"){
            for(auto p:{PointF(113.5f,675.5f),PointF(113.5f,810.5f),PointF(559.5f,675.5f),PointF(559.5f,811.5f),PointF(512.5f,276.5f),PointF(426.5f,591.5f)}){
                disc(p.X,p.Y,20,0xc96430);disc(p.X,p.Y,12.2f,0xf6f6ed);disc(p.X,p.Y,4.7f,0x869824);
            }
        }
        if(id=="RAFEvaluation"){
            for(auto p:{PointF(108,687.5f),PointF(563.8f,820.2f),PointF(502,273),PointF(433,587)}){
                disc(p.X,p.Y,19,0xa86c27);disc(p.X,p.Y,13.55f,0x192b41);
                disc(p.X,p.Y,8,0xd8d7cb);disc(p.X,p.Y,3.1f,0x793621);
            }
        }
        if(id=="LuftSR"){
            for(auto p:{PointF(93,683.75f),PointF(89.5f,820.25f),PointF(579.5f,683.75f),PointF(584.5f,820.25f),PointF(513.25f,271.5f),PointF(420.75f,587)}){
                F r=p.Y>640?17:21;
                for(F t:{.535f,.26f}){
                    U c=t>.3f?0xd6d6cd:0x21211f;
                    rect(p.X-r,p.Y-t*r,2*r,2*t*r,c);rect(p.X-t*r,p.Y-r,2*t*r,2*r,c);
                }
            }
        }
        if(id=="USAAFBF"){
            // Octagonal USAAF stencil numerals, each side of both fins.
            for(auto pos:{PointF(778,207),PointF(101,523)}){
                auto path=[&](initializer_list<PointF> v){
                    vector<PointF> p(v);
                    for(auto& q:p){q.X+=pos.X;q.Y+=pos.Y;}
                    Pen pen(Color(0xff20212b),5.05f);
                    pen.SetLineJoin(LineJoinBevel);
                    g.DrawLines(&pen,p.data(),int(p.size()));
                };
                path({{2,7},{2,5},{4.5f,2.6f},{12,2.6f},{14.5f,5},{14.5f,12},{12,15},{4.5f,15},{2,17.5f},{2,27.6f},{17,27.6f}});
                path({{22,7},{26.5f,2.6f},{28,2.6f},{28,30}});
                path({{41,15},{41,5},{43.5f,2.6f},{51.5f,2.6f},{54,5},{54,25},{51.5f,27.5f},{43.5f,27.5f},{41,25},{41,15},{54,15}});
            }
        }
        // Restrained service marks beside the wing roots. Spacing chosen for
        // a 4K base and a narrower black edge around the stencilled labels.
        bool bright=id=="USAAFBF"||id=="USAAFVM"||id=="USAAFSS"||id=="caccia"||id=="370FighterGroup"||
            id=="itsybitsy"||id=="USAAFIB"||id=="USAAFDB"||id=="early"||id=="deadbull";
        for(F x:{288,384}){
            U c=bright?0x67272c:0xd3c9a8;
            type(L"NO STEP",x-7,688,14,2.45f,c);
            stroke(x-7,692,x+7,692,.29f,c);
            for(int k=0;k<3;k++){
                F u=x-6+k*1.2f;
                stroke(u,691.9f,u+.36f,691.24f,.19f,c);
            }
        }
        // Low-contrast lap edges and fastener recesses under the pilot’s
        // side windows. Both skins have slightly different UV origins.
        for(int side:{-1,1}){
            auto X=[side](F x){return side<0?x:673.5f-x;};
            U edge=bright?0x777880:0x36382c;
            U top=bright?0xc3c3bf:0x767562;
            auto lap=[&](F x1,F y1,F x2,F y2){
                F dx=x2-x1,dy=y2-y1,len=hypotf(dx,dy);
                dx/=len;dy/=len;
                stroke(X(x1),y1,X(x2),y2,.22f,edge);
                stroke(X(x1-dy*.32f),y1+dx*.32f,X(x2-dy*.32f),y2+dx*.32f,.13f,top);
                for(F d=1.75f;d<len-.3f;d+=3.65f){
                    F x=X(x1+dx*d-dy*1.32f),y=y1+dy*d+dx*1.32f;
                    disc(x,y,.275f,edge);
                    disc(x+.035f,y+.09f,.145f,top);
                }
            };
            if(!bright&&id!="USAAFMM"&&id!="Default"&&id!="USAAFGG"&&id!="USAAFSK")continue;
            lap(256,650,302,641);lap(256,673.5f,319,672);
            lap(256,711,325,723);lap(277,637,277,715);
            lap(255,639,255,709);lap(304,673,304,717);
        }
        if(bright&&id!="caccia")for(auto p:{PointF(298.5f,669.5f),PointF(311.5f,693),PointF(375.5f,669.5f),PointF(363,693)}){
            F x=p.X,y=p.Y;
            Pen edge(Color(0xff812131),.88f),outside(Color(0xff545050),.24f);
            g.DrawEllipse(&edge,x-4.47f,y-4.47f,8.94f,8.94f);
            g.DrawEllipse(&outside,x-5.43f,y-5.43f,10.86f,10.86f);
            for(int k=0;k<12;k++){
                F t=k*pi/6;disc(x+6.18f*cosf(t),y+6.18f*sinf(t),.21f,0x50505a);
            }
            // Opening index at the aft edge of the filler ring.
            stroke(x,y+5,x,y+7.3f,.48f,0x732735);
            stroke(x-1.25f,y+6.5f,x,y+5,.36f,0x732735);
            stroke(x+1.25f,y+6.5f,x,y+5,.36f,0x732735);
        }
    }
    void forward(const string& id){
        if(id=="USAAFBF"){
            type(L"Billy’s",71.5f,84.2f,24.3f,6.35f,0x982622,-28,0,0,FontStyleItalic);
            type(L"Filly",75,102.4f,19,6.6f,0x982622,-26,0,0,FontStyleItalic);
        }
        if(id=="USAAFMM"){
            for(int k=0;k<104;k++){
                F t=k*2*pi/104;
                if(cosf(t)<-.69f)continue;
                stroke(108+30.45f*sinf(t),96.3f-30.45f*cosf(t),108+30.45f*sinf(t+.039f),96.3f-30.45f*cosf(t+.039f),.79f,0xece6d1);
            }
            rect(86.5f,117,44.9f,11.9f,0x131723);
            type(L"Miss Mass.",87.6f,119.5f,42.3f,6.2f,0xd6983c,0,.34f,0xc48331);
            for(int row=0;row<3;row++)for(int k=0;k<19;k++){
                if(row==2&&k<8)continue;
                F a=173+3.31f*k,b=97.5f+8.2f*row;
                rect(a-1,b,2,1.25f,0xdadcd6);rect(a-.96f,b+1.73f,1.92f,4.2f,0xdadcd6);disc(a,b+5.86f,.97f,0xdadcd6);
            }
        }
        if(id=="deadbull")type(L"Dead Bull",76.5f,115.4f,76.8f,13.1f,0x8c111a,0,0,0,FontStyleRegular);
        if(id=="yippee"){
            type(L"YIPPEE",41,98,117,23,0xf3efe6,0,3,0x17171b);
            type(L"YIPPEE",83,258,117,23,0xf3efe6,0,3,0x17171b);
        }
        if(id=="USAAFIB"||id=="itsybitsy"){
            type(L"44",26.7f,101,28.5f,18.5f,0xe4e3de);
            type(L"44",199.2f,261,28.5f,18.5f,0xe4e3de);
        }
        if(id=="USAAFVM")type(L"VIRGINIA MARIE",69,76.6f,127,13.45f,0x23232a,0,.35f,0xede9d9,FontStyleRegular);
    }
};


struct Scheme{
    string id;
    Surface image;
    bool alloy,billy,miss,plain,itsy,red,bull,virgin,checks;
    Scheme(string s):id(s),image(src/s/"texture.png"){
        if(image.w!=image.h||(image.w!=1024&&image.w!=2048))throw runtime_error("Bad original "+s);
        billy=s=="USAAFBF";miss=s=="USAAFMM";plain=s=="Default";red=s=="yippee";bull=s=="deadbull";
        itsy=s=="USAAFIB"||s=="itsybitsy";virgin=s=="USAAFVM";checks=s=="370FighterGroup";
        alloy=billy||virgin||itsy||bull||checks||s=="USAAFSS"||s=="early"||s=="caccia"||s=="USAAFDB";
    }
    Pixel base(F x,F y,bool nose)const{
        // Billy's Filly has trim on the port tip only in the legacy sheet.
        // Corresponding UVs on the two sides sum to 1025.4416 layout units.
        // Stop before the first panel joint so the lettering stays on port.
        if(billy && x>957 && y<146){
            F t=smooth((x-957)/2);
            return image.paint(x,y)*(1-t)+image.paint(1025.4416f-x,y)*t;
        }
        F a=min(x,1024-x);
        // Retire the old lettering only inside the new type masks. Retain the
        // original illustrations on both sides, including names and credits.
        if(red&&y>94&&y<125&&((x>37&&x<162)||(x>847&&x<973)))return image.paint(x<512?170:840,y);
        if(itsy&&a>24&&a<59&&y>98&&y<122)return image.paint(x<512?61:964,y);
        if(virgin&&x>68&&x<197&&y>75&&y<91){
            F t=sat((y-75)/16);
            Pixel clear=image.paint(x,75.5f)*(1-t)+image.paint(x<101||x>128?x:133,91)*t;
            return clear;
        }
        if(bull&&y>113&&y<131&&a>75&&a<156&&x<512)return image.paint(x,132);
        if(billy){
            if(x>70&&x<96&&y>73&&y<110){
                Pixel c=image.paint(x,y);
                F t=smooth((c.r-c.g-3)/26);
                if(x<89||y<86||y>92)return c*(1-t)+image.paint(71,y)*t;
            }
            for(auto p:{PointF(778,207),PointF(101,523)}){
                if(x>p.X-2&&x<p.X+57&&y>p.Y-3&&y<p.Y+33)
                    return image.paint(p.X-3,y)*(1-(x-p.X)/57)+image.paint(p.X+58,y)*((x-p.X)/57);
            }
        }
        if(miss&&x>171.5f&&x<234&&y>96.6f&&y<121.8f&&(y<113.3f||x>197))
            return image.paint(235,y);
        Pixel c=image.paint(x,y);
        // Crisp alternating squares in each of the four cooler UV islands.
        if(billy&&y>178&&y<228&&x<495){
            int k=x<135?0:x<257?1:x<380?2:3;
            F left[]={21,157,262,399},right[]={114.5f,252,356.5f,493.5f};
            if(x>left[k]&&x<right[k]&&(c.b-c.r>30||c.r>168)){
                F X=(x-5.9f)/5.96f,Y=(y-182.3f)/6.06f;
                F t=sat(.5f+14*min(abs(X-roundf(X)),abs(Y-roundf(Y)))*(((int(floorf(X))+int(floorf(Y)))&1)?1:-1));
                c=Pixel(59,96,146)*(1-t)+Pixel(221,223,219)*t;
            }
        }
        if(checks&&a<63&&y>63&&y<149&&(c.b-c.r>32||c.r>170)){
            F X=a/6,Y=(y-92)/7;
            F t=sat(.5f+22*min(abs(X-roundf(X)),abs(Y-roundf(Y)))*(((int(floorf(X))+int(floorf(Y)))&1)?1:-1));
            c=Pixel(40,108,154)*(1-t)+Pixel(222,224,222)*t;
        }
        if(plain&&y>626&&y<896){
            F u=min(x,672-x);
            if(u>109&&u<213 && ((y>=796-.109f*u&&y<839+.193f*u)||(y<742&&y>654-.105f*u&&y<697+.193f*u))){
                F d=min(abs(u-140.5f),abs(u-182.f));
                F k=smooth((d-10.26f)*2+.5f);
                c=Pixel(19,19,22)*(1-k)+Pixel(219,217,210)*k;
            }
        }
        return c;
    }
    void bake(const Relief& r,const fs::path& target)const{
        int n=r.n;bool nose=r.nose;
        Ink ink(r);
        if(nose)ink.forward(id);else ink.wings(id);
        ink.g.Flush(FlushIntentionSync);
        Surface color(n,n),orm(n/2,n/2);
        #pragma omp parallel for
        for(int j=0;j<n;j+=2)for(int i=0;i<n;i+=2){
            F x=r.x(i,j),y=r.y(j);
            bool aux=y>=895&&x<636,prop=y>=930&&x>636;
            bool empty=x>775&&y>514&&y<672;
            F grain=noise(x*.6f,y*3.6f),cloud=noise(x*.063f,y*.062f);
            F grain2=noise(x*.24f,y*.7f),stain=0,wear=0;
            // Exhaust follows each engine's aft direction. Oil creeps aft of
            // the service doors. Foot traffic stays near the pod and fillers.
            if(y>=235&&y<650){
                F origins[]={215,719,308,719},levels[]={285,386,493,599};
                for(int k=0;k<4;k++){
                    F u=(x-origins[k])*(k%2?-1:1),v=y-levels[k];
                    if(u<54||u>390||abs(v)>53)continue;
                    F t=u-127;
                    if(t>0){
                        F q=v+11+.045f*t+grain2*1.9f;
                        stain+=expf(-sq(q/(4+.048f*t)))*smooth(t/29)*smooth((229-t)/168)*.145f;
                    }
                    for(F oil:{79,145,229})if(u>oil&&u<oil+56){
                        F t=u-oil;
                        stain+=.29f*expf(-sq((v-29+.117f*(u-121)+grain2*.26f)/(.64f+t*.016f)))*sq(1-t/56);
                    }
                }
            }
            if(y>629&&y<756&&abs(x-336)<75){
                F a=abs(x-336);
                wear=expf(-sq((a-27)/15)-sq((y-702)/36));
                for(auto p:{PointF(37,669),PointF(25,693)}){
                    F d=hypotf(a-p.X,y-p.Y);
                    stain+=.26f*expf(-sq((d-4.3f)/.66f));
                    wear+=.35f*expf(-sq((d-6)/3));
                }
            }
            Pixel avg(0,0,0);
            F recess=0,painted=0;
            for(int v=0;v<2;v++)for(int u=0;u<2;u++){
                int p=(j+v)*n+i+u;
                Pixel c=base(r.x(i+u,j+v),r.y(j+v),nose);
                U mark=ink.layer.px[p];
                F amount=(mark>>24)/255.f;
                c=c*(1-amount)+Pixel(mark)*amount;
                painted+=amount*.25f;
                F h=r.z[p];recess+=max(0.f,-h)*.25f;
                if(!empty&&!aux){
                    F grit=hash2(i+u,j+v);
                    F detail=.90f*grit+grain*.87f+cloud*1.35f+grain2*.8f;
                    F w=wear*(grain2+grit>1.12f?.135f:.021f);
                    c=c*(1-w)+Pixel(179,176,166)*w;
                    // Restrained occlusion beneath panel lips. Grain and
                    // oxidation also vary the finish independently of hue.
                    c=c*(1+min(0.f,h)*.35f-stain*(.83f+.17f*grain2));
                    c=c+Pixel(detail+stain*14,detail+stain*7,detail);
                }
                color.px[p]=c.packed();avg=avg+c*.25f;
            }
            F l=avg.luma(),ch=max({avg.r,avg.g,avg.b})-min({avg.r,avg.g,avg.b});
            F metal=0;
            if(alloy&&!prop&&!aux){
                F silver=smooth((l-62)/49)*smooth((66-ch)/37)*smooth((253-l)/18);
                metal=.56f*silver*(1-painted);
            }
            if(aux&&x>125&&x<255)metal=.5f;
            F rough=.60f+(l<89?.105f:0)-.45f*metal+.042f*cloud+.034f*grain+.02f*grain2;
            if(red)rough-=.16f;
            if(printedBand(x,y))rough=.5f+.037f*cloud;
            if(prop)rough=.54f;
            rough+=.084f*wear+.27f*stain+.26f*recess;
            orm.at(i/2,j/2)=rgb(255-111*recess-33*stain,255*clamp(rough,.29f,.93f),255*metal);
        }
        string stem=nose?"Nose":"texture";
        color.save(target/(stem+".png"));orm.save(target/(stem+"_orm.png"));
    }
    bool printedBand(F x,F y)const{return billy&&x<496&&y>178&&y<228;}
};
int main(int argc,char**argv){
    ULONG_PTR tok;
    GdiplusStartupInput start;
    if(GdiplusStartup(&tok,&start,nullptr)!=Ok)return 1;
    try{
        if(argc<3)throw runtime_error("exterior <staging directory> <livery IDs...>");
        fs::path out=argv[1];
        Relief air(false),nose(true);
        for(auto r:{&air,&nose}){
            r->build();
            r->normal.save(out/"textures"/(r->nose?"Nose_normal.png":"Airframe_normal.png"));
        }
        for(int k=2;k<argc;k++){
            string key=argv[k];cout<<"Baking "<<key<<endl;
            Scheme s(key);
            for(auto r:{&air,&nose})s.bake(*r,out/"liveries"/key);
        }
    }catch(const exception&e){cerr<<e.what()<<endl;return 1;}
    GdiplusShutdown(tok);
}
