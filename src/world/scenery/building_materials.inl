// Eight families, six finishes each. RG tangent normal, B reflectance, A roughness.
// Built once, mipmapped in linear space. No disk dependency for packaged builds.
if(!gpu.textures[31]){
    constexpr int side=128;
    vector<unsigned char> atlas;
    atlas.reserve(4200000);
    for(int slice=0;slice<48;slice++){
        int family=slice/6,variant=slice%6;
        vector<float> relief(side*side),value(side*side);
        unsigned state=12347u+slice*211;
        auto randomUnit=[&](){state=1664525u*state+1013904223u;return float(state>>8)/16777216.f;};
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int row=y/(variant%2?8:16);
            int u=(x+((row&1)?16:0))%32,v=y%(variant%2?8:16);
            float grit=randomUnit()-.5f;
            float level=.76f,depth=0;
            switch(family){
            case 0: // running bond masonry
                depth=(u<2 || v==0)?-1.f:0.f;
                level+=depth*.24f+.16f*float(sin(row*78+((x+16*(row&1))/32%4)*39+slice));break;
            case 1: // painted clapboards
                depth=v*.065f;level+=depth*.19f-(v==0?.23f:0);break;
            case 2: // precast panels with tie holes
                depth=(x%64<2 || y%32<2 || ((x%32==5)&&(y%16==4)))?-.8f:0;
                level+=depth*.31f;break;
            case 3: // ribbed cladding
                depth=.36f*float(cos(6.2831853*x/(variant%2?8:16)));level+=depth*.32f;break;
            case 4: // anodized curtain wall
                depth=(x%32<2 || y%64<2)?.9f:0;level-=depth*.29f;break;
            case 5: // shingles
                depth=v*.05f-(u==0?.23f:0);level+=depth*.22f-(v==0?.27f:0);break;
            case 6: // standing seam
                depth=x%16<2?.95f:0;level-=depth*.26f;break;
            case 7: // membrane sheets
                depth=(x%64==0 || y%64==0)?.35f:0;level-=depth*.45f;break;
            }
            relief[y*side+x]=depth+grit*.07f;
            value[y*side+x]=level+grit*(family==5?.28f:.085f)+.04f*float(sin(6.2831853*x/128+slice));
        }
        auto byte=[](float x){return (unsigned char)(255*clamp(x,0.f,1.f)+.5f);};
        size_t base=atlas.size();
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            auto at=[&](int i,int j){return relief[(j&127)*128+(i&127)];};
            atlas.push_back(byte(.5f+.32f*(at(x-1,y)-at(x+1,y))));
            atlas.push_back(byte(.5f+.32f*(at(x,y-1)-at(x,y+1))));
            atlas.push_back(byte(value[y*side+x]));
            atlas.push_back(byte((family==4||family==6?.24f:.65f)+variant*.045f));
        }
        for(int w=side;w>1;w/=2){
            for(int y=0;y<w;y+=2)for(int x=0;x<w;x+=2)for(int c=0;c<4;c++){
                size_t k=base+(y*w+x)*4+c;
                atlas.push_back((atlas[k]+atlas[k+4]+atlas[k+4*w]+atlas[k+4*w+4]+2)/4);
            }
            base+=w*w*4;
        }
    }
    gpu.texture(31,128,128,atlas.data(),atlas.size(),false,8,false,false,48,DXGI_FORMAT_R8G8B8A8_UNORM);
}
