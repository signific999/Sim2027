#pragma once
#include "vehicle_tree.h"
namespace studio
{
int selfTest()
{
    ofstream out("build/editor-test.log");
    try
    {
        auto check = [](bool cond, const char *reason) {
            if (!cond)
                throw runtime_error(reason);
        };
        auto src = fs::absolute("vehicles/F14B/F14Bv6.veh");
        Document d;
        d.open(src);
        int tails = 0;
        for (auto &item : d.items)
        {
            if (item.type != Foil || !text(item.node, L"@Name").ends_with(L" Tail"))
                continue;
            auto orientation = item.rotation();
            V normal = orientation.rotate(Z), span = orientation.rotate(Y);
            check(abs(normal.x) < 1e-8 && abs(normal.y) > .99, "Sweep yawed the tail out of plane");
            check(span.x < 0 && span.z > 0 && span.y * item.pos.y > 0, "Expected aft sweep and outward cant");
            ++tails;
        }
        check(tails == 2, "Expected both F-14 stabilizers");
        Item vertical{};
        vertical.type = Foil;
        vertical.angles = {90, 0, 38};
        check(abs(vertical.rotation().rotate(X).y) < 1e-8 && abs(vertical.rotation().rotate(Y).y) < 1e-8,
              "Vertical stabilizer should be edge-on from above");
        check(d.controlError.empty(), "F14 control import");
        auto initial = d.xml();
        auto initialCount = d.items.size();
        {
            VehicleTree nav;
            nav.build(d, true);
            check(nav.rows.size() == size_t(d.root()->selectNodes(L"Commands//XMLCmd")->length) + 1,
                  "Command inventory");
            auto cmd = addCommand(d, {});
            setCommandField(cmd, L"@Id", L"F8");
            setCommandField(cmd, L"@Onpress", L"Raise");
            setCommandField(cmd, L"Modifiers", L"Control Shift");
            Node arg = ensure(cmd, L"OnpressFunc/Arguments")->appendChild(d.doc->createElement(L"string"));
            arg->text = L"test arg";
            setCommandField(cmd, L"OnpressFunc/@Function", L"Lower");
            check(text(cmd, L"@Onpress") == L"Lower" && text(cmd, L"OnpressFunc/Arguments/string") == L"test arg",
                  "Nested function synchronization");
            auto nested = addCommand(d, cmd);
            setCommandField(nested, L"@Name", L"Nested test");
            nav.build(d, true, nested);
            check(nav.selected() == nested && nav.rows.at(nav.rows.at(nav.active).parent).node == cmd,
                  "Second key parent");
            auto clone = addCommand(d, {}, cmd);
            check(text(clone, L"@Id") == L"Unknown" && text(clone, L"Cmds/XMLCmd/@Name") == L"Nested test",
                  "Clone nested key");
            nav.build(d, false, nested);
            check(nav.selected() == nested &&
                      nav.rows.size() < size_t(d.root()->selectNodes(L"descendant-or-self::*")->length),
                  "Primitive fields stay in the grid");
            nav.query[0] = L"test arg";
            int result = nav.findNext(false);
            check(result >= 0 && nav.rows.at(result).node == arg, "Search by value");
            nav.choose(result);
            Properties p;
            nav.fields(p, nav.selected());
            nav.change(p.fields.at(0), L"updated");
            check(text(cmd, L"OnpressFunc/Arguments/string") == L"updated", "Leaf editing");
            d.doc = parse(initial);
            out << "Command and vehicle tree OK" << endl;
        }
        {
            auto &nodes = d.model.native->nodes;
            auto found = find_if(nodes.begin(), nodes.end(), [](auto &n) { return n.name == "WingL" && n.mesh == 1; });
            check(found != nodes.end() && found->faces > 0 && found->vertices > 0 && found->parent >= 0,
                  "Full FBX hierarchy");
            int id = int(found - nodes.begin());
            check(nodeBounds(d, id).valid(), "Geometry bounds");
            auto section = createControl(d, Sections, id, {});
            auto group = createControl(d, Groups, -1, {});
            auto actuator = createControl(d, Actuators, -1, {});
            membership(group, Groups, controlName(section, Sections), true);
            membership(actuator, Actuators, controlName(group, Groups), true);
            setText(group, L"Sections/XMLAxisGroupSections/@Scaler", L"-0.5");
            references(d, Sections, controlName(section, Sections), L"Editor test hinge");
            setText(section, L"@Name", L"Editor test hinge");
            d.rebuild();
            check(d.controlError.empty(), "New rig validation");
            auto &rig = *d.model.native;
            check(rig.sections.back().nodes == vector<int>{id}, "Node binding");
            auto before = d.xml();
            d.previewRig(Sections, int(rig.sections.size()) - 1, 1);
            check(abs(rig.nodes.at(id).rotation.w - cos(15 * degree)) < 1e-7, "Individual rotation");
            d.previewRig(Groups, int(rig.groups.size()) - 1, 1);
            check(rig.sections.back().value == -15, "Group scaler");
            rig.actuators.back().command("ActuatorOpenTrigger");
            d.previewRig(Actuators, int(rig.actuators.size()) - 1, 0, .5);
            check(rig.sections.back().value == -7.5 && rig.actuators.back().value == .5, "Actuator interpolation");
            d.resetPose();
            check(rig.nodes.at(id).rotation.w == 1 && before == d.xml(), "Preview left saved changes");
            out << "Hierarchy and rig round trip OK" << endl;
        }
        d.doc = parse(initial);
        d.rebuild();
        out << "Opened " << d.items.size() << endl;
        for (int type = 0; type < Types; type++)
        {
            auto n = addItem(d, type, nullptr, 1, L"MainWheel.fbx");
            d.rebuild();
            auto locate = [&](Node node) -> Item & {
                for (auto &a : d.items)
                    if (a.node == node)
                        return a;
                throw runtime_error("Missing newly created element");
            };
            auto &a = locate(n);
            a.pos = {1.1, -2.3, 3.4};
            a.angles = {12, -24, 36};
            a.write();
            d.rebuild();
            auto &b = locate(n);
            check((b.pos - V{1.1, -2.3, 3.4}).length() < .0001, "Position round trip failed");
            check((b.angles - V{12, -24, 36}).length() < .0001, "Orientation round trip failed");
            auto copy = addItem(d, type, &b, 0);
            d.rebuild();
            removeItem(locate(copy));
            removeItem(locate(n));
            d.rebuild();
            check(d.items.size() == initialCount, "Deletion failed");
            out << fleet::utf8(labels[type]) << " OK" << endl;
        }
        d.doc = parse(initial);
        d.rebuild();
        auto &first = d.items.front();
        auto position = first.pos + V{.05, .1, .2};
        first.pos = position;
        first.angles.z = 30;
        first.write();
        auto marker = d.doc->createComment(L"keep editor test comment");
        d.root()->appendChild(marker);
        setText(d.root(), L"Extras/EditorExample/@Value", L"preserve & escape");
        const auto commands = str(get(d.root(), L"Commands")->xml);
        auto dest = fs::absolute("build/editor-test.veh");
        d.save(dest);
        auto loaded = createDoc();
        check(loaded->load(_variant_t(dest.c_str())) != 0, "Saved XML unreadable");
        d.doc = loaded;
        d.file = src;
        d.rebuild();
        check((d.items.front().pos - position).length() < 1e-6, "Wheel parent offset lost");
        check(str(get(d.root(), L"Commands")->xml) == commands &&
                  d.xml().find(L"keep editor test comment") != wstring::npos &&
                  text(d.root(), L"Extras/EditorExample/@Value") == L"preserve & escape",
              "XML content lost");
        auto m = fleet::legacy::assemble(src, pilot::Element::read(dest));
        check((m.spec.wheels.at(0).mount - position).length() < 1e-6, "Simulator wheel pose differs");
        check(abs(m.spec.wheels[0].alignment.rotate(X).y - .5) < 1e-6, "Simulator alignment differs");
        out << "Round trip and simulator reload OK" << endl;
        for (auto name : {"F15D/f15c_all.veh", "R44/r44.veh", "AH64/AH64.veh", "Bavaria/Bavaria.veh", "Corvette/CorvetteC6.veh",
                          "ArmoredCar/ArmoredCar.veh"})
        {
            auto file = fs::path("vehicles") / name;
            if (!fs::exists(file))
                continue;
            d.open(file);
            check(d.controlError.empty(), "Control import");
            if (file.parent_path().filename() == "Bavaria")
            {
                VehicleTree tree;
                using Action = VehicleTree::Action;
                Node list = get(d.root(), L"Motors/Motors/XMLMotor/Transmission/GearRatios");
                check(list && tree.collection(list), "Transmission list");
                tree.build(d, false, list);
                check(tree.rows.at(tree.active).children.size() == 5, "Gear objects");
                Node gear = tree.editList(list, Action::Add);
                Properties fields;
                tree.fields(fields, gear);
                check(fields.fields.size() == 2 && text(gear, L"@Gear") == L"6", "Gear and ratio fields");
                setText(gear, L"@Ratio", L"0.85");
                d.rebuild();
                tree.editList(gear, Action::Up);
                check(text(list, L"XMLGearRatio[5]/@Ratio") == L"0.85" && text(gear, L"@Gear") == L"5", "Move up");
                tree.editList(gear, Action::Down);
                check(text(gear, L"@Gear") == L"6", "Move down");
                tree.build(d, false, gear);
                for (auto &field : fields.fields)
                    if (field.key == L"@Gear")
                        tree.change(field, L"2");
                check(text(list, L"XMLGearRatio[2]/@Ratio") == L"0.85", "Edit gear position");
                tree.editList(gear, Action::Remove);
                check(list->selectNodes(L"*")->length == 5, "Remove gear");
                d.rebuild();
            }
            if (file.parent_path().filename() == "F15D")
            {
                auto &rig = *d.model.native;
                auto &doors = rig.act("Gear Doors Main");
                auto &gear = rig.act("Gear Struts");
                doors.command("ActuatorOpenTrigger");
                for (int k = 0; k < 180; k++)
                    d.previewRig(Actuators, 0, 0, 1. / 60);
                check(doors.value == doors.open && gear.value > 0 && gear.value < 1, "Chained gear opening");
                for (int k = 0; k < 210; k++)
                    d.previewRig(Actuators, 0, 0, 1. / 60);
                check(doors.value == doors.shut && gear.value == gear.open, "Chained door closing");
                out << "F15 door and strut sequence OK" << endl;
            }
            out << name << " " << d.items.size() << " items, "
                << count_if(d.items.begin(), d.items.end(), [](auto &i) { return i.unresolved; }) << " unresolved"
                << endl;
        }
        if(fs::exists("vehicles/Truman/Truman.veh")){
            d.open(fs::absolute("vehicles/Truman/Truman.veh"));
            auto &rig=*d.model.native;
            check(rig.level("FlightDeck") && rig.level("Hangar"),"Missing Truman placement levels");
            for(auto &l:rig.levels){
                out<<l.id<<" bounds "<<l.low.x<<" "<<l.low.y<<" "<<l.low.z<<" to "<<l.high.x<<" "<<l.high.y<<" "<<l.high.z<<endl;
                for(auto &s:l.stations)out<<"  "<<s.id<<" "<<s.point.x<<" "<<s.point.y<<" "<<s.point.z<<endl;
            }
        }
        return 0;
    }
    catch (...)
    {
        out << fleet::utf8(message().c_str()) << endl;
        return 1;
    }
}
} // namespace studio
