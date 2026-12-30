#pragma once
#include "src/planetary/venus.h"
#include "src/planetary/regions.h"

// Additional Magellan products built by tools/terrain/venus.py. Only map
// them on Venus. The original GTDR-only installation remains usable.
namespace roaming {
struct VenusSurvey {
    static constexpr size_t materialBytes=8192*4096*4;
    struct Mapping {
        size_t length=0;
        std::span<const unsigned char> data()const{return {bytes,length};}
        const unsigned char* bytes=nullptr;
        Mapping(const Mapping&)=delete;
        explicit Mapping(const char* path, bool stereo,bool reconstructed=false){
            char raw[2]{};
            if(reconstructed && GetEnvironmentVariableA("SIM2027_VENUS_RAW",raw,2)==1 && raw[0]=='1')return;
            char baseOnly[2]{};
            if(GetEnvironmentVariableA("SIM2027_VENUS_BASE_ONLY",baseOnly,2)==1 && baseOnly[0]=='1')return;
            HANDLE f=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(f==INVALID_HANDLE_VALUE){
                if(GetLastError()==ERROR_FILE_NOT_FOUND)return;
                throw runtime_error(string("Cannot open ")+path);
            }
            LARGE_INTEGER size{};
            if(!GetFileSizeEx(f,&size)){CloseHandle(f);throw runtime_error(string("Cannot size ")+path);}
            HANDLE map=CreateFileMappingW(f,nullptr,PAGE_READONLY,0,0,nullptr);
            CloseHandle(f);
            if(map){
                bytes=static_cast<const unsigned char*>(MapViewOfFile(map,FILE_MAP_READ,0,0,0));
                CloseHandle(map);
            }
            length=size_t(size.QuadPart);
            bool valid=stereo || length==materialBytes;
            if(!bytes || !valid){
                if(bytes)UnmapViewOfFile(bytes);
                throw runtime_error(string("Invalid Venus survey ")+path);
            }
        }
        ~Mapping(){if(bytes)UnmapViewOfFile(bytes);}
    };
    Mapping material{"data/orbit/Venus.material",false};
    Mapping stereo{"data/orbit/Venus.stereo",true};

    Mapping rebuilt{"data/orbit/Venus.reconstruction",true,true};
    Mapping packages{"data/orbit/Venus.regions",true};
    Mapping radar{"data/orbit/Venus.ovda",true};
    bool useRebuilt()const{
        using namespace planet::venus;
        return stereo.length>=indexBytes && rebuilt.length==8+stereo.length+
               (stereo.length-indexBytes)/tileBytes*1024 &&
               !memcmp(rebuilt.bytes,"VSRF0001",8) &&
               !memcmp(rebuilt.bytes+8,stereo.bytes,indexBytes);
    }
    planet::venus::Stereo tiles{useRebuilt()?rebuilt.data().subspan(8,stereo.length):stereo.data()};
    void appendLayers(std::vector<std::int16_t>& atlas,planet::RegionCache& cache)const{
        using namespace planet::venus;
        auto append=[&](int slot,std::span<const unsigned char> payload){
            auto offset=atlas.size();
            atlas[indexRow*atlasWidth+slot]=std::int16_t(offset/atlasWidth);
            atlas.resize(offset+(payload.size()+atlasWidth-1)/atlasWidth*atlasWidth);
            std::copy(payload.begin(),payload.end(),atlas.begin()+offset);
        };
        if(useRebuilt())append(16382,rebuilt.data().subspan(8+stereo.length));
        std::vector<planet::Region> layers;
        if(packages.bytes)layers=planet::regions(packages.data());
        else if(radar.length==1024*768){
            constexpr double scale=planet::radians*6051000/75;
            layers.push_back({(398000-19009775.9367/75)/scale,(8871191.6025/75-139400)/scale,
                              1024/scale,768/scale,1024,768,1,radar.data()});
        }
        int first=planet::appendRegions(atlas,layers,cache);
        atlas[indexRow*atlasWidth+16383]=std::int16_t(first);
    }
    double correction(double lon,double lat)const{
        planet::Sample sample{};
        sample.valid=true;
        tiles.apply(lon,lat,sample);
        return sample.residual;
    }
};
}
