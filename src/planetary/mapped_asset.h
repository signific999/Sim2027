#pragma once
#include <windows.h>
#include <string>
#include <span>
#include <stdexcept>
namespace planet {
class MappedAsset {
    const char* view=nullptr;
    size_t length=0;
public:
    explicit MappedAsset(const std::string& path){
        HANDLE file=CreateFileA(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)throw std::runtime_error("Missing surface asset "+path);
        LARGE_INTEGER size{};
        auto mapping=GetFileSizeEx(file,&size) && size.QuadPart>0 ?
            CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr):nullptr;
        CloseHandle(file);
        if(mapping){
            view=static_cast<const char*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));
            CloseHandle(mapping);
        }
        if(!view)throw std::runtime_error("Cannot map surface asset "+path);
        length=size_t(size.QuadPart);
    }
    MappedAsset(const MappedAsset&)=delete;
    MappedAsset& operator=(const MappedAsset&)=delete;
    ~MappedAsset(){if(view)UnmapViewOfFile(view);}
    const char* data()const{return view;}
    size_t size()const{return length;}
};
}
