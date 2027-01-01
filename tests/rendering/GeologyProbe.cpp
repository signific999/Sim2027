// From the repository root in a Visual Studio developer shell
// cl /nologo /std:c++20 /EHsc /Fo:build/ /Fe:build/GeologyProbe.exe tests/rendering/GeologyProbe.cpp
// Dispatch the production vertex function independently of terrain or asset packs.
#define NOMINMAX
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")
using Microsoft::WRL::ComPtr;

static void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
static std::string read(const char* path){
    std::ifstream file(path);
    check(file.good(),path);
    return {std::istreambuf_iterator<char>(file),{}};
}
using Point=std::array<float,3>;
struct Vertex {Point p,n;float u,v;};
static void validate(const Vertex *v,unsigned group,unsigned material){
    constexpr unsigned vertices[]={45,90,168},sides[]={5,6,8};
    std::map<std::pair<Point,Point>,int> edges;
    for(unsigned i=0;i<vertices[group];++i){
        auto &a=v[i];
        auto &b=v[i/3*3+(i+1)%3];
        check(std::isfinite(a.u+a.v) && a.p[1]>=-1.06 && a.p[1]<=1. &&
              std::hypot(a.p[0],a.p[2])<2.7,"invalid vertex");
        check(std::abs(std::hypot(a.n[0],a.n[1],a.n[2])-1.)<1e-5,"invalid normal");
        check(a.p!=b.p && ++edges[{a.p,b.p}]==1,"degenerate or duplicated edge");
    }
    unsigned open=0;
    for(auto &[edge,n]:edges){
        auto &[a,b]=edge;
        if(!edges.contains({b,a})){
            check(a[1]<-.59 && b[1]<-.59,"crack above the buried skirt");
            ++open;
        }
    }
    check(open==(group==2 && material==5?14:sides[group]),"wrong skirt topology");
}
int main() try {
    std::string clutter=read("shaders/terrain/clutter.hlsli");
    auto begin=clutter.find("uint mixBits("),end=clutter.find("#include",begin);
    check(begin<end,"missing placement hash");
    std::string code=R"(
        static const float pi=3.14159265;
        float geologySpan(float2 p);
        float geologyBand(float2 p,float frequency,float span);
    )"+clutter.substr(begin,end-begin)+read("shaders/terrain/geology.hlsli")+R"(
        struct Vertex {float3 p,n;float2 uv;};
        RWStructuredBuffer<Vertex> results:register(u0);
        [numthreads(168,1,1)]
        void probe(uint3 id:SV_GroupID,uint v:SV_GroupIndex){
            if(v>=(id.x==0?45:id.x==1?90:168))return;
            Vertex o=(Vertex)0;
            geologyVertex(v,id.x+12,id.y/15.,1.,id.z+1,o.p,o.n,o.uv);
            results[((id.z*16+id.y)*3+id.x)*168+v]=o;
        }
    )";
    ComPtr<ID3DBlob> binary,errors;
    auto hr=D3DCompile(code.data(),code.size(),"GeologyProbe",nullptr,nullptr,"probe","cs_5_0",0,0,&binary,&errors);
    if(errors)std::cerr<<static_cast<const char*>(errors->GetBufferPointer());
    check(SUCCEEDED(hr),"geology probe compile failure");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,
          D3D11_SDK_VERSION,&device,nullptr,&context)),"D3D11 device");
    ComPtr<ID3D11ComputeShader> compute;
    check(SUCCEEDED(device->CreateComputeShader(binary->GetBufferPointer(),binary->GetBufferSize(),
          nullptr,&compute)),"create shader");
    ComPtr<ID3D11Buffer> gpu,staging;
    D3D11_BUFFER_DESC desc{168*3*16*10*sizeof(Vertex),D3D11_USAGE_DEFAULT,D3D11_BIND_UNORDERED_ACCESS,
                           0,D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,sizeof(Vertex)};
    check(SUCCEEDED(device->CreateBuffer(&desc,nullptr,&gpu)),"vertex output");
    ComPtr<ID3D11UnorderedAccessView> view;
    check(SUCCEEDED(device->CreateUnorderedAccessView(gpu.Get(),nullptr,&view)),"vertex UAV");
    desc.Usage=D3D11_USAGE_STAGING;
    desc.BindFlags=desc.MiscFlags=desc.StructureByteStride=0;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    check(SUCCEEDED(device->CreateBuffer(&desc,nullptr,&staging)),"staging");
    context->CSSetShader(compute.Get(),nullptr,0);
    context->CSSetUnorderedAccessViews(0,1,view.GetAddressOf(),nullptr);
    context->Dispatch(3,16,10);
    context->CopyResource(staging.Get(),gpu.Get());
    D3D11_MAPPED_SUBRESOURCE data{};
    check(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&data)),"readback");
    for(unsigned id=0;id<3*16*10;++id)
        validate(static_cast<const Vertex*>(data.pData)+id*168,id%3,id/48+1);
    context->Unmap(staging.Get(),0);
    std::cout<<"Geology GPU mesh checks passed for 10 materials, 16 seeds and 3 size classes\n";
}catch(const std::exception &e){
    std::cerr<<e.what()<<"\n";
    return 1;
}
