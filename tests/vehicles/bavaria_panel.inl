using C=dyn::Automobile::Cluster;
using D=dyn::Automobile::Indicators::Direction;
auto &c=car.cluster;
auto &r=*s.rig;
auto &motor=r.engines.at(car.motor);
check(c.installed && r.images.size()>=4,"cluster and cooked textures");
auto frames=[&](int count){
    for(int i=0;i<count;++i){
        s.accessoryControls(&keys);
        s.carControls(1./60,&keys);
        s.advance(1./60,world);
    }
};
auto press=[&](int key,bool shift=false){
    keys[key]=true;keys[VK_SHIFT]=shift;frames(1);keys={};frames(1);
};
auto on=[&](int i){return !r.nodes.at(c.ids.at(i)).hidden;};
auto sweep=[&](string name){
    for(auto &section:r.sections)if(section.name==name){
        check(section.nodes.size()==1 && section.visualMap.has_value(),name+" binding");
        return section.visualMap->evaluate(section.input);
    }
    throw runtime_error("missing needle "+name);
};
frames(4);
for(int i=0;i<C::Count;++i){
    check(!on(i),"cold icon "+to_string(i));
    check(any_of(r.batches.begin(),r.batches.end(),[&](auto &b){return b.node==c.ids[i] && !b.glass && b.count>=6;}),"icon geometry "+to_string(i));
}
check(abs(sweep("FuelNeedle")+91)<.1 && sweep("CoolantNeedle")==0,"cold gauges");
press('J');check(on(C::Low) && !on(C::High),"low");
press('K');check(!on(C::Low) && on(C::High),"high");
press('J');check(!on(C::Low) && !on(C::High),"master off");
press('K',true);check(on(C::Fog),"fog");
press('P');check(r.parking && on(C::Park),"park");
press('P');check(!r.parking && !on(C::Park),"release");
car.turnSignals.toggle(D::Left);frames(2);
check(on(C::Left)&&!on(C::Right)&&!on(C::Hazard),"left");
car.turnSignals.toggle(D::Right);frames(2);
check(!on(C::Left)&&on(C::Right),"right");
car.turnSignals.toggle(D::Off);frames(2);
check(on(C::Left)&&on(C::Right)&&on(C::Hazard),"hazard on");
frames(22);check(!on(C::Left)&&!on(C::Right)&&!on(C::Hazard),"hazard off");
car.turnSignals={};
keys['S']=true;frames(7);
for(int i=0;i<C::Count;++i)check(on(i),"lamp test "+to_string(i));
frames(60);keys={};frames(60);
check(car.running && on(C::Belt) && !on(C::Engine) && !on(C::Fuel),"running");
press('B',true);check(!on(C::Belt),"buckle");
motor.pounds=motor.capacity*.5;frames(2);
check(abs(sweep("FuelNeedle")+45.5)<.2,"half tank");
motor.pounds=motor.capacity*.14;frames(2);check(on(C::Fuel),"reserve");
double old=car.brightness;press(VK_OEM_MINUS,true);check(car.brightness<old,"dimmer");
for(auto &node:r.nodes)if(car.indicators.count(node.name))
    check(node.hidden==(car.indicators.at(node.name)!=v.gear),"neutral");
check(car.indicators.size()==7,"gear glyphs");
for(int gear=-1;gear<=5;gear++){
    v.gear=gear;
    r.evaluate({},v,s.origin,s.environment(),0);
    int lit=0;
    for(auto &node:r.nodes)if(car.indicators.count(node.name) && !node.hidden){
        check(car.indicators.at(node.name)==gear,"gear glyph mismatch");
        ++lit;
    }
    check(lit==1,"gear visibility");
}
v.gear=0;
auto &wheel=v.spec.wheels.at(0);
double rpm=motor.rpm,rate=wheel.rate;
wheel.rate=130./3.6/wheel.radius;
motor.rpm=4000;
r.evaluate({},v,s.origin,s.environment(),0);
check(abs(sweep("KMH")+115.08)<.5 && abs(sweep("RPM")+109)<.1,"mid-scale speed and RPM");
wheel.rate=rate;motor.rpm=rpm;
check(!car.panelLamps(.15,false)[C::Fuel] && car.panelLamps(.149,false)[C::Fuel],"reserve threshold");
press('P');
check(r.evaluate({},v,s.origin,s.environment(),0).brake==1,"parking brake demand");
press('P');
for(int i=0;i<6000;i++)c.advance(.1,20,false,true,.35,.24,12);
frames(2);
check(c.coolant>87 && c.coolant<100 && sweep("CoolantNeedle")<-40,"warm coolant");
cout<<"Coolant "<<c.coolant<<" C, fuel "<<sweep("FuelNeedle")<<" deg, tach "<<sweep("RPM")<<" deg"<<endl;
c.coolant=118;frames(2);check(on(C::Engine),"hot");
for(int i=0;i<9000;i++)c.advance(.1,20,false,false,0,0,0);
check(c.coolant<75,"cool down");
c.advance(.01,20,true,false,0,0,0);
for(int i=0;i<45;i++)c.advance(.1,20,true,false,0,0,0);
check(car.panelLamps(.5,false)[C::Engine],"failed start");
c.advance(.1,20,false,true,.1,0,0);
check(!car.panelLamps(.5,false)[C::Engine],"restart");
cout<<"Bavaria dashboard passed"<<endl;
return 0;
