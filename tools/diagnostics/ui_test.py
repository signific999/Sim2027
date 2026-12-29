"""Exercise only the simulator windows created by this test."""
import ctypes as c
from ctypes import wintypes as w
import time, subprocess
from PIL import Image
u,g=c.windll.user32,c.windll.gdi32
u.SetProcessDPIAware()
def fn(lib,name,result,*args):
    f=getattr(lib,name)
    f.restype=result;f.argtypes=args
    return f
handle=w.HANDLE
getdc=fn(u,'GetDC',handle,handle)
compatible=fn(g,'CreateCompatibleDC',handle,handle)
bitmap=fn(g,'CreateCompatibleBitmap',handle,handle,c.c_int,c.c_int)
select=fn(g,'SelectObject',handle,handle,handle)
send=fn(u,'SendMessageW',c.c_ssize_t,handle,c.c_uint,c.c_size_t,c.c_ssize_t)
child=fn(u,'GetDlgItem',handle,handle,c.c_int)
def size(h):
    r=w.RECT();u.GetClientRect(h,c.byref(r));return r.right,r.bottom
def capture(h,name):
    time.sleep(.35)
    width,height=size(h)
    dc=getdc(h);mem=compatible(dc);bmp=bitmap(dc,width,height)
    select(mem,bmp)
    fn(u,'PrintWindow',c.c_int,handle,handle,c.c_uint)(h,mem,1)
    pixels=c.create_string_buffer(width*height*4)
    fn(g,'GetBitmapBits',c.c_long,handle,c.c_long,c.c_void_p)(bmp,len(pixels),pixels)
    Image.frombytes('RGB',(width,height),pixels.raw,'raw','BGRX').save('build/'+name+'.png')
def find(p,title):
    for _ in range(150):
        if p.poll()!=None: raise RuntimeError(p.returncode)
        result=[]
        @c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
        def cb(h,x):
            n=w.DWORD()
            u.GetWindowThreadProcessId(h,c.byref(n))
            if n.value==p.pid and u.IsWindowVisible(h):
                name=c.create_unicode_buffer(512);u.GetWindowTextW(h,name,512)
                if name.value.startswith(title):result.append(h)
            return 1
        u.EnumWindows(cb,0)
        if result:return result[0]
        time.sleep(.1)
    raise RuntimeError(title)
def choose(h,i,n):
    ctrl=child(h,i)
    assert send(ctrl,0x14e,n,0)==n
    send(h,273,i+65536,ctrl)
def click(h,i):
    u.PostMessageW(h,273,i,child(h,i))
def close(p,h):
    u.PostMessageW(h,16,0,0)
    assert p.wait(timeout=12)==0
exe='build/Release/Sim2027.exe'
# Keep test launches independent of saved user choices.
import atexit, os, sys
from pathlib import Path
prefs=Path(os.environ['LOCALAPPDATA'])/'Sim2027'/'launcher.txt'
settings_only='--settings-only' in sys.argv
saved_files={path:path.read_bytes() if path.exists() else None for path in (prefs,prefs.with_name('scenery.txt'))}
def restore():
    for path,original in saved_files.items():
        if original is None: path.unlink(missing_ok=True)
        elif not path.exists() or path.read_bytes()!=original: path.write_bytes(original)
atexit.register(restore)
prefs.unlink(missing_ok=True)
def select_vehicle(h,vehicle):
    choose(h,1019,0)
    choose(h,1021,0)
    for i in range(1300,1315):
        label=c.create_unicode_buffer(256)
        send(child(h,i),13,256,c.addressof(label))
        if label.value=={"F15D":"F-15D Eagle","F14B":"F-14B Tomcat (v4)"}.get(vehicle,vehicle):
            send(h,273,i,child(h,i))
            return
    raise AssertionError(vehicle)

p=subprocess.Popen([exe])
try:
    h=find(p,'Sim2027')
    capture(h,'launcher')
    click(h,1028)
    weather=find(p,'Weather')
    assert send(child(weather,1700),0x146,0,0)==3
    capture(weather,'weather-overview')
    def tab(index,control,name):
        for key in (39,32):
            send(child(weather,1740),256,key,0)
            send(child(weather,1740),257,key,0)
        assert send(child(weather,1740),0x130b,0,0)==index
        assert u.IsWindowVisible(child(weather,control))
        assert not u.IsWindowVisible(child(weather,1760))
        capture(weather,'weather-'+name)
    choose(weather,1700,2)
    send(weather,273,1762,child(weather,1762))
    assert send(child(weather,1700),0x147,0,0)==1
    tab(1,1703,'clouds')
    choose(weather,1703,5)
    assert send(child(weather,1704),0x400,0,0)==0
    choose(weather,1703,3)
    assert send(child(weather,1704),0x400,0,0)==100
    choose(weather,1700,2)
    assert not u.IsWindowEnabled(child(weather,1704))
    tab(2,1731,'wind')
    compass=child(weather,1773)
    width,height=size(compass)
    point=(height//2)*65536+width//5
    send(compass,513,1,point)
    send(compass,514,0,point)
    direction=c.create_unicode_buffer(30)
    send(child(weather,1733),13,30,c.addressof(direction))
    assert u.IsWindowEnabled(child(weather,1732))
    capture(weather,'weather-west')
    assert direction.value=='270',(direction.value,width,height)
    send(child(weather,1731),245,0,0)
    assert u.IsWindowEnabled(child(weather,1732))!=u.IsWindowEnabled(child(weather,1206))
    choose(weather,1720,5)
    tab(3,1721,'visibility')
    tab(4,1713,'advanced')
    click(weather,2)
    time.sleep(.2)
    click(h,1014)
    settings=find(p,'Graphics & Scenery')
    capture(settings,'scenery')
    assert send(child(settings,1212),0x146,0,0)==4
    assert not child(settings,1213) and not child(settings,1206)
    assert send(child(settings,1217),0x146,0,0)==4
    for level in range(4):
        choose(settings,1214,level)
        assert send(child(settings,1217),0x147,0,0)==level
    choose(settings,1217,1)
    assert send(child(settings,1214),0x147,0,0)==4
    choose(settings,1214,3)
    assert send(child(settings,1200),0x147,0,0)==3
    for ctrl in range(1200,1203):
        assert send(child(settings,ctrl),0x146,0,0)==4
        choose(settings,ctrl,ctrl-1200)
    assert send(child(settings,1214),0x147,0,0)==4
    click(settings,2)
    time.sleep(.2)
    if settings_only:
        click(h,1028)
        weather=find(p,'Weather')
        send(weather,273,1777,0)
        for card,air in enumerate([0,0,0,0,0,3,2,1,4,0]):
            send(weather,273,1760+card,0)
            assert send(child(weather,1720),0x147,0,0)==air
        send(weather,273,1765,0)
        click(weather,1)
        time.sleep(.3)
        click(h,1014)
        settings=find(p,'Graphics & Scenery')
        choose(settings,1214,1)
        click(settings,1)
        time.sleep(.3)
        assert prefs.with_name('scenery.txt').read_text().strip().endswith('IMAGERY1 1')
        capture(h,'settings-applied')
        click(h,1028)
        weather=find(p,'Weather')
        assert send(child(weather,1720),0x147,0,0)==3
        assert send(child(weather,1704),0x400,0,0)==0
        click(weather,2)
        time.sleep(.2)
        close(p,h)
        print('Launcher settings passed')
        sys.exit(0)
    click(h,1008)
    m=find(p,'Input mappings')
    capture(m,'mapping')
    click(m,1108)
    time.sleep(.45)
    click(m,1108)
    time.sleep(.1)
    choose(m,1102,1)
    choose(m,1103,0)
    click(m,2)
    time.sleep(.2)
    def check_zone(expected):
        label=c.create_unicode_buffer(256)
        send(child(h,1006),13,256,c.addressof(label))
        assert label.value==expected,(label.value,expected)
    select_vehicle(h,"Free camera")
    choose(h,1002,0)
    check_zone("Mountain Standard Time")
    choose(h,1016,1)
    check_zone("W. Europe Standard Time")
    choose(h,1016,2)
    check_zone("Tokyo Standard Time")
    choose(h,1002,2)
    check_zone("UTC")
    choose(h,1002,1)
    check_zone("UTC")
    choose(h,1003,1)
    choose(h,1009,1)
    assert not u.IsWindowEnabled(child(h,1010))
    choose(h,1009,0)
    for field,value in [(1010,"1100"),(1011,"680")]:
        control=child(h,field)
        text=c.create_unicode_buffer(value)
        assert send(control,12,0,c.addressof(text))
    for field,value in [(1017,7),(1018,875)]:
        slider=child(h,field)
        send(slider,0x405,1,value)
        send(h,0x114,0,slider)
    capture(h,'launcher-moon')
    click(h,1)
    sim=find(p,'Sim2027   |   Moon')
    print('Moon client',size(sim),flush=True)
    assert size(sim)==(1100,680)
    close(p,sim)
finally:
    if p.poll()==None:p.terminate()
p=subprocess.Popen([exe,'--entry','gale','--fullscreen','--zone','UTC','--date','2026-12-22','--time','12:30'])
try:
    h=find(p,'Sim2027   |   Mars')
    title=c.create_unicode_buffer(512)
    u.GetWindowTextW(h,title,512)
    print(title.value,flush=True)
    assert "2026-12-22 12:30 UTC" in title.value
    print('Mars fullscreen',size(h),flush=True)
    assert size(h)==(u.GetSystemMetrics(0),u.GetSystemMetrics(1))
    close(p,h)
finally:
    if p.poll()==None:p.terminate()

def test_vehicle(vehicle):
    p=subprocess.Popen([exe])
    try:
        h=find(p,'Sim2027')
        if vehicle=="Roadster":
            assert send(child(h,1002),0x147,0,0)==1
            assert send(child(h,1003),0x147,0,0)==1
            width=c.create_unicode_buffer(32)
            send(child(h,1010),13,32,c.addressof(width))
            assert width.value=="1100",(width.value,prefs.read_text())
            assert send(child(h,1017),0x400,0,0)==7
            assert send(child(h,1018),0x400,0,0)==875
        select_vehicle(h,vehicle)
        choose(h,1002,0)
        choose(h,1027,1)
        choose(h,1003,0)
        choose(h,1015,0)
        click(h,1)
        sim=find(p,'Sim2027   |   Earth')
        label=c.create_unicode_buffer(512)
        u.GetWindowTextW(sim,label,512)
        assert vehicle in label.value and " fuel" in label.value,label.value
        print(label.value,flush=True)
        close(p,sim)
    finally:
        if p.poll()==None:p.terminate()

test_vehicle("Roadster")
test_vehicle("F15D")

p=subprocess.Popen([exe,'--actor','Actor2.XML'])
try:
    h=find(p,'Sim2027')
    name=c.create_unicode_buffer("Walk")
    index=send(child(h,1019),0x158,-1,c.addressof(name))
    assert index>0
    choose(h,1019,index)
    assert not u.IsWindowEnabled(child(h,1003))
    click(h,1)
    sim=find(p,'Sim2027   |   Earth')
    time.sleep(1.3)
    label=c.create_unicode_buffer(512)
    u.GetWindowTextW(sim,label,512)
    print(label.value,flush=True)
    assert "On foot" in label.value
    close(p,sim)
finally:
    if p.poll()==None:p.terminate()

p=subprocess.Popen([exe,'--actor','Actor2.XML','--scenario','LunarOrbit.xml','--window','1100x680'])
try:
    sim=find(p,'Sim2027   |   Moon')
    label=c.create_unicode_buffer(512)
    u.GetWindowTextW(sim,label,512)
    assert 'Explorer' in label.value,label.value
    print(label.value,flush=True)
    close(p,sim)
finally:
    if p.poll()==None:p.terminate()
