#pragma once
namespace resume {
// Only a fresh press after presentation may release a paused session.
// Wait for key-up so Enter cannot also operate a cockpit control.
struct Hold {
    bool paused, presented=false, armed=false, release=false;
    void message(const MSG &m){
        if(!paused)return;
        if(m.message==WM_KILLFOCUS)armed=false;
        if(m.wParam!=VK_RETURN)return;
        if(m.message==WM_KEYDOWN && !(m.lParam&(1LL<<30)))armed=presented;
        if(m.message==WM_KEYUP && exchange(armed,false))release=true;
    }
    template<class Time> void tick(Time now,Time &start,double seconds,double &dt){
        if(!paused)return;
        // Rebase even across output switches, which reset the render timer.
        start=now-chrono::duration_cast<typename Time::duration>(chrono::duration<double>(seconds));
        if(release){release=false;paused=false;dt=0;}
    }
};

// Backspace restores the scenario, including its authored pause preference.
// Rebuild before replacing a live scene so an invalid file on disk is recoverable.
inline Hold restartScenario(const Launch &config,const pilot::Actor &actor,pilot::Scene &scene,
                            World &world,GPU &gpu,Camera &camera,sea::Controls &water,bool paused){
    auto fresh=make_unique<pilot::Scene>();
    fresh->init(config,world,actor);
    sea::Controls initial;
    initial.start(config.scenario,config.weather);
    water=initial;
    scene=move(*fresh);
    camera=scene.walker;
    gpu.waterTime=world.waterTime=0;
    gpu.seaState=world.seaState=config.seaState;
    gpu.cloudOrigin={};
    gpu.rippleOrigin={};
    return Hold{paused || scene.startPaused};
}

// Rasterize the short hint once. The existing HUD draws the horizontal
// runs after tone mapping, on both desktop and OpenXR swapchains.
inline const vector<RECT>& hintRuns(){
    static const auto runs=[]{
        vector<RECT> result;
        BITMAPINFO info{};
        auto &b=info.bmiHeader;
        b.biSize=sizeof b;b.biWidth=480;b.biHeight=-52;b.biPlanes=1;b.biBitCount=32;
        HDC dc=CreateCompatibleDC(nullptr);
        if(!dc)return result;
        void *bits=nullptr;
        HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(bitmap){
            auto old=SelectObject(dc,bitmap);
            auto font=CreateFontA(-16,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,NONANTIALIASED_QUALITY,0,"Segoe UI");
            auto prior=SelectObject(dc,font);
            PatBlt(dc,0,0,480,52,BLACKNESS);
            SetTextColor(dc,RGB(255,255,255));SetBkMode(dc,TRANSPARENT);
            RECT top{0,3,480,26},bottom{0,26,480,49};
            DrawTextA(dc,"PAUSED     Check controls before continuing",-1,&top,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            DrawTextA(dc,"Enter   Resume       Ctrl+Tab   Switch VR       Esc   Exit",-1,&bottom,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            GdiFlush();
            for(int y=0;y<52;++y){
                auto row=static_cast<DWORD*>(bits)+480*y;
                for(int x=0;x<480;){
                    if(!row[x]){++x;continue;}
                    int left=x++;
                    while(x<480 && row[x])++x;
                    result.push_back({left,y,x,y+1});
                }
            }
            SelectObject(dc,prior);DeleteObject(font);
            SelectObject(dc,old);DeleteObject(bitmap);
        }
        DeleteDC(dc);
        return result;
    }();
    return runs;
}
inline void hint(GPU &gpu,float cx,float cy,float sx,float sy){
    gpu.hud.clear();
    auto rect=[&](float x,float y,float w,float h,XMFLOAT4 color){
        gpu.hud.push_back({{cx+x*sx,cy-y*sy,0,3},{w*sx/2,0,0,0},{0,h*sy/2,0,0},{},color});
    };
    rect(0,0,480,52,{.008f,.016f,.03f,.92f});
    for(auto &r:hintRuns())
        rect((r.left+r.right)*.5f-240,r.top-25.5f,float(r.right-r.left),1,
             r.top<26?XMFLOAT4{.22f,.94f,.85f,1}:XMFLOAT4{1,1,1,1});
}
inline void desktopHint(GPU &gpu,float width,float height){
    float scale=min(width/500.f,max(1.f,roundf(height/900.f)));
    hint(gpu,0,-1+84*scale/height,2*scale/width,2*scale/height);
}
inline void eyeHint(GPU &gpu,const Frame &eye){
    auto f=eye.frustum;
    float x=2/(f.y-f.x),y=2/(f.w-f.z);
    hint(gpu,-(f.x+f.y)*x/2,(-.32f-(f.z+f.w)/2)*y,.00165f*x,.00165f*y);
}
}
