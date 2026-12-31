// Walk out at a ramp shoulder even when the nominal side doors are
// embedded in solid cargo. Reboarding from outside must remain possible.
{
    tick(1,810);
    check(c.aboard&&!c.coupled,"on deck for exit");
    sc.occupied=sc.viewed=1;
    sc.interact(w,camera);
    check(sc.occupied==-1,"bay disembark");
    auto shoulder=h.vehicle.body.attitude.inverse().rotate(fleet::delta(h.origin,sc.walker));
    check(abs(shoulder.y)>4.9&&abs(shoulder.x)>1.9&&sc.clearOfHulls(sc.walker),"clear ramp shoulder");
    double range=0;
    check(sc.nearest(w,range)==1,"board again from ramp");
    sc.occupied=sc.viewed=0;
    tick(3,1050);
    check(!c.remote&&c.recoverable,"ready outside bay");

    // Put the walker directly in the return path. A refused command
    // remains readable well beyond the frame which received the request.
    sc.occupied=sc.viewed=-1;
    sc.walker=h.origin;
    auto path=h.vehicle.body.attitude.rotate(dyn::Y*5.);
    sc.walker.translate(path.x,path.y);sc.ground(w);
    c.request=4;
    for(int i=0;i<120;i++)sc.prepareCargo(1./60,w);
    check(!c.remote&&c.status=="CLEAR THE RAMP","visible obstruction reason");

    // Reproduce a hand-parked rover facing the bay. Only the test fixture
    // changes the starting pose. All subsequent motion is wheel-driven.
    sc.occupied=sc.viewed=0;
    auto &b=s.vehicle.body;
    auto offset=h.vehicle.body.attitude.rotate({-1.6,10.,0.});
    s.origin=h.origin;s.origin.translate(offset.x,offset.y);
    s.origin.alt=w.ground(s.origin.lon,s.origin.lat)+.68;
    b.velocity=b.L={};
    b.attitude=h.vehicle.body.attitude*dyn::Q::rotation(dyn::Z*(248*rad));
    sc.followCargo();
    check(c.recoverable&&!c.aligned,"offset nose-first capture");
    tick(4,2900);
    check(c.aboard&&!c.remote&&abs(c.yaw)>177,"steered recovery");
    tick(2,720);
    check(c.secured&&abs(c.yaw)>179.9,"clamp without turning around");
}
