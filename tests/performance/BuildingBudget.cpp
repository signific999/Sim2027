// Offline estimate only. Local metres, flat building bases and vertical walls.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <random>
#include <unordered_map>
#include <vector>
using namespace std;
using Clock=chrono::steady_clock;
struct Edge {float x,y,u,v;};
struct Block {float h; vector<Edge> walls;};
struct Ray {float x,y,z,dx,dy,dz;};
int cell(float x){return int(floor(x/32));}
uint64_t key(int x,int y){return (uint64_t(uint32_t(x))<<32)|uint32_t(y);}
int main(){
    ifstream file("data/utah-buildings.bin",ios::binary);
    auto read=[&](auto &v){return bool(file.read((char*)&v,sizeof(v)));};
    uint32_t magic;
    if(!read(magic)||magic!=0x31425455)return 1;
    vector<Block> blocks;
    vector<Ray> rays;
    unordered_map<uint64_t,vector<int>> grid;
    auto begin=Clock::now();
    int tx,ty;
    unsigned count;
    while(read(tx)){
        if(!read(ty)||!read(count))return 2;
        while(count--){
            double lon,lat;
            Block b;
            unsigned n;
            if(!read(lon)||!read(lat)||!read(b.h)||!read(n))return 3;
            float x=float((lon+112)*84600),y=float((lat-40)*110700);
            float l=x,r=x,d=y,t=y;
            while(n--){
                float f[7];
                if(!read(f))return 4;
                if(f[0]!=14)continue;
                Edge e{x+f[1],y+f[2],f[3]-f[1],f[4]-f[2]};
                b.walls.push_back(e);
                l=min({l,e.x,e.x+e.u});r=max({r,e.x,e.x+e.u});
                d=min({d,e.y,e.y+e.v});t=max({t,e.y,e.y+e.v});
            }
            if(b.walls.empty())continue;
            for(int i=cell(l);i<=cell(r);++i)
                for(int j=cell(d);j<=cell(t);++j)grid[key(i,j)].push_back(int(blocks.size()));
            blocks.push_back(move(b));
        }
    }
    auto ms=[](auto a){return chrono::duration<double,milli>(Clock::now()-a).count();};
    cout<<blocks.size()<<" buildings, read and index "<<ms(begin)<<" ms\n";
    if(blocks.empty())return 5;
    mt19937 rng(42);
    uniform_real_distribution<float> randUnit(-1,1);
    for(int i=0;i<800000;i++){
        auto e=blocks[rng()%blocks.size()].walls.front();
        float a=randUnit(rng)*3.14159f;
        rays.push_back({e.x+16*randUnit(rng),e.y+16*randUnit(rng),6+5*randUnit(rng),8*cos(a),8*sin(a),-1});
    }
    vector<double> times;
    int hits=0;
    for(int frame=0;frame<1000;frame++){
        auto start=Clock::now();
        for(int k=0;k<800;k++){
            auto q=rays[frame*800+k];
            float first=2;
            for(int i=cell(min(q.x,q.x+q.dx));i<=cell(max(q.x,q.x+q.dx));i++)
            for(int j=cell(min(q.y,q.y+q.dy));j<=cell(max(q.y,q.y+q.dy));j++){
                auto it=grid.find(key(i,j));
                if(it==grid.end())continue;
                for(int id:it->second){
                    auto &b=blocks[id];
                    if(q.z+q.dz>b.h)continue;
                    for(auto e:b.walls){
                        float det=q.dx*e.v-q.dy*e.u;
                        if(det==0)continue;
                        float x=e.x-q.x,y=e.y-q.y;
                        float t=(x*e.v-y*e.u)/det,s=(x*q.dy-y*q.dx)/det;
                        if(t>=0&&t<=1&&t<first&&s>=0&&s<=1&&q.z+t*q.dz<=b.h)first=t;
                    }
                }
            }
            hits+=first<=1;
        }
        times.push_back(ms(start));
    }
    sort(times.begin(),times.end());
    cout<<hits<<" wall hits, 800 segments median "<<times[500]<<" ms p95 "<<times[950]<<" ms\n";
    return !hits;
}
