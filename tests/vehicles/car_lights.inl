// Exercise the same cold parked scene as the walk-around. Subsequent
// lighting states are local to this test, independent of user input.
config.selectScenario("CarLights.xml");
actor.load("actors/Actor1.XML");
scene.init(config, world, actor);
auto require=[](bool ok,const string &what){
    if(!ok) throw runtime_error("Car lighting: "+what);
};
require(scene.units.size()==2 && scene.occupied<0,"expected two parked cars and a pedestrian");
using Auto=dyn::Automobile;
using D=Auto::Indicators::Direction;
using I=Auto::LightInput;
for(auto &unit:scene.units){
    auto &s=*unit.sim;
    require(unit.parked && s.rig && s.rig->car.active(),unit.id+" parked drivetrain");
    auto &car=s.rig->car;
    auto &sig=car.turnSignals;
    auto on=[&](I::Kind k){return car.lightPower({k,{}},false,false);};
    require(on(I::Running) && !on(I::DRL) && car.switches.at("Headlamps"),unit.id+" initial lamps");
    if(unit.id=="Corvette"){
        auto &aux=s.rig->auxiliary;
        require(aux[0].accessory=="Headlamps" && aux[1].accessory=="HighBeam","auxiliary switch mapping");
        array<bool,256> keys{};
        keys['J']=true;
        s.accessoryControls(&keys,{true,true});
        require(!car.switches.at("Headlamps") && car.switches.at("HighBeam"),"simultaneous keyboard and auxiliary");
        keys.fill(false);
        s.accessoryControls(&keys,{true,true});
        require(car.switches.at("Headlamps") && !car.switches.at("HighBeam"),"auxiliary switch return");
        auto invalid=s.model.options;
        invalid.inputActions["Auxiliary2"]={"ToggleAccessory","MissingSwitch"};
        bool rejected=false;
        try{s.rig->resolveAuxiliary(invalid);}
        catch(const runtime_error &e){rejected=string(e.what()).find("MissingSwitch")!=string::npos;}
        require(rejected && aux[1].accessory=="HighBeam","invalid switch damaged existing binding");
    }
    auto tap=[&](int k,bool shifted){
        array<bool,256> state{};
        state[k]=true;
        state[VK_SHIFT]=shifted;
        s.accessoryControls(&state);
        s.accessoryControls(&state);
        state.fill(false);
        s.accessoryControls(&state);
    };
    tap('J',false);
    bool running=car.running;
    car.running=true;
    require(on(I::DRL) && !on(I::Running),unit.id+" daylight");
    car.running=false;
    tap('J',true);
    require(!on(I::DRL) && on(I::Running) && !car.switches.at("Headlamps"),unit.id+" parking");
    tap('J',true);
    tap('J',false);
    car.running=running;
    sig.toggle(D::Left);
    require(on(I::SignalLeft) && !on(I::SignalRight),unit.id+" left");
    sig.advance(.4);
    require(on(I::LeftActive) && !on(I::SignalLeft),unit.id+" off phase");
    sig.toggle(D::Right);
    require(on(I::SignalRight) && !on(I::LeftActive),unit.id+" direction change");
    sig.toggle(D::Off);
    require(on(I::SignalLeft) && on(I::SignalRight),unit.id+" hazards");
    sig.advance(.4);
    require(!on(I::SignalLeft) && !on(I::SignalRight),unit.id+" synchronized dark phase");
    sig.toggle(D::Off);
    require(on(I::SignalRight) && !on(I::SignalLeft),unit.id+" hazard release");
    sig.toggle(D::Right);
    for(auto channel:{I::DRL,I::Running,I::Brake,I::Reverse,I::SignalLeft,I::SignalRight}){
        require(any_of(car.fixtures.begin(),car.fixtures.end(),[&](auto &f){
            return f.lens>=0 && f.source.kind==channel;
        }),unit.id+" missing lens channel "+to_string(int(channel)));
    }
}
auto target=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,1600,900,1,1,gpu.format,
                     {1,0},D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                     D3D12_RESOURCE_STATE_COMMON);
filesystem::create_directories("build/car-lights");
auto start=scene.walker;
auto shot=[&](string label,double hour,double east,double north,double yaw,double pitch,double zoom){
    scene.walker=start;
    scene.walker.translate(east,north-8);
    scene.walker.yaw=yaw*::rad;
    scene.walker.pitch=pitch*::rad;
    scene.hours=hour;
    scene.zoom=zoom;
    scene.draw(camera,gpu,world,false);
    gpu.render(target.Get(),camera.frame(world,16.f/9,2));
    dump(gpu,target,"build/car-lights/"+label+".rgba");
    cout<<label<<" lights "<<gpu.lights.size()<<endl;
};
shot("low",7,0,8,180,-8,1.35);
require(count_if(gpu.lights.begin(),gpu.lights.end(),[](const auto &l){
    return l.positionRange.w>20 && l.radianceSize.w>0;
})>=4,"missing paired low beams");
shot("dusk",11.8,0,8,180,-8,1.35);
shot("tail",7,0,-8,0,-8,1.35);
shot("bavaria",19,-3.85,5.8,156,-12,1.9);
shot("corvette",19,3.85,5.8,204,-12,1.9);
for(auto &unit:scene.units) {
    auto &car=unit.sim->rig->car;
    car.switches.at("HighBeam")=true;
    if(car.switches.count("Fog"))car.switches.at("Fog")=true;
}
shot("high",7,0,8,180,-8,1.35);
for(auto &unit:scene.units){
    auto &car=unit.sim->rig->car;
    for(auto &[key,value]:car.switches)value=false;
    car.running=true;
}
shot("day",19,0,8,180,-8,1.35);
for(auto &unit:scene.units)unit.sim->rig->car.turnSignals.toggle(D::Off);
shot("hazards",11.8,0,8,180,-8,1.35);
for(auto &unit:scene.units){
    auto &s=*unit.sim;
    s.rig->car.turnSignals.toggle(D::Off);
    s.vehicle.gear=-1;
    bool found=false;
    for(auto &section:s.rig->sections) if(section.target=="MainBrakes"){
        section.value=1;
        found=true;
    }
    require(found,unit.id+" missing main brake");
}
shot("stop-reverse",7,0,-8,0,-8,1.35);
return 0;
