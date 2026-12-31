// Reference targets never authorize touchdown.
void appendLandmarks(Body body){
    for(const auto &p:geography::landmarks())
        if(p.body==body)marks.push_back({p.body,p.lat,p.lon,p.name});
}
