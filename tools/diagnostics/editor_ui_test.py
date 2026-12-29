"""Windows integration test. Work only on temporary vehicle copies."""
from pathlib import Path
import os
import shutil
import tempfile
import xml.etree.ElementTree as ET

exec(Path("tools/diagnostics/ui_test.py").read_text().split("exe='build/Release/Sim2027.exe'")[0])

def launch(folder, *args):
    env = dict(os.environ, SIM2027_VEHICLE_EDITOR_TEST_DIR=str(folder.resolve()))
    return subprocess.Popen(["build/Release/VehicleEditor.exe", *args], env=env)

def check_placement(folder):
    def rect(h):
        r = w.RECT()
        u.GetWindowRect(h, c.byref(r))
        return r.left, r.top, r.right, r.bottom

    prefs = folder / "vehicle-editor-window.txt"
    prefs.write_text("VE1 85000 85000 86200 85760 0")
    for step in range(5):
        p = launch(folder)
        try:
            h = find(p, "Vehicle Editor")
            send(h, 0, 0, 0)
            if step == 0:
                assert u.MonitorFromWindow(h, 0), rect(h)
                u.SetWindowPos(h, None, 30, 25, 1190, 745, 4)
                expected = rect(h)
            elif step == 1:
                assert rect(h) == expected, (rect(h), expected)
                u.ShowWindow(h, 3)  # maximize
            elif step == 2:
                assert u.IsZoomed(h)
                u.ShowWindow(h, 9)  # restore
                assert rect(h) == expected, (rect(h), expected)
                u.ShowWindow(h, 6)  # minimize
            elif step == 3:
                assert not u.IsIconic(h) and rect(h) == expected
            else:
                assert not u.IsIconic(h) and u.MonitorFromWindow(h, 0)
            close(p, h)
            if step == 3:
                prefs.write_text("malformed settings")
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
    print("Window placement, maximize, minimize and recovery passed")

with tempfile.TemporaryDirectory(dir="build") as temp:
    check_placement(Path(temp))

def check_layout(h):
    """Exercise the native menu and all eight pages at compact and desktop sizes."""
    menu = fn(u, "GetMenu", handle, handle)(h)
    file_menu = fn(u, "GetSubMenu", handle, handle, c.c_int)(menu, 0)
    command = fn(u, "GetMenuItemID", c.c_uint, handle, c.c_int)
    assert [command(file_menu, i) for i in (0, 1, 3, 4, 6)] == [10, 22, 11, 12, 23]
    toolbar = child(h, 21)
    assert send(toolbar, 0x409, 11, 0)  # TB_ISBUTTONENABLED, Save
    original = w.RECT()
    u.GetWindowRect(h, c.byref(original))
    for width, height in [(1080, 715), (1366, 768), (1580, 930)]:
        u.SetWindowPos(h, None, 0, 0, width, height, 6)
        cw, ch = size(h)
        for tab in (100, 101, 102, 103, 104, 138, 139, 154):
            send(h, 273, tab, child(h, tab))
            bounds = {}
            for i in range(21, 173):
                control = child(h, i)
                if not control or not u.IsWindowVisible(control):
                    continue
                r = w.RECT()
                u.GetWindowRect(control, c.byref(r))
                u.MapWindowPoints(None, h, c.byref(r), 2)
                assert 0 <= r.left < r.right <= cw and 0 <= r.top < r.bottom <= ch, (tab, i, cw, ch)
                for other, t in bounds.items():
                    assert (r.left >= t.right or r.right <= t.left or
                            r.top >= t.bottom or r.bottom <= t.top), (cw, ch, tab, i, other)
                bounds[i] = r
            assert tab in bounds and 126 in bounds
    u.SetWindowPos(h, None, 0, 0, original.right-original.left, original.bottom-original.top, 6)
    send(h, 273, 100, child(h, 100))
    print("File menu and 24 workspace layout checks passed")

def exercise(path):
    p = launch(path.parent, path)
    try:
        h = find(p, "Vehicle Editor")
        def read(i):
            buf = c.create_unicode_buffer(400)
            send(child(h, i), 13, 400, c.addressof(buf))
            return buf.value
        def action(i):
            send(h, 273, i, child(h, 21 if i < 21 else i))
        def row(i):
            ctrl = child(h, 41)
            assert send(ctrl, 0x186, i, 0) == i
            send(h, 273, 41+65536, ctrl)
        def count():
            return send(child(h, 41), 0x18b, 0, 0)
        time.sleep(1)
        check_layout(h)
        assert count() == 4, count()
        row(0)
        def transform(key, axis, confirm):
            send(h, 0x100, ord(key), 0)
            send(h, 0x100, ord(axis), 0)
            time.sleep(.2)
            send(h, 0x200, 0, 133+147*65536)
            print("Transform preview",read(51),read(65))
            send(h, 0x100, 13 if confirm else 27, 0)
        original = [float(read(i)) for i in range(60,66)]
        transform("R","Z",True)
        rotated = [float(read(i)) for i in range(60,66)]
        assert rotated[:5]==original[:5] and rotated[5]!=original[5], rotated
        action(13)
        transform("G","Y",False)
        assert [float(read(i)) for i in range(60,66)]==original
        delta_m = .35 * (.3048 if "feet" in read(84) else 1)
        start = float(read(60))
        buf = c.create_unicode_buffer(str(start + .35))
        send(child(h, 60), 12, 0, c.addressof(buf))
        action(48)
        assert abs(float(read(60))-start-.35)<1e-5
        action(13)
        assert float(read(60)) == start
        action(14)
        assert abs(float(read(60))-start-.35)<1e-5
        choose(h, 40, 6)
        contacts = len(ET.parse(path).findall("GroundPoints/Points/*"))
        assert count() == contacts
        action(42)
        assert count() == contacts + 1
        time.sleep(.45)
        width, height = size(h)
        x,y = 332+(width-698)//2, (height+50)//2
        send(h, 0x201, 4, x+y*65536)
        at = [float(read(i)) for i in range(60,63)]
        assert any(abs(a)>.01 for a in at), at
        print("Surface placement",at)
        action(43)
        assert count() == contacts + 2
        action(13)
        assert count() == contacts + 1
        choose(h,40,2)
        row(0)
        click(h,52)
        dlg=find(p,"Component properties")
        fields=child(dlg,510)
        key=c.create_unicode_buffer("@Chord")
        n=send(fields,0x18f,-1,c.addressof(key))
        assert n>=0
        send(fields,0x186,n,0)
        send(dlg,273,510+65536,fields)
        chord=c.create_unicode_buffer("7.125")
        send(child(dlg,512),12,0,c.addressof(chord))
        click(dlg,1)
        time.sleep(.45)
        action(101)
        time.sleep(.35)
        send(h,0x201,0,x+y*65536)
        assert "FBX node" in read(125)
        action(106)
        assert "XMLAxisSection" in read(125)
        def set_field(i, value):
            value = c.create_unicode_buffer(value)
            send(child(h,i),12,0,c.addressof(value))
        u.PostMessageW(child(h,126),0x100,0x71,0)
        time.sleep(.15)
        assert u.IsWindowVisible(child(h,136))
        set_field(136,"Test hinge")
        u.PostMessageW(child(h,136),0x100,13,0)
        time.sleep(.3)
        assert read(128)=="Test hinge", read(128)
        set_field(114,"0.5")
        action(115)
        assert "15" in read(124),read(124)
        def link(name):
            buf=c.create_unicode_buffer(name)
            n=send(child(h,121),0x158,-1,c.addressof(buf))
            assert n>=0,name
            choose(h,121,n)
            action(122)
        action(103)
        action(109)
        link("Test hinge")
        assert "Test hinge" in read(124),read(124)
        action(104)
        action(109)
        link("New group")
        action(118)
        time.sleep(.45)
        action(137)
        paused=read(114)
        time.sleep(.15)
        assert paused==read(114) and 0<float(paused)<1,read(114)
        action(138)
        assert "XMLCmd" in read(125)
        action(143)
        assert read(128)=="Unknown"
        set_field(128,"F8")
        action(129)
        def select_property(row):
            grid=child(h,126)
            send(grid,0x100,36,0)
            for _ in range(row):
                send(grid,0x100,40,0)
        select_property(4)
        assert read(127)=="@Onpress",read(127)
        set_field(128,"ToggleActuator")
        action(129)
        set_field(153,"Canopy")
        action(148)
        assert read(128)=="Canopy"
        assert read(127)=="Shared argument 1",read(127)
        select_property(0)
        set_field(128,"C")
        action(129)
        set_field(153,"Gear Doors")
        action(148)
        assert read(128)=="Gear Doors"
        action(149)
        select_property(0)
        set_field(128,"F8")
        action(129)
        action(144)
        set_field(128,"F9")
        action(129)
        action(151)
        assert "XMLCmd" in read(125) and read(128)=="F9"
        set_field(140,"Test hinge")
        assert "Test hinge" in read(128) or "XMLAxisGroupSections" in read(125),read(125)
        set_field(140,"F14SweepGoverner")
        assert read(128)=="F14SweepGoverner",read(128)
        set_field(140,"OperatorPositions")
        assert "OperatorPositions" in read(125)
        action(11)
        send(h, 273, 22, 0)  # File > Close keeps the editor open
        assert not send(child(h, 21), 0x409, 11, 0)
        assert not send(child(h, 21), 0x409, 13, 0)
        close(p, h)
        root = ET.parse(path)
        cmd=root.findall("Commands/Cmds/XMLCmd")[-1]
        assert cmd.get("Id")=="F8" and cmd.find("Cmds/XMLCmd").get("Id")=="F9"
        assert cmd.get("Onpress")==cmd.find("OnpressFunc").get("Function")=="ToggleActuator"
        assert cmd.findtext("Arguments/string")=="Canopy"
        print("Command editing, second keys, cross-navigation and XML search passed")
        assert root.findall("Controls/Sections/*")[-1].get("Name")=="Test hinge"
        assert root.findall("Controls/Groups/*")[-1].find("Sections/*").get("SectionName")=="Test hinge"
        assert root.findall("Avionics/Actuators/*")[-1].get("Value")=="0"
        print("Picking, inspector, section, group, actuator and preview isolation passed")
        assert root.find("Aerodynamics/Airfoils/*").get("Chord")=="7.125"
        assert len(root.findall("GroundPoints/Points/*"))==contacts + 1
        assert abs(float(root.findtext("Chassis/Wheels/*/Position/Z"))*.3048 -
                   float(ET.parse("vehicles/F14B/F14Bv6.veh").findtext("Chassis/Wheels/*/Position/Z"))*.3048-delta_m)<.0001
        print("Properties, constrained rotation, cancelled move, numeric editing, undo, redo, add, placement, duplicate, save and close passed")
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()

with tempfile.TemporaryDirectory(dir="build") as temp:
    folder = Path(temp)/"F14B"
    shutil.copytree("vehicles/F14B", folder)
    exercise(folder/"F14Bv6.veh")



def transmission(path):
    p = launch(path.parent, path)
    try:
        h = find(p, "Vehicle Editor")
        def action(i):
            send(h, 273, i, child(h, 21 if i < 21 else i))
        def edit(i, value):
            buf = c.create_unicode_buffer(value)
            send(child(h, i), 12, 0, c.addressof(buf))
        time.sleep(.6)
        assert send(child(h, 21), 0x40a, 17, 0)  # TB_ISBUTTONCHECKED
        action(17)
        action(18)
        send(h, 0x100, 27, 0)
        assert send(child(h, 21), 0x40a, 17, 0) == 0
        action(139)
        edit(140, "GearRatios")
        assert u.IsWindowEnabled(child(h, 143))
        action(143)
        edit(128, "0.85")
        action(129)
        action(144)
        action(145)
        action(13)
        action(11)
        send(h, 273, 22, 0)  # File > Close keeps the editor open
        assert not send(child(h, 21), 0x409, 11, 0)
        assert not send(child(h, 21), 0x409, 13, 0)
        close(p, h)
        gears = ET.parse(path).findall(".//GearRatios/XMLGearRatio")
        assert [g.get("Gear") for g in gears] == list("123456")
        assert gears[4].get("Ratio") == "0.85", [g.attrib for g in gears]
        print("Shadow toggle, add gear, edit ratio, move up/down, undo and save passed")
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()

with tempfile.TemporaryDirectory(dir="build") as temp:
    folder = Path(temp)/"Bavaria"
    shutil.copytree("vehicles/Bavaria", folder)
    transmission(folder/"Bavaria.veh")

def carrier_placement(path):
    p=launch(path.parent,path)
    try:
        h=find(p,"Vehicle Editor")
        time.sleep(1)
        send(h,273,154,child(h,154))
        assert send(child(h,155),0x146,0,0)==6
        choose(h,155,1)
        assert send(child(h,156),0x146,0,0)==4
        choose(h,156,1)
        name=c.create_unicode_buffer("F14Bv6")
        guest=send(child(h,164),0x158,-1,c.addressof(name))
        assert guest>0,guest
        choose(h,164,guest)
        time.sleep(.6)
        choose(h,164,0)
        send(h,273,160,child(h,160))
        time.sleep(.5)
        width,height=size(h)
        x,y=332+(width-698)//2+26,(height+50)//2
        send(h,0x201,0,x+y*65536)
        assert send(child(h,156),0x146,0,0)==5
        send(h,273,13,child(h,21))
        assert send(child(h,156),0x146,0,0)==4
        send(h,273,14,child(h,21))
        assert send(child(h,156),0x146,0,0)==5
        send(h,273,11,child(h,21))
        close(p,h)
        sites=ET.parse(path).findall("Placement/Level[@Id='Hangar']/Station")
        assert len(sites)==4 and sites[-1].get("Id")=="Parking1"
        print("Truman level selection, guest preview, placement, undo, redo and save passed")
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()

with tempfile.TemporaryDirectory(dir="build") as temp:
    folder=Path(temp)/"Truman"
    shutil.copytree("vehicles/Truman",folder)
    carrier_placement(folder/"Truman.veh")
