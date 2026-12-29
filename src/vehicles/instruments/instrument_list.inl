// Vertex-independent vector instruments. Dimensions are millimetres on the
// primary fascia. A primitive may cover several tiles but is stored only once.
struct InstrumentList {
    using F=XMFLOAT4;
    vector<F> words;
    vector<vector<unsigned>> bins=vector<vector<unsigned>>(5100);
    int panel=0;
    // Only transform the instrument area. Input, buttons and HUD stay in
    // physical coordinates. The three primitive kinds share XY and extents.
    bool compact=false;
    float compactScale=.75f,compactLeft=150;
    static vector<F> font(){
        constexpr int W=384,H=240;
        BITMAPINFO info{};auto &h=info.bmiHeader;h.biSize=sizeof h;
        h.biWidth=W;h.biHeight=-H;h.biPlanes=1;h.biBitCount=32;
        HDC dc=CreateCompatibleDC(nullptr);
        unsigned *bits=nullptr;
        auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
        if(!dc || !dib || !bits){if(dc)DeleteDC(dc);if(dib)DeleteObject(dib);throw runtime_error("Instrument typeface");}
        auto old=SelectObject(dc,dib);
        auto face=CreateFontW(-34,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,NONANTIALIASED_QUALITY,0,L"Consolas");
        auto prior=SelectObject(dc,face);SetTextColor(dc,RGB(255,255,255));SetBkColor(dc,0);
        fill_n(bits,W*H,0u);
        for(int i=0;i<96;i++){
            char c=char(32+i);
            RECT cell{(i%16)*24,(i/16)*40,(i%16+1)*24,(i/16+1)*40};
            DrawTextA(dc,&c,1,&cell,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        }
        GdiFlush();
        vector<F> result(W*H/16);
        auto out=reinterpret_cast<unsigned char*>(result.data());
        for(int y=0;y<H;y++)for(int x=0;x<W;x++){
            bool on=bits[y*W+x]!=0;int best=64;
            for(int j=max(y-y%40,y-8);j<=min(y-y%40+39,y+8);j++)
                for(int i=max(x-x%24,x-8);i<=min(x-x%24+23,x+8);i++)
                    if((bits[j*W+i]!=0)!=on)best=min(best,(i-x)*(i-x)+(j-y)*(j-y));
            out[y*W+x]=static_cast<unsigned char>(128+(on?1:-1)*int((sqrt(double(best))-.5)*16));
        }
        SelectObject(dc,prior);SelectObject(dc,old);DeleteObject(face);DeleteObject(dib);DeleteDC(dc);
        return result;
    }
    void begin(){
        static const auto sdf=font();
        words.resize(5768+5100);copy(sdf.begin(),sdf.end(),words.begin()+8);
        for(auto &v:bins)v.clear();
    }
    void add(F a,F b,double l,double t,double r,double d){
        if(compact){
            auto x=[&](double u){return compactLeft+compactScale*u;};
            auto y=[&](double v){return 38+compactScale*(v-38);};
            a.x=float(x(a.x));a.y=float(y(a.y));a.z*=compactScale;a.w*=compactScale;
            // Give small text a little more cap height without changing its advance.
            if(compactScale<.7f&&b.x>=32){a.y-=a.w*.1f;a.w*=1.2f;}
            if(b.x>0&&b.x<32&&b.y>0)b.y=max(.55f,b.y*compactScale);
            l=x(l);r=x(r);t=y(t);d=y(d);
        }
        int h=panel==4?680:340;
        if(r<0||l>1200||d<0||t>h)return;
        unsigned id=unsigned(words.size());
        words.push_back(a);words.push_back(b);
        for(int y=max(0,int((t-3)/20));y<=min(h/20-1,int((d+3)/20));y++)
            for(int x=max(0,int((l-3)/24));x<=min(49,int((r+3)/24));x++)
                bins[850*panel+y*50+x].push_back(id);
    }
    void finish(){
        unsigned ix=unsigned(words.size()*4);
        for(size_t i=0;i<bins.size();i++){
            auto &bin=bins[i];
            words[5768+i]={float(ix),float(ix+bin.size()),0,0};
            for(auto id:bin){
                if(!(ix%4))words.push_back({});
                auto &w=words.back();
                switch(ix++%4){case 0:w.x=float(id);break;case 1:w.y=float(id);break;case 2:w.z=float(id);break;default:w.w=float(id);}
            }
        }
    }
    void box(double x,double y,double w,double h,unsigned c,double alpha=1){
        if(w<=0||h<=0)return;
        add({float(x+w/2),float(y+h/2),float(w/2),float(h/2)},{0,0,float(c),float(alpha)},x,y,x+w,y+h);
    }
    void line(double x,double y,double u,double v,unsigned c,double width=1.6,double alpha=1){
        add({float(x),float(y),float(u-x),float(v-y)},{1,float(width*.5),float(c),float(alpha)},
            min(x,u)-width,min(y,v)-width,max(x,u)+width,max(y,v)+width);
    }
    void ring(double x,double y,double r,unsigned c,double w=1.6,double alpha=1){
        add({float(x),float(y),float(r),0},{2,float(w*.5),float(c),float(alpha)},x-r-w,y-r-w,x+r+w,y+r+w);
    }
    void text(double x,double y,string s,unsigned c,double size=17,int align=0){
        double advance=size*.5;
        x-=s.size()*advance*align*.5;
        for(unsigned char ch:s){
            if(ch>32 && ch<128)add({float(x-size*.05),float(y-size*.5),float(size*.6),float(size)},
                {float(ch),0,float(c),1},x-size*.05,y-size*.5,x+size*.55,y+size*.5);
            x+=advance;
        }
    }
};
