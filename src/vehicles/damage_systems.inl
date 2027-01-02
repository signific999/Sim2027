    // Shared gameplay response curves. Damage and outputs are normalized,
    // except leakRate (kg/s). Pressure and voltage include stored reserves.
    struct DamageSystems
    {
        enum System { Fuel, Hydraulic, Electrical, Cooling };
        array<double,4> damage{};
        double pressure=1, voltage=1, temperature=0, leakRate=0;
        bool active=false;

        void hit(int system,double severity)
        {
            if(system<0 || system>=int(damage.size()) || !std::isfinite(severity) || severity<=0) return;
            damage[system]=min(1.,damage[system]+severity);
            active=true;
        }

        void step(double dt,double speed,double power,double &fuel)
        {
            if(!active || !(dt>0)) return;
            auto approach=[dt](double &value,double target,double seconds){
                value+=(target-value)*(1.-std::exp(-dt/seconds));
            };
            approach(pressure,1.-damage[Hydraulic],2.);
            approach(voltage,1.-damage[Electrical],5.);
            // Cooling loss raises excess temperature under load. Airflow
            // provides partial relief and reducing power allows recovery.
            double load=std::clamp(power,0.,1.);
            double airflow=std::clamp(speed/200.,0.,1.);
            double excess=damage[Cooling]*load*(1.-.25*airflow);
            approach(temperature,excess,excess>temperature ? 24. : 12.);
            double leak=damage[Fuel];
            leakRate=leak*(.6+4.*leak);
            fuel=max(0.,fuel-dt*leakRate);
            if(fuel==0) leakRate=0;
        }

        bool powered() const { return !active || voltage>=.45; }
        double controlAuthority() const { return .22+.78*pressure; }
        double powerLimit() const { return (1.-.85*temperature)*(.8+.2*voltage); }
    } damageSystems;

    // The propulsion code reconstructs vehicle fuel from engine stores
    // every tick. Preserve their existing split when draining the supply.
    void stepDamageSystems(double dt,double speed,double power,double &fuel)
    {
        if(!damageSystems.active || !(dt>0)) return;
        double before=0;
        if(damageSystems.damage[DamageSystems::Fuel]>0){
            for(const auto &engine:engines) before+=engine.pounds*.45359237;
            fuel=before;
        }
        damageSystems.step(dt,speed,power,fuel);
        if(before>0){
            double remaining=fuel/before;
            for(auto &engine:engines) engine.pounds*=remaining;
        }
    }
