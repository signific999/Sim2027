// Walk-up cargo controls. Both outboard faces share the cockpit command IDs.
// Points are in metres in the host's forward / port / up body frame.
string scoutHint;
unsigned scoutHeld=0;
static int scoutPanelHit(V origin,V direction,int side){
    if(direction.y*side>=-1.e-5)return 0;
    double distance=(side*4.235-origin.y)/direction.y;
    if(distance<0||distance>2.2)return 0;
    V hit=origin+direction*distance;
    double across=(hit.x-2.16)*side;
    for(int row=0;row<3;++row){
        if(abs(hit.z+2.335+row*.165)>.063)continue;
        if(abs(across-.145)<=.1275)return row*2+1;
        if(abs(across+.145)<=.1275)return row*2+2;
    }
    return 0;
}
void scoutButtons(bool focused,bool vr=false){
    scoutHint.clear();
    if(carrierIndex<0||carrierIndex>=int(units.size())){scoutHeld=0;return;}
    auto &host=*units[carrierIndex].sim;
    auto &bay=host.cargo;
    // Sample before gating proximity. Walking into reach with a held trigger
    // or moving across two switches must never start a second operation.
    auto key=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
    bool click=vr?input::xrValues[5]>((scoutHeld&1u)?.30f:.68f):key(VK_LBUTTON)||key(VK_RETURN);
    unsigned held=click?1u:0u;
    for(int i=1;i<=6;++i)if(key(VK_NUMPAD0+i))held|=1u<<i;
    unsigned pressed=held&~scoutHeld;
    scoutHeld=held;
    if(!focused||occupied>=0||mode!="Normal"||expedition.visible||!bay.installed||bay.detached||bay.changing||
       walker.planet!=host.origin.planet||key(VK_CONTROL)||key(VK_MENU))return;
    V eye=shipLocal(host,walker);
    int side=eye.y>0?1:-1;
    V center{2.16,side*4.235,-2.50};
    if(eye.y*side<=4.235||(eye-center).length()>2.4)return;

    // Same frame as Camera::frame for an unmounted walker, including pitch.
    auto toLocal=host.vehicle.body.attitude.inverse()*Q::rotation(Z*(pi*.5-walker.yaw))*Q::rotation(Y*(-walker.pitch));
    int hit=0;
    if(!vr||host.aimValid)
        hit=scoutPanelHit(vr?eye+toLocal.rotate(host.aimOffset):eye,
                          toLocal.rotate(vr?host.aimDirection:X),side);
    static constexpr const char* labels[]={"","OPEN","CLOSE","OUT","IN","STOP","RESUME"};
    scoutHint=bay.guidance.empty()?bay.status:bay.guidance;
    if(hit)scoutHint+=string(vr?"  Trigger  ":"  Click  ")+labels[hit];
    else scoutHint+=vr?"  Aim at lift control":"  Num 1 Open  2 Close  3 Out  4 In  5 Stop  6 Resume";

    unsigned requests=pressed&~1u;
    if((pressed&1u)&&hit)requests|=1u<<hit;
    int command=0;
    for(int i=1;i<=6;++i)if(requests==(1u<<i))command=i;
    if(requests&(1u<<5))command=5; // Stop overrides conflicting presses.
    if(command&&(!bay.request||command==5)){
        bay.request=command;
        if(vr)host.panelPulse=true;
    }
}
#include "scout_guidance.inl"
