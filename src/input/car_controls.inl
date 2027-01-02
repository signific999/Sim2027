// PCFS car commands are scoped to the occupied vehicle. Configured shift buttons replace legacy Bn.
void accessoryControls(const array<bool,256> *keys = nullptr, array<bool,2> pulses = {})
{
    auto &car=rig->car;
    auto key=[&](int k){return keys ? (*keys)[k] : input::focused && (GetAsyncKeyState(k)&0x8000);};
    if(!car.switches.empty())for(auto &cmd:car.commands) if(cmd.fn=="ToggleAccessory"){
        bool down=key(cmd.id.front());
        if(down && !cmd.held && !key(VK_CONTROL) && !key(VK_MENU) && key(VK_SHIFT)==cmd.shifted){
            auto &on=car.switches.at(cmd.target);
            on=!on;
            for(size_t i=0;i<pulses.size();++i)
                if(rig->auxiliary[i].accessory==cmd.target)pulses[i]=false;
        }
        cmd.held=down;
    }
    for(size_t i=0;i<pulses.size();++i)if(pulses[i]){
        auto &binding=rig->auxiliary[i];
        if(i && pulses[0] && binding.actuator==rig->auxiliary[0].actuator &&
           binding.accessory==rig->auxiliary[0].accessory)continue;
        if(binding.actuator>=0)
            rig->actuators.at(binding.actuator).command("ActuatorToggleTrigger");
        else if(!binding.accessory.empty()){
            auto &on=car.switches.at(binding.accessory);
            on=!on;
        }
    }
}
void carControls(double dt, const array<bool, 256> *keys = nullptr)
{
    using namespace input;
    auto &car = rig->car;
    u = {};
    car.cranking = false;
    for (auto &d : car.extra)
        d.cranking = false;
    auto bound = [](Action a) { return !bindings[a][0].empty() || !bindings[a][1].empty(); };
    auto key = [&](int k) { return keys ? (*keys)[k] : input::focused && (GetAsyncKeyState(k) & 0x8000); };
    auto down = [&](const string &id) {
        if (id.size() == 1 && isalnum(static_cast<unsigned char>(id.front())))
            return key(id.front());
        if (id.size() == 2 && id[0] == 'D' && isdigit(id[1]))
            return key(id[1]);
        if (id.starts_with("B") && id.size() > 1 && isdigit(id[1]))
        {
            int n = atoi(id.c_str() + 1);
            for (auto &j : sticks)
                if (j.live && n >= 0 && n < 128 && (j.state.rgbButtons[n] & 128))
                    return true;
            return false;
        }
        static const map<string, int> keys = {
            {"Space", VK_SPACE},        {"Period", VK_OEM_PERIOD}, {"Comma", VK_OEM_COMMA}, {"LeftBracket", VK_OEM_4},
            {"RightBracket", VK_OEM_6}, {"Minus", VK_OEM_MINUS},   {"Equals", VK_OEM_PLUS}};
        return keys.count(id) && key(keys.at(id));
    };
    bool up = false, downshift = false;
    double turn = value[SteerRight] - value[SteerLeft];
    bool ctrl = key(VK_CONTROL), shift = key(VK_SHIFT);
    for (auto &cmd : car.commands)
    {
        auto &fn = cmd.fn;
        if (fn=="ToggleAccessory") continue;
        bool pressed = down(cmd.id);
        if (ctrl && cmd.id.size() == 1)
            pressed = false;
        bool brackets = cmd.id == "LeftBracket" || cmd.id == "RightBracket";
        if (!brackets && (cmd.shifted != shift || cmd.control != ctrl))
            pressed = false;
        if (fn == "UpShift" || fn == "DownShift")
        {
            auto action = fn == "UpShift" ? ShiftUp : ShiftDown;
            if (cmd.id == fn)
                pressed = value[action] > .5;
            else if (bound(action))
                pressed = false;
        }
        bool edge = pressed && !cmd.held;
        cmd.held = pressed;
        if (!pressed)
            continue;
        WheelDrive *drive = &car;
        if (cmd.motor >= 0 && size_t(cmd.motor) != car.motor)
        {
            auto it =
                find_if(car.extra.begin(), car.extra.end(), [&](auto &d) { return d.motor == size_t(cmd.motor); });
            if (it == car.extra.end())
                continue;
            drive = &*it;
        }
        int &gear = drive == &car ? vehicle.gear : drive->selectedGear;
        if (fn == "SetEngineStarterOn")
            drive->cranking = true;
        else if (fn == "EngageThrottle")
            u.throttle = 1;
        else if (fn == "ApplyBrake")
            u.brake = 1;
        else if (fn == "SteerLeft")
            turn -= 1;
        else if (fn == "SteerRight")
            turn += 1;
        else if (fn == "IncreaseMaterialEmission")
            car.brightness = clamp(car.brightness + dt * cmd.amount, 0., 2.);
        else if (fn == "IncreaseValue" && car.adjustments.count(cmd.target))
        {
            auto &value = car.adjustments.at(cmd.target);
            int mirror = cmd.target.find("Left") != string::npos ? 0 : cmd.target.find("Right") != string::npos ? 3 : 1;
            if (brackets && ctrl)
                mirror = 0;
            if (cmd.target.find("Mirror") != string::npos)
            {
                auto &angle = brackets && !shift ? car.yaw[mirror] : car.pitch[mirror];
                angle = clamp(angle + dt * cmd.amount * 18., -45., 45.);
                if (!brackets || !ctrl)
                    value = car.pitch[mirror] * .5;
            }
            else
                value += dt * cmd.amount;
            if (cmd.target == "SteeringColumn")
                car.column = value = clamp(value, -1.8, 1.6);
        }
        else if (edge && fn == "ToggleActuator")
            rig->toggle(cmd.target);
        else if (edge && fn == "ToggleControlGroup" && cmd.target == "ParkBrake")
            rig->parking = !rig->parking;
        else if (edge)
        {
            if (fn == "SetGearNutral" || fn == "SetGearNeutral")
                drive->shift(gear, 0);
            else if (fn == "SetGearReverse")
                drive->shift(gear, -1);
            else if (fn.size() == 8 && fn.starts_with("SetGear") && isdigit(fn.back()))
                drive->shift(gear, fn.back() - '0');
            else if (drive != &car && (fn == "UpShift" || fn == "DownShift"))
                drive->shift(gear, gear + (fn == "UpShift" ? 1 : -1));
            else if (fn == "UpShift")
                up = true;
            else if (fn == "DownShift")
                downshift = true;
        }
    }
    car.shift(vehicle.gear, vehicle.gear + int(up) - int(downshift));
    u.steer = -clamp(turn, -1., 1.);
    u.clutch = value[Clutch];
    u.rightToe = bound(Accelerator) ? value[Accelerator]
                 : bound(RightToe)  ? value[RightToe]
                                    : (rig->hasJets || !rig->heli.hubs.empty() ? 0. : value[Throttle]);
    u.leftToe = bound(CarBrake) ? value[CarBrake] : bound(LeftToe) ? value[LeftToe] : value[Brake];
    lever = max(u.throttle, u.rightToe);
    u.rightToe = lever;
}
