if(mode=="--launcher-map-test"){
    // Capture the globe both before and after the startup dialog's GDI overlays.
    namespace fs=std::filesystem;
    using planet::earth::TileCatalog;
    fs::path output="build/launcher-map";
    fs::create_directories(output);
    TileCatalog empty(output/"absent");
    Launch options;
    launcher::Panel panel{options};
    ofstream report(output/"views.csv");
    report<<"view,lon,lat,zoom,side,changed_pixels,ms\n"<<setprecision(14);
    auto capture=[&](string id,string name,double zoom,const TileCatalog *catalog=nullptr,bool navigate=false){
        options.selectLocation(placeIndex(id));
        options.start.wYear=2026;
        options.start.wMonth=6;
        options.start.wDay=21;
        panel.center();
        if(catalog){
            // Midnight in Zurich puts the date-line fixture in daylight.
            options.start.wHour=0;
            panel.lon=179.999*rad;
            panel.lat=0;
        }
        panel.zoom=zoom;
        if(navigate){
            // Follow real map clusters until the runway has its own pin.
            // The final single-pin action would open the interactive dialog.
            panel.resetTrail();
            for(int step=0;step<12;++step){
                HDC dc=CreateCompatibleDC(nullptr);
                panel.drawMap(dc,0,0,panel.side);
                DeleteDC(dc);
                auto pin=find_if(panel.markers.begin(),panel.markers.end(),[&](const auto &m){
                    return find(m.ids.begin(),m.ids.end(),options.location)!=m.ids.end();
                });
                if(pin==panel.markers.end())throw runtime_error("Lost startup pin "+id);
                if(pin->ids.size()==1 || panel.zoom>=panel.maxZoom)break;
                if(panel.hit(pin->pos)!=int(pin-panel.markers.begin()))throw runtime_error("Ambiguous pin "+id);
                panel.pick(nullptr,pin->pos);
            }
            panel.center();
            panel.frameRunways();
            zoom=panel.zoom;
            if(zoom<=1)throw runtime_error("No startup zoom "+id);
        }
        panel.globe(&empty);
        auto baseline=panel.pixels;
        auto begin=GetTickCount64();
        panel.globe(catalog);
        auto elapsed=GetTickCount64()-begin;
        int changed=0;
        for(size_t i=0;i<baseline.size();++i)changed+=baseline[i]!=panel.pixels[i];
        report<<name<<','<<panel.lon/rad<<','<<panel.lat/rad<<','<<zoom<<','<<panel.side<<','<<changed<<','<<elapsed<<endl;
        ofstream image(output/(name+".bgra"),ios::binary);
        if(!image.write(reinterpret_cast<const char*>(panel.pixels.data()),panel.pixels.size()*4))
            throw runtime_error("Writing launcher preview "+name);
        if(catalog)return;
        BITMAPINFO info{};
        auto &h=info.bmiHeader;
        h.biSize=sizeof(h); h.biWidth=panel.side; h.biHeight=-panel.side;
        h.biPlanes=1; h.biBitCount=32;
        void *bits=nullptr;
        HDC dc=CreateCompatibleDC(nullptr);
        auto map=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dc || !map)throw runtime_error("Cannot capture globe overlays");
        auto old=SelectObject(dc,map);
        memcpy(bits,panel.pixels.data(),panel.pixels.size()*4);
        panel.drawMap(dc,0,0,panel.side);
        GdiFlush();
        ofstream marked(output/(name+"-pins.bgra"),ios::binary);
        marked.write(static_cast<const char*>(bits),panel.pixels.size()*4);
        SelectObject(dc,old);
        DeleteObject(map);
        DeleteDC(dc);
        if(!marked || panel.markers.empty())throw runtime_error("Missing launcher markers "+name);
    };
    auto installed=[](string id){
        return any_of(places.begin(),places.end(),[&](const auto &p){return id==p.id;});
    };
    for(string id:{"lszh","lszh14","lszh28","kogd","ksvr","kbtf","klgu","khcr","kbmc","kspk","42u","ktvy","kenv",
                   "kslc16l","kpvu","oahu","phnl"})if(installed(id))capture(id,id,16000);
    for(string id:{"zurich","lucerne","eiger","matterhorn","tremola"})capture(id,id,3000);
    for(string id:{"kogd","klgu","kbmc","42u","kenv"})if(installed(id))capture(id,id+"-approach",1300);
    for(string id:{"lszh","kogd","ksvr","kbtf","klgu","khcr","kbmc","kspk","42u","ktvy","kenv"})
        if(installed(id))capture(id,id+"-route",1,nullptr,true);
    if(installed("lszh"))for(int z:{1,100,250,750,2000,4500,7000,30000})
        capture("lszh","swiss-"+to_string(z),z);
    if(fs::is_directory(output/"fixture")){
        TileCatalog fixture(output/"fixture");
        if(fixture.layers.size()!=2)throw runtime_error("Unexpected preview fixture catalog");
        capture("zurich","fixture",16000,&fixture);
        capture("zurich","fixture-mid",8000,&fixture);
        capture("zurich","fixture-low",4000,&fixture);
    }
    cout<<"Rendered startup globe previews in "<<output<<endl;
    return 0;
}
