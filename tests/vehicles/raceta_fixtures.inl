// CPU-only. Exercise the native submission path without creating a D3D device.
if(mode=="--raceta-fixtures-test"){
    auto m=fleet::loadNative("vehicles/Raceta/Raceta.veh","");
    auto &r=*m.native;
    auto &bank=r.exteriorLights;
    using Ship=fleet::Rig::ShipLamps;
    auto &state=r.cruiserLamps;
    auto check=[](bool ok,string what){if(!ok)throw runtime_error("Cruiser fixtures: "+what);};
    check(bank.lights.size()==62 && bank.physical && bank.searchIndex>=0,"configuration");
    auto device=make_unique<GPU>();
    auto &g=*device;
    fleet::Rig::Pose body{{0,0,12},{}};
    for(auto &n:r.nodes)n.pose=body;
    auto draw=[&](double clock){
        state.clock=clock;
        g.beginObjects();g.lights.clear();
        check(r.drawAircraftLights(g,body,0)==64,"bank allocation");
        check(g.sprites.empty(),"unexpected line sprite");
        for(auto &o:g.opticalSources)check(o.color.z>0,"unresolved point");
    };
    auto on=[&](int index){return g.fixtureRGB[index].w>0;};
    fill(begin(state.gain),end(state.gain),0.);
    draw(.02);
    check(g.opticalSources.empty() && g.lights.empty(),"dark");
    for(int i=0;i<64;++i)check(!on(i),"dark lens");
    fill(begin(state.gain),end(state.gain),1.);
    state.status={0,1,0};
    draw(.02);
    int found=0;
    for(auto &lamp:bank.lights)if(lamp.emitter>=0){
        check(on(lamp.emitter),"off at all-on "+to_string(lamp.emitter));
        ++found;
    }
    check(found==56 && g.wingLens[0].w>0 && g.wingLens[1].w>0,"cover count");
    draw(.11);check(!on(50) && !g.wingLens[0].w,"flash gap");
    draw(.17);check(on(50) && g.wingLens[0].w,"second pulse");
    state.status={1,.28,.008};
    draw(.3);check(on(15) && !on(52) && !on(53) && !on(58),"door interlock");
    state.status={0,1,0};
    fill(begin(state.gain),end(state.gain),0.);
    state.gain[Ship::Search]=1;
    auto &lamp=bank.lights.at(bank.searchIndex);
    auto &head=r.nodes.at(lamp.node);
    for(int i=0;i<=8;i++){
        auto q=dyn::Q::rotation({0,-.19*i,0});
        state.search=q.rotate(lamp.restAxis);
        auto rotation=state.aim(lamp.restAxis);
        check((rotation.rotate(lamp.restAxis)-state.search).length()<1e-7,"gimbal alignment");
        head.pose={body.apply(head.pivot)-rotation.rotate(head.pivot),rotation};
        draw(.3);
        check(g.lights.size()==1 && g.opticalSources.size()==1,"search submission");
        auto &p=g.lights.front().positionRange;
        auto xyz=head.pose.apply(lamp.at);
        check((xyz-dyn::V{p.x,p.z,p.y}).length()<.0001,"moving aperture");
    }
    state.gain[Ship::Search]=0;
    check(r.drawAircraftLights(g,body,0)==128 && on(bank.searchIndex) &&
          !g.fixtureRGB[64+bank.searchIndex].w,"independent banks");
    cout<<"Cruiser fixture submissions passed: 62 records, two pulses, ramp interlocks and nine head poses"<<endl;
    return 0;
}
