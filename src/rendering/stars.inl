// GPU timestamp feedback is applied once per presented frame or stereo pair.
// Retain bright constellations and reserve capacity for simulation and VR.
struct StarBudget {
    vector<float> magnitudes;
    double average=.45;
    float limit=7.1f;
    void update(double ms,double target,double dt){
        if(!(ms>0 && target>0 && dt>0))return;
        dt=min(dt,.1);
        average=lerp(average,min(2.,ms/target),1-exp(-dt/.6));
        if(average>.68)limit=max(6.6f,limit-float(dt*2.2));
        else if(average<.50)limit=min(10.8f,limit+float(dt*.72));
    }
    UINT count(float cutoff) const {
        return UINT(upper_bound(magnitudes.begin(),magnitudes.end(),cutoff)-magnitudes.begin());
    }
} stars;

void loadStars(){
    if(!stars.magnitudes.empty())return;
    auto raw=readFile("catalog/hyg.bin");
    constexpr size_t stride=2*sizeof(XMFLOAT4);
    if(raw.size()!=119625*stride)throw runtime_error("Unexpected HYG catalog length");
    for(size_t j=0;j<raw.size();j+=stride){
        float magnitude;
        memcpy(&magnitude,&raw[j+12],sizeof(float));
        if(!isfinite(magnitude) || (!stars.magnitudes.empty() && magnitude<stars.magnitudes.back()))
            throw runtime_error("Invalid star catalog order");
        stars.magnitudes.push_back(magnitude);
    }
    constexpr size_t row=512*stride;
    raw.resize((raw.size()+row-1)/row*row);
    texture(28,1024,int(raw.size()/row),raw.data(),raw.size(),false,1,false,false,1,DXGI_FORMAT_R32G32B32A32_FLOAT);
}
void drawStars(const Frame &view,float width,float height,bool auxiliary){
    if(stars.magnitudes.empty())return;
    float air=view.patch.z==2?0.f:clamp((75000.f-view.geo.z)/60000.f,0.f,1.f);
    float day=clamp((view.sun.y+.22f)/.26f,0.f,1.f);
    float exposure=1-air*day*day*(3-2*day);
    if(exposure<=0)return;
    float zoom=max(1.f,1.24f/(view.frustum.w-view.frustum.z));
    float cutoff=stars.limit+min(9.f,2.5f*log10f(zoom))-5*(1-exposure);
    if(auxiliary)cutoff=min(cutoff,6.6f);
    auto n=stars.count(cutoff);
    if(!n)return;
    XMFLOAT4 parameters(1/width,1/height,cutoff,exposure);
    list->SetPipelineState(starPSO.Get());
    list->SetGraphicsRoot32BitConstants(0,4,&parameters,offsetof(Frame,bodies)/4);
    list->DrawInstanced(6,n,0,0);
    list->SetGraphicsRoot32BitConstants(0,4,view.bodies,offsetof(Frame,bodies)/4);
}
