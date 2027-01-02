{
    using A=pilot::Effects::VaporSource;
    int count[4]{};
    fx.vaporSources(s,true,[&](const A &a){
        check(a.width>0 && a.strength==1 && isfinite(a.p.length()),"Invalid forced vapor source");
        if(a.kind==A::Tip)check(abs(a.p.y)>3 && (a.p.y>0)==bool(a.id),"Misplaced tip");
        ++count[a.kind];
    });
    check(count[A::Tip]==2 && count[A::Wing]==2 && count[A::Flap]==2 && count[A::JetTrail]==2,
          "Missing swept-wing or powered jet source");
    // Reproduce normal panel loads without moving the scene under test.
    auto plane=make_unique<dyn::Vehicle>(s.vehicle);
    plane->body.attitude={};
    plane->body.velocity={130,0,-13};
    dyn::Controls controls;
    controls.flaps=.7;
    plane->applyForces(controls,{});
    for(auto &load:plane->wingLoad)
        check(load.liftN>0 && load.flap>.1,"Missing live panel lift or flap deployment");
    plane->body.velocity={};
    plane->body.L={};
    plane->applyForces({},{});
    for(auto &load:plane->wingLoad)check(load.liftN==0,"Stale panel lift");

    fleet::Model compact;
    compact.spec.kind=dyn::Kind::Wing;
    compact.spec.area=18;
    compact.spec.span=12;
    compact.spec.engine=dyn::Engine::Turbojet;
    auto probe=make_unique<fleet::Session>(move(compact),false,"");
    auto &vehicle=probe->vehicle;
    vehicle.body.velocity={55,0,0};
    auto sample=[&](double flap){
        dyn::Controls c;
        c.flaps=flap;
        vehicle.applyForces(c,{});
        double wing=0;
        int flaps=0;
        fx.vaporSources(*probe,false,[&](const A &a){
            check(a.kind!=A::JetTrail,"Unpowered jet contrail");
            if(a.kind==A::Wing)wing+=a.strength;
            if(a.kind==A::Flap)++flaps;
        });
        check(flaps==(flap?2:0),"Flap edge deployment");
        return wing;
    };
    double clean=sample(0);
    check(clean>0 && sample(.8)>clean,"Aggregate wing loading response");
}
