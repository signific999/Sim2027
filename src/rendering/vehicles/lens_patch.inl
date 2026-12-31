// Bake a switched lens into an existing opaque surface. Retain the outside
// fragments with their original material and UVs. No extra draw or overlay.
inline array<float,4> coverColor(const Assets::LensBinding &lens)
{
    auto tint=lens.tint*.18;
    return {float(tint.x),float(tint.y),float(tint.z),float(-3-lens.slot)};
}

inline void validateDuplicate(const ufbx_scene &scene,const ufbx_node &source,
                              const string &duplicate,double scale)
{
    const ufbx_node *other=nullptr;
    for (auto n:scene.nodes) if (n->mesh && duplicate==n->name.data) {
        if (other) throw runtime_error("Ambiguous AircraftLight LensDuplicate "+duplicate);
        other=n;
    }
    if (!other || other==&source || other->mesh->num_vertices!=source.mesh->num_vertices ||
        other->mesh->num_faces!=source.mesh->num_faces || source.mesh->num_vertices>1024)
        throw runtime_error("Invalid AircraftLight LensDuplicate "+duplicate);
    // Match polygon corners in authored order, including topology and winding.
    for (size_t j=0;j<source.mesh->num_faces;++j) {
        auto a=source.mesh->faces.data[j], b=other->mesh->faces.data[j];
        if (a.num_indices!=b.num_indices) throw runtime_error("AircraftLight LensDuplicate topology "+duplicate);
        for (unsigned k=0;k<a.num_indices;k++) {
            auto p=ufbx_get_vertex_vec3(&source.mesh->vertex_position,a.index_begin+k);
            auto q=ufbx_get_vertex_vec3(&other->mesh->vertex_position,b.index_begin+k);
            auto x=vec(ufbx_transform_position(&source.geometry_to_world,p));
            auto y=vec(ufbx_transform_position(&other->geometry_to_world,q));
            if ((x-y).length()*scale>=.0005)
                throw runtime_error("AircraftLight LensDuplicate is not coincident "+duplicate);
        }
    }
}

inline void cutLens(vector<Vertex> &vertices,size_t first,Assets::LensBinding &lens)
{
    auto point=[](const Vertex &v)->V{return {v.x,v.y,v.z};};
    auto mix=[](const Vertex &a,const Vertex &b,double t) {
        auto lerp=[&](float x,float y){return float(x+(y-x)*t);};
        return Vertex{lerp(a.x,b.x),lerp(a.y,b.y),lerp(a.z,b.z),
                      lerp(a.nx,b.nx),lerp(a.ny,b.ny),lerp(a.nz,b.nz),
                      lerp(a.u,b.u),lerp(a.v,b.v),a.color};
    };
    const double r=lens.radius;
    const size_t end=vertices.size();
    for (size_t j=first;j<end;j+=3) {
        V a=point(vertices[j]), b=point(vertices[j+1]), c=point(vertices[j+2]);
        auto outside=[&](double x,double y,double z,double center){
            return min({x,y,z})>center+r || max({x,y,z})<center-r;
        };
        if (outside(a.x,b.x,c.x,lens.at.x) || outside(a.y,b.y,c.y,lens.at.y) ||
            outside(a.z,b.z,c.z,lens.at.z)) continue;
        V n=(b-a).cross(c-a).unit();
        double d=n.dot(lens.at-a);
        if (abs(d)>=r || n.dot(n)<.99) continue;
        V u=n.cross(abs(n.z)<.9?Z:X).unit(), v=n.cross(u);
        constexpr int sides=16;
        double limit=sqrt(r*r-d*d)*cos(pi/sides);
        vector<Vertex> inside(vertices.begin()+j,vertices.begin()+j+3), next, outsidePoly, output;
        auto emit=[&](const vector<Vertex>& poly) {
            for (size_t k=2;k<poly.size();k++)
                output.insert(output.end(),{poly[0],poly[k-1],poly[k]});
        };
        for (int k=0;k<sides && inside.size()>=3;k++) {
            double angle=(2*k+1)*pi/sides;
            V axis=u*cos(angle)+v*sin(angle);
            auto dist=[&](const Vertex &p){return (point(p)-lens.at).dot(axis)-limit;};
            next.clear();
            outsidePoly.clear();
            Vertex prev=inside.back();
            double last=dist(prev);
            for (auto &cur:inside) {
                double here=dist(cur);
                if ((last<0 && here>0) || (last>0 && here<0)) {
                    auto split=mix(prev,cur,last/(last-here));
                    next.push_back(split);
                    outsidePoly.push_back(split);
                }
                if (here<=0) next.push_back(cur);
                if (here>=0) outsidePoly.push_back(cur);
                prev=cur;
                last=here;
            }
            emit(outsidePoly);
            inside.swap(next);
        }
        if (inside.size()<3) continue;
        if (vertices[j].color[3]<=-3) throw runtime_error("Overlapping LensPatch "+lens.object);
        for (auto &p:inside) p.color=coverColor(lens);
        emit(inside);
        copy_n(output.begin(),3,vertices.begin()+j);
        vertices.insert(vertices.end(),output.begin()+3,output.end());
        lens.found=true;
    }
}
