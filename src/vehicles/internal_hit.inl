// Training proxies in the same body-metre coordinates as the damage mesh.
// These are abstract component regions, not a reconstruction of plumbing.
struct InternalVolume {
    int slot,node;
    V center,inverseRadius;
};
vector<InternalVolume> internals;

void bindInternals(const Rig &rig){
    internals.clear();
    if(bodyOnly||components.empty())return;
    auto add=[&](int slot,V center,V radius,int node=-1){
        if(min({radius.x,radius.y,radius.z})<=1e-5)return;
        internals.push_back({slot,node,center,{1/radius.x,1/radius.y,1/radius.z}});
    };
    // Use the same engine start plane and hub/nozzle used by the exterior
    // hit zones. Keep the proxy inside the broader skin classification.
    for(int i=0;i<(twin?2:1);i++){
        V hub=sides[i].hub;
        double width=.68*((twin||jet)?nacelleRadius:root);
        add(slotFor(Motor,i),{.5*(hub.x+nose),hub.y,hub.z},
            {.44*abs(hub.x-nose),width,width});
    }
    add(slotFor(Center),{}, {.72*abs(nose),.6*root,.6*root});
    add(slotFor(Tail),{aft,0,.25*root},{.18*abs(aft),.55*root,.48*root});
    for(auto &part:surfaces){
        auto &a=part.binding;
        if(a.cap<0)continue;
        int slot=slotFor(a.center.y>0?Port:Starboard);
        double cut=rig.nodes[a.node].pivot.y;
        double depth=clamp(.075*a.chord,.05,.2);
        double width=abs(cut)-root;
        // The inner region stays with the sweep pivot after tip loss.
        if(width>0)add(slot,{a.center.x*.55,copysign(root+.5*width,cut),a.center.z},
                        {.48*a.chord,.48*width,depth},a.sweepNode);
        add(slot,a.center,{.39*a.chord,.42*a.span,depth},a.node);
    }
}

// The caller clips to the distance travelled inside the skin. Select only
// the first volume along that segment, independently of declaration order.
// Exterior scoring, punctures and direct-hit counters belong to strike().
bool interceptInternal(V from,V to,bool cannon,double scale,Rig::DamageSystems *systems=nullptr){
    if(scale<=0||(to-from).dot(to-from)<1e-12)return false;
    double first=1;
    int slot=-1;
    for(auto &volume:internals){
        auto p=pose(volume.node);
        if(p.separated)continue;
        auto unitSpace=[&](V at){
            V v=p.q.inverse().rotate(at-p.offset);
            v.z-=p.flex.height(v.y);
            v=v-volume.center;
            auto &r=volume.inverseRadius;
            return V{v.x*r.x,v.y*r.y,v.z*r.z};
        };
        V origin=unitSpace(from),step=unitSpace(to)-origin;
        double a=step.dot(step),b=origin.dot(step),c=origin.dot(origin)-1;
        double discriminant=b*b-a*c;
        if(a<=1e-14||discriminant<=0)continue;
        double half=sqrt(discriminant);
        double enter=max(0.,(-b-half)/a),leave=min(1.,(-b+half)/a);
        if(enter>=leave||enter>=first)continue;
        first=enter;
        slot=volume.slot;
    }
    if(slot<0)return false;
    serviceHit(systems,slot,(cannon?.44:.22)*scale);
    components[slot].impair((cannon?.24:.12)*scale);
    return true;
}
