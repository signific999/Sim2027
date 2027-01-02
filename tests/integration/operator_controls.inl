if(mode=="--operator-test"){
    using namespace input;
    auto check=[](bool ok,const char *why){if(!ok)throw runtime_error(why);};
    auto heli=contextFor("R44"),car=contextFor("Corvette"),ship=contextFor("Raceta");
    check(heli.route[PrimaryX]==Roll && heli.route[PrimaryY]==Pitch && heli.route[PowerLever]==Collective &&
          !heli.supports(PrimaryTrigger),"R44 cyclic/collective context");
    check(car.route[PrimaryX]==Steering && car.route[PowerLever]==Accelerator && car.route[IncreaseSetting]==ShiftUp &&
          car.supports(Auxiliary1) && !car.supports(PrimaryTrigger),"Corvette pedals, shifts and auxiliary");
    check(ship.route[PrimaryTrigger]==ShipLevel && ship.route[SecondaryTrigger]==ShipAtm && !ship.scopes[3].empty(),
          "Raceta assists and variant alias");
    auto carrier=contextFor("Raceta/ScoutCarrier.veh");
    check(carrier.scopes[2]==ship.scopes[2] && carrier.scopes[3]!=ship.scopes[3] &&
          carrier.route[PrimaryTrigger]==ShipLevel,"Inherited carrier control routes");
    auto testFile=filesystem::path("build")/"operator-test.txt";
    Profiles p;
    p.global[PrimaryTrigger]={"xr4"};
    p.set(ship,1,PrimaryTrigger,{"xr5"});
    p.set(ship,2,PrimaryTrigger,{"mod2:xr6"});
    p.set(ship,3,PrimaryTrigger,{});
    save(p.global,testFile,p.layers);
    loadProfiles(testFile);
    check(profiles.resolve(ship)[PrimaryTrigger][0].empty() &&
          profiles.resolve(carrier)[PrimaryTrigger][0]=="mod2:xr6" &&
          profiles.resolve(ship,1)[PrimaryTrigger][0]=="xr5" &&
          profiles.resolve(heli)[PrimaryTrigger][0]=="xr4","Profile scope round trip");
    profiles.inherit(ship,3,PrimaryTrigger);
    check(profiles.resolve(ship)[PrimaryTrigger][0]=="mod2:xr6","Restore inheritance");
    cout<<"R44, Corvette, Raceta, variant and profile precedence passed"<<endl;
    {
        ofstream old(testFile);
        old<<"Sim2027-v1\n\"Aircraft / Fire guns\" \"xr4\" \"k46\"\n"
              "\"Aircraft / Release selected missile\" \"xr4\" \"k191\"\n";
    }
    loadProfiles(testFile);
    check(bindings[PrimaryTrigger][0]=="xr4" && bindings[GunTrigger][0].empty() &&
          bindings[StoreRelease][0].empty() && bindings[GunTrigger][1]=="k46" &&
          bindings[StoreRelease][1]=="k191","Legacy migration must preserve alternate keys");
    auto pilot=make_unique<fleet::Session>(fleet::load("vehicles/F14B"),false,"");
    pilot->type="F14B";
    auto other=make_unique<fleet::Session>(fleet::load("vehicles/Raceta"),false,"");
    other->type="Raceta";
    ActiveControls runtime;
    array<bool,256> used{};
    auto sample=[&](auto &owner,float held){xrValues[4]=held;runtime.sample(owner.get(),true,used);};
    sample(pilot,0);sample(pilot,1);
    check(value[PrimaryTrigger]==1 && !value[GunTrigger] && !value[StoreRelease],"Migrated trigger double fires");
    sample(other,1);
    check(!value[ShipLevel],"Held trigger carried into another vehicle");
    sample(other,0);sample(other,1);
    check(value[ShipLevel]==1 && !value[PrimaryTrigger],"Fresh press did not stabilize");
    sample(pilot,1);
    check(!value[PrimaryTrigger],"Held trigger carried back to aircraft");
    for(string id:{"P51","P38","F14B","F15D","F16"}){
        auto c=contextFor(id);
        check(c.supports(PrimaryTrigger)&&c.supports(SecondaryTrigger)==(id!="P51")&&
              c.supports(SelectInfrared)==(id[0]=='F')&&c.supports(SelectRadar)==(id=="F14B"||id=="F15D"),
              "Weapon context mismatch");
        cout<<id<<" primary "<<c.function(PrimaryTrigger)<<" / secondary "<<c.function(SecondaryTrigger)<<endl;
    }
    // Inspect the user's bindings without writing them.
    loadProfiles();
    for(int a:{PrimaryTrigger,GunTrigger,StoreRelease,CannonTrigger,AllGunsTrigger,StoreSelect,GunSafety})
        cout<<actions[a].name<<" "<<(assigned(a)?"assigned":"unassigned")<<endl;
    cout<<"Operator input checks passed"<<endl;
    return 0;
}
