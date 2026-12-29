// This runs once at scene submission, before OpenXR splits the two views.
void ShipVisibility::update(V eye,bool vr,double zoom){
    stats={};
    if(volumes.empty() || !enabled)return;
    // Head translation in XR is applied later. Expand both sides of every
    // aperture so a lean or one eye crossing a jamb cannot close the view.
    const double pad=vr?.75:.24;
    fill_n(distances,names.size(),1e9);
    bool inside=false;
    for(auto &v:volumes){
        double d=v.box.distance(eye);
        auto &nearest=distances[countr_zero(v.cell)];
        nearest=min(nearest,d);
        if(d<=pad)stats.source|=v.cell;
        if(d==0)inside=true;
    }
    // Allow the exterior view through a window or on an unclassified platform.
    // Padding may add rooms, but must never hide the exterior when walking
    // along the outside of a bulkhead.
    if(!inside)stats.source|=outside;
    stats.visible=stats.source;
    const Portal *path[64]{};
    auto walk=[&](auto &&self,Mask from,Mask seen,unsigned depth)->void{
        for(auto &link:portals){
            if(!(link.sides&from))continue;
            // Sliding hatches are opaque except when the walker approaches.
            if(link.reach>0 && link.box.distance(eye)>link.reach+pad)continue;
            Mask to=link.sides^from;
            if(to&seen)continue;
            // Solid switchback landings separate the doors on successive floors.
            if((from==stairs || from==lower) && abs(link.box.center.z-eye.z)>3.65+pad)continue;
            bool through=true;
            for(unsigned i=0;i<depth;++i)
                if(!aligned(path[i]->box,link.box,eye,pad)){through=false;break;}
            if(!through)continue;
            stats.visible|=to;
            if(to==outside)continue;
            path[depth]=&link;
            self(self,to,seen|to,depth+1);
        }
    };
    for(Mask m=stats.source&~outside;m;m&=m-1){
        Mask start=m&(~m+1);
        walk(walk,start,start,0);
    }
    if(stats.source&outside){
        // Keep windowed interiors visible from their galleries and on approach.
        // Enter the graph via each external aperture, including the roof hatch.
        for(auto &link:portals)if(link.sides&outside){
            if(link.reach>0 && link.box.distance(eye)>link.reach+pad)continue;
            Mask room=link.sides^outside;
            if(room==stairs && link.box.distance(eye)>12+pad)continue;
            stats.visible|=room;
            path[0]=&link;
            walk(walk,room,room|outside,1);
        }
        if(hangar && (eye.z<25.4+pad || abs(eye.y)>44 || eye.x< -188 || eye.x>220))
            stats.visible|=hangar;
    }else if(stats.visible&outside){
        // Retain adjacent window banks as the eye approaches a gallery.
        // An opaque floor separates other levels away from the opening.
        for(auto &link:portals)if((link.sides&outside) && link.box.distance(eye)<=pad+1.)
            stats.visible|=link.sides;
    }
    for(auto &group:groups)if(group.range>0){
        double d=1e9;
        for(Mask m=group.cells;m;m&=m-1)d=min(d,distances[countr_zero(m)]);
        // Separate enter/leave thresholds for small controls and furniture.
        group.inRange=d<group.range*zoom*(group.inRange?1.08:.92)+pad;
    }
}
bool ShipVisibility::include(size_t batch,bool &shadow){
    auto &group=groups[batchGroups[batch]];
    if(group.cells && !(stats.visible&group.cells)){++stats.culled;return false;}
    if(!group.inRange){++stats.reduced;return false;}
    shadow=group.shadow;
    return true;
}
