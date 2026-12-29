// Included inside --carrier-test --bridge. Use real station coordinates,
// independent of hull pitch and roll, for CPU-only portal regressions.
auto &visibility=s.rig->shipDetail.visibility;
check(!visibility.batchGroups.empty(),"ship visibility metadata");
auto groupBit=[&](string name){
    auto &names=visibility.names;
    auto i=find(names.begin(),names.end(),name);
    check(i!=names.end(),"missing compartment "+name);
    return uint64_t{1}<<(i-names.begin());
};
auto at=[&](double x,double y,double z,bool vr=false){
    visibility.update({y-34.83864,-35.38057-x,z+40.492},vr,1.);
    return visibility.stats.visible;
};
auto outside=groupBit("Outside"),stairs=groupBit("Stairs"),bay=groupBit("Hangar");
for(bool vr:{false,true}){
    auto mid=at(-10,-6.11,-16.55,vr);
    check((mid&groupBit("Passage")) && (mid&stairs) && !(mid&bay),"passage dogleg occlusion");
    auto lower=at(-22,-9.02,-29.04,vr);
    check((lower&bay) && (lower&groupBit("Lower")),"hangar exit");
    auto closed=at(2,-2,-7.51,vr);
    check((closed&groupBit("Room4")) && (closed&stairs) && !(closed&outside),"briefing room");
    auto window=at(-3.7,-.35,-4.43,vr);
    check((window&outside) && (window&groupBit("Room5")),"lookout glazing");
    for(int floor=2;floor<=8;++floor){
        string room="Room"+to_string(floor);
        auto aft=groupBit("Aft"+to_string(floor)),cabin=groupBit("Cabin"+to_string(floor));
        double eye=stops[8-floor]+1.62;
        check((at(4.5,-14.68,eye,vr)&(aft|cabin))==(aft|cabin),"aft cross passage "+room);
        check((at(1.72,-17,eye,vr)&(aft|cabin))==(aft|cabin),"aft station "+room);
        check(!(at(-80,-17,eye,vr)&cabin),"closed exterior hatch "+room);
        if(floor>=6)check((at(6.54,-16.45,eye,vr)&aft)!=0,"gallery hatch "+room);
        for(double y:{-6.,-5.4,-5.,-4.4})
            check((at(1.76,y,stops[8-floor]+1.62,vr)&(stairs|groupBit(room)))==(stairs|groupBit(room)),
                  "portal boundary "+room);
    }
}
check(at(-2.16,-2,-13.53,true)&outside,"padded compartment must preserve exterior");
check(!(at(-22,-11,-17.5,true)&bay),"lower landing occludes hangar detail");
check(at(1.76,-5.42,.9,true)&groupBit("Room7"),"VR door overlap");
check((at(0,0,1.6)&outside)!=0,"helm windows");
auto detailed=visibility.groups;
at(-150,0,1.6);
bool reduced=false;
for(size_t i=0;i<detailed.size();++i)if(detailed[i].range>0 && detailed[i].inRange && !visibility.groups[i].inRange)reduced=true;
check(reduced,"distant fittings tier");
visibility.update(s.rig->seat,false,1);
bool profiling=GetEnvironmentVariableW(L"TRUMAN_PROFILE",nullptr,0)!=0;
ofstream shipCsv;
if(profiling){
    shipCsv.open("build/truman-visibility.csv");
    check(bool(shipCsv),"visibility CSV");
    shipCsv<<"view,filter,gpu_median_ms,gpu_p95_ms,prepare_median_ms,meshes,triangles,mesh_calls,shadow_calls,ship_batches,ship_triangles,culled_batches,detail_rejects,cells\n";
}
auto sampleVisibility=[&](const string &name){
    // Pair within a viewpoint; alternate ordering to distribute clock changes.
    vector<double> render[2],prepare[2];
    for(int i=0;i<36;++i)for(int k=0;k<2;++k){
        int state=k^(i&1);
        visibility.enabled=state!=0;
        auto begin=simperf::Clock::now();
        scene.draw(camera,gpu,world,false);
        double cpu=simperf::ms(begin,simperf::Clock::now());
        auto elapsed=gpu.render(target.Get(),camera.frame(world,1.6f,0));
        if(i>=6){render[state].push_back(elapsed);prepare[state].push_back(cpu);}
        if(i!=35)continue;
        sort(render[state].begin(),render[state].end());
        sort(prepare[state].begin(),prepare[state].end());
        size_t tris=0;
        for(auto &mesh:gpu.meshes)tris+=mesh.count/3;
        shipCsv<<name<<','<<state<<','<<render[state][15]<<','<<render[state][28]<<','<<prepare[state][15]
               <<','<<gpu.meshes.size()<<','<<tris<<','<<gpu.meshCalls<<','<<gpu.shadowCalls<<',';
        if(state){
            auto &c=visibility.stats;
            shipCsv<<c.batches<<','<<c.triangles<<','<<c.culled<<','<<c.reduced<<',';
            for(auto bits=c.visible;bits;bits&=bits-1)shipCsv<<visibility.names[countr_zero(bits)]<<' ';
        }else shipCsv<<",,,,all";
        shipCsv<<'\n';
    }
    visibility.enabled=true;
};
