// Test both configurations through actual MFD inputs and the same anchored pose.
{
    fleet::Session standard("Raceta",h.origin,w);
    standard.layout[0]=fleet::Session::Layout::Wide;
    standard.panelAction({0,1133,318});
    check(standard.rig->mountPod.node>=0 && standard.pages[0]==standard.cargoPage,"standard cargo page");
    for(auto ship:{&standard,&h}){
        auto &pod=ship->cargo;auto &body=ship->vehicle.body;
        auto start=ship->origin;auto attached=body.mass;auto rover=s.origin;
        auto command=[&](){
            ship->panelAction({0,1010,55});
            check(pod.request==7,"pod control");
            sc.moduleStep(*ship,.02,w);
        };
        body.velocity={};ship->lever=0;
        command();check(pod.confirm&&!pod.changing,"confirm release");
        command();check(pod.changing,"releasing");
        for(int i=0;i<150;i++)sc.moduleStep(*ship,.02,w);
        check(pod.detached && body.mass<attached && !pod.inhibit(),"release and mass");
        ship->origin.translate(35,0);ship->origin.alt+=7;
        sc.followCargo();
        check(fleet::delta(rover,s.origin).length()<.01,"parked rover");
        command();check(!pod.changing&&!pod.confirm,"pickup range");
        ship->origin=start;ship->origin.translate(4,2);ship->origin.alt+=7;
        body.attitude=pod.orientation*dyn::Q::rotation(dyn::Z*.14);
        command();command();check(pod.changing,"pickup start");
        for(int i=0;i<700&&pod.changing;i++){
            auto before=ship->origin;
            sc.moduleStep(*ship,.02,w);sc.followCargo();
            check(fleet::delta(before,ship->origin).length()<.05,"continuous pickup");
        }
        check(!pod.detached&&abs(attached-body.mass)<.001&&fleet::delta(start,ship->origin).length()<.01,"pickup complete");
        check(fleet::delta(rover,s.origin).length()<.01,"rover reconnect");
    }
}