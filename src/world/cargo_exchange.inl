// The spare session holds the other pre-cooked mesh and its stationary module.
// It is never added as another flying unit and never advances ship physics.
shared_ptr<Session> standby;
void initExchange(const Element &root,const Camera &anchor,World &w,const Launch &config){
    auto &slot=root.child("parkedCargo");
    if(slot.tag.empty()){initCargo(w);return;}
    if(count_if(root.children.begin(),root.children.end(),[](auto &e){return e.tag=="parkedCargo";})!=1)
        throw runtime_error("One parked cargo slot supported");
    int index=-1;
    for(int i=0;i<int(units.size());++i)if(units[i].id==slot.attr("carrier"))index=i;
    string selection=slot.attr("selection");
    if(index<0||!units[index].sim->cargo.modular||
       find(config.vehicles.begin(),config.vehicles.end(),selection)==config.vehicles.end())
        throw runtime_error("Unknown parked cargo selection or carrier");
    auto &ship=*units[index].sim;
    auto locationOnSite=location(slot,anchor);
    if(w.water(locationOnSite.lon,locationOnSite.lat).wet()||
       !w.traversable(locationOnSite.lon,locationOnSite.lat))
        throw runtime_error("Park cargo on dry ground");
    standby=make_shared<Session>(selection,locationOnSite,w);
    if(!standby->cargo.modular||standby->rig->mountPod.carrier!=ship.rig->mountPod.carrier ||
        (standby->rig->bay.mesh>=0)==(ship.rig->bay.mesh>=0))
        throw runtime_error("Expected alternate pod on the same carrier");
    auto &spare=*standby;
    if(delta(ship.origin,spare.origin).length()<30)throw runtime_error("Park cargo at least 30 m away");
    bool parkedScout=spare.rig->bay.mesh>=0;
    if(parkedScout)swap(units[index].sim,standby);
    initCargo(w);
    if(parkedScout)swap(units[index].sim,standby);
    units[roverIndex].sim->platform=&ship;
    auto &p=spare.cargo;
    p.site=spare.origin;p.orientation=spare.vehicle.body.attitude;
    p.detached=spare.rig->mountPod.detached=spare.rig->mountPod.only=true;
    p.exchangeable=ship.cargo.exchangeable=true;
    p.coupled=ship.cargo.coupled=true;
}
void selectPod(Session &h){
    auto &other=*standby;
    size_t view=h.rig->view;
    swap(h.cargo,other.cargo);
    swap(h.rig,other.rig);
    h.model.native=h.rig;other.model.native=other.rig;
    h.rig->mountPod.only=false;other.rig->mountPod.only=true;
    h.rig->selectView(view);
    h.mechanisms(0);
    h.cargo.confirm=false;h.cargo.notice.clear();h.cargo.timer=0;
    h.cargo.cg=h.rig->mountPod.kg*2.1/h.vehicle.body.mass;
}
