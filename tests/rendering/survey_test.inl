// Inside --planet-test after w.init for Moon and Mars. Force a late page,
// then cross the date line and return to the original settlement.
if(planet::earth::shared && !w.local.empty()){
    auto prior=w.patch.pixels;
    double ground=w.ground(w.siteLon(),w.siteLat());
    auto waitPage=[&](double x,double y){
        auto timeout=chrono::steady_clock::now()+chrono::seconds(10);
        do{
            w.stream(g,x,y,0);
            if(chrono::steady_clock::now()>timeout)throw runtime_error("Planet survey publication timed out");
            Sleep(1);
        }while(w.patchWork.valid()||!w.patch.active);
        if(World::patchDistance(w.patch,x,y)>1.01||!g.textures[4]||
           g.textures[4]->GetDesc().Format!=DXGI_FORMAT_R32_FLOAT)
            throw runtime_error("Incorrect planetary survey publication");
    };
    w.stream(g,30.,32.,0);
    waitPage(179.875,0.);
    if(!w.discarded || !w.published)throw runtime_error("Expected stale elevation rejection");
    w.stream(g,-179.875,0.,0);
    if(w.patchWork.valid())throw runtime_error("Spurious date line upload");
    waitPage(w.siteLon(),w.siteLat());
    if(prior!=w.patch.pixels||abs(w.ground(w.siteLon(),w.siteLat())-ground)>.001)
        throw runtime_error("Changed planetary elevation after page cycling");
}
