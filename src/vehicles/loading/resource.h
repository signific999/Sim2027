#pragma once
#include <windows.h>
#include <compressapi.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <sstream>
#pragma comment(lib, "Cabinet.lib")

namespace fleet::resource
{
// The runtime consumes cooked rig buffers directly. No source meshes or loose
// texture files are reconstructed in the vehicle folder or editor cache.
struct Entry {
    char name[24];
    uint64_t offset, stored, bytes;
};
static_assert(sizeof(Entry)==48);
inline Entry find(std::ifstream &in, const std::filesystem::path &path)
{
    in.exceptions(std::ios::failbit | std::ios::badbit);
    in.open(path.parent_path(),std::ios::binary | std::ios::ate);
    const uint64_t length = in.tellg();
    in.seekg(0);
    char magic[8];
    uint32_t count;
    in.read(magic,8).read(reinterpret_cast<char*>(&count),4);
    if (memcmp(magic,"S27RIG01",8) || count>200)
        throw std::runtime_error("Invalid Sim2027 vehicle resource");
    for (uint32_t i=0;i<count;++i) {
        Entry e;
        in.read(reinterpret_cast<char*>(&e),sizeof e);
        if (e.name[23] || e.offset<12+count*sizeof e || e.offset>length ||
            e.stored>length-e.offset || !e.stored || !e.bytes ||
            e.bytes>512ull*1024*1024 || e.stored>512ull*1024*1024)
            throw std::runtime_error("Invalid vehicle buffer");
        if (path.filename()==e.name) return e;
    }
    throw std::runtime_error("Missing vehicle buffer "+path.filename().string());
}
inline bool packaged(const std::filesystem::path &path)
{
    return path.parent_path().extension()==".s27";
}
inline uint64_t size(const std::filesystem::path &path)
{
    if (!packaged(path)) return std::filesystem::file_size(path);
    std::ifstream in;
    return find(in,path).bytes;
}
inline std::vector<char> read(const std::filesystem::path &path)
{
    std::ifstream in;
    if (!packaged(path)) {
        in.exceptions(std::ios::failbit | std::ios::badbit);
        in.open(path,std::ios::binary);
        std::vector<char> data(resource::size(path));
        in.read(data.data(),data.size());
        return data;
    }
    auto e=find(in,path);
    in.seekg(e.offset);
    std::vector<char> packed(e.stored),data(e.bytes);
    in.read(packed.data(),packed.size());
    DECOMPRESSOR_HANDLE decoder{};
    if (!CreateDecompressor(COMPRESS_ALGORITHM_MSZIP,nullptr,&decoder))
        throw std::runtime_error("Vehicle decompressor unavailable");
    size_t actual=0;
    BOOL ok=Decompress(decoder,packed.data(),packed.size(),data.data(),data.size(),&actual);
    CloseDecompressor(decoder);
    if (!ok || actual!=data.size()) throw std::runtime_error("Damaged vehicle resource");
    return data;
}
inline std::istringstream stream(const std::filesystem::path &path)
{
    auto data=read(path);
    return std::istringstream(std::string(data.begin(),data.end()));
}
}
