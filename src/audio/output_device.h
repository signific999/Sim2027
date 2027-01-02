#pragma once
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <fstream>
#include <iomanip>

namespace sounddevice {
using Microsoft::WRL::ComPtr;
struct Device {
    std::wstring id, name;
};
struct Apartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~Apartment(){if(SUCCEEDED(result))CoUninitialize();}
};
inline std::vector<Device> devices(){
    Apartment apartment;
    std::vector<Device> result;
    ComPtr<IMMDeviceEnumerator> api;
    ComPtr<IMMDeviceCollection> list;
    UINT count=0;
    if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
                               IID_PPV_ARGS(&api))) ||
       FAILED(api->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&list)) ||
       FAILED(list->GetCount(&count)))return result;
    for(UINT i=0;i<count;i++){
        ComPtr<IMMDevice> endpoint;
        LPWSTR id=nullptr;
        if(FAILED(list->Item(i,&endpoint)) || FAILED(endpoint->GetId(&id)))continue;
        Device d{id,id};
        CoTaskMemFree(id);
        ComPtr<IPropertyStore> props;
        PROPVARIANT name{};
        if(SUCCEEDED(endpoint->OpenPropertyStore(STGM_READ,&props)) &&
           SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName,&name)) && name.vt==VT_LPWSTR)
            d.name=name.pwszVal;
        PropVariantClear(&name);
        result.push_back(std::move(d));
    }
    return result;
}
inline auto file(){return input::profile().parent_path()/"sound-output.txt";}
struct Preferences {
    std::string ids[2]; // Empty follows Windows. "off" disables this mode.
    void read(std::istream &in){
        std::string desktop,vr;
        if(in>>std::quoted(desktop)>>std::quoted(vr)){
            ids[0]=desktop;
            ids[1]=vr;
        }
    }
    void write(std::ostream &out)const{
        out<<std::quoted(ids[0])<<'\n'<<std::quoted(ids[1])<<'\n';
    }
};
inline Preferences load(){
    Preferences p;
    std::ifstream in(file());
    p.read(in);
    return p;
}
inline std::wstring resolve(const std::string &choice,const std::vector<Device> &available){
    if(choice=="off")return L"off";
    for(auto &d:available)if(fleet::utf8(d.id.c_str())==choice)return d.id;
    return {};
}
}
