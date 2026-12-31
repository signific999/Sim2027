// CPU submission check. The GPU object is not initialized and never draws.
{
    auto g=make_unique<GPU>();
    auto eye=s.origin;
    eye.mounted=true;
    int oldDriver=sc.occupied,oldView=sc.viewed;
    sc.occupied=sc.viewed=sc.roverIndex;
    sc.scoutGuidance(*g,eye,true);
    auto &feed=g->feeds.views[5];
    check(g->feeds.enabled&&feed.width==512&&feed.height==240,"rear feed");
    check(g->surveyScreen.size()==512*320,"dock raster");
    auto pixels=g->surveyScreen.begin()+512*80;
    auto transparent=count(pixels,g->surveyScreen.end(),0u);
    check(transparent>512*120&&transparent<512*240-100,"projected wheel paths and camera cutout");
    auto surfaces=[&](int mode){
        return count_if(g->parts.begin(),g->parts.end(),[&](auto &part){return part.z.w==mode;});
    };
    check(surfaces(-2)==34&&surfaces(-3)==2&&surfaces(-1)==1&&g->lights.size()==2,"deck, locator and station illumination");
    g->beginObjects();g->surveyScreen.assign(512*320,0x234567u);
    sc.scoutGuidance(*g,eye,true);
    check(!g->feeds.enabled&&surfaces(-1)==0&&g->surveyScreen.front()==0x234567u,"survey map priority");
    g->beginObjects();
    auto yaw=c.yaw;c.yaw=180;
    sc.scoutGuidance(*g,eye,false);
    check(g->feeds.enabled&&g->parts.back().z.x==1,"nose-first camera");
    c.yaw=yaw;
    g->beginObjects();sc.viewed=sc.occupied=-1;eye.mounted=false;
    sc.scoutGuidance(*g,eye,false);
    check(!g->feeds.enabled&&surfaces(-1)==0&&surfaces(-3)==2,"station without stale camera");
    sc.viewed=oldView;sc.occupied=oldDriver;
}
