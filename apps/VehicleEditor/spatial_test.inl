// Exercise the hidden editor's real tree, viewport and history. All edits
// are made in memory, without writing to the installed aircraft definition.
int spatialTest()
{
    ofstream log("build/editor-spatial.log");
    try
    {
        auto check=[](bool ok,const char *reason){
            if(!ok)throw runtime_error(reason);
        };
        open(fs::absolute("vehicles/F15D/f15c_all.veh"));
        switchPage(Definition);
        if(!d.storeError.empty()) log<<fleet::utf8(d.storeError.c_str())<<endl;
        auto select=[&](const wchar_t *path){
            auto node=get(d.root(),path);
            auto it=find_if(browser.rows.begin(),browser.rows.end(),[&](auto &row){return row.node==node;});
            check(node && it!=browser.rows.end(),"Requested hierarchy row missing");
            navSelect(int(it-browser.rows.begin()));
            check(browser.selected()==node,"Tree selection mismatch");
        };
        select(L"Weapons/MountPoints/XMLMountPoint[@Name='PortInner']");
        check(canMove() && spatialItem()->type==Mount,"Mount parent did not select its position");
        int index=spatialItem()->storeIndex;
        check(index>=0 && !d.model.native->stores.at(index).radar,"Missing Sidewinder preview binding");
        select(L"Weapons/MountPoints/XMLMountPoint[@Name='PortInner']/Location");
        check(canMove() && spatialItem()->storeIndex==index,"Location and parent disagree");
        check(props.fields.size()==6 && props.fields[1].key.starts_with(L"Vehicle Y left"),
              "Location exposed duplicate source coordinates");
        V initial=spatialItem()->pos;
        auto xml=d.xml();
        view.distance=10;
        view.yaw=1.03;
        view.elevation=-.62;
        view.sunAlt=.5; view.sunYaw=1.03; view.shadows=false;
        auto completeFrame=[&](bool all){
            frameSelection(all);
            framing.since-=200;
            stepFrame();
            check(!framing.since && view.yaw==1.03 && view.elevation==-.62,"Framing changed the view direction");
        };
        completeFrame(false);
        check((view.center-initial).length()<1e-7 && abs(view.distance-10)<1e-7,"F did not preserve point zoom");
        view.render(d,960,640);
        P origin;
        check(view.project(initial,origin) && abs(origin.X-480)<.01 && abs(origin.Y-320)<.01,
              "Selected point did not project to the centre");
        setMove(true);
        check(view.pickAxis(initial,480,320)==7,"Centre handle not active");
        auto handles=view.handles(initial);
        for(int i=0;i<3;++i){
            auto tip=handles[i].at(origin,handles[i].length);
            check(view.pickAxis(initial,int(round(tip.X)),int(round(tip.Y)))==(1<<i),"Arrow hit test failed");
        }
        HDC dc=GetDC(w);
        view.paint(dc,d,spatialIndex(),0);
        ReleaseDC(w,dc);
        ofstream("build/editor-spatial.bgra",ios::binary).write(
            reinterpret_cast<const char *>(view.pixels.data()),view.pixels.size());
        log<<"F-15D mount selection, framing and XYZ handles passed"<<endl;

        auto drag=[&](int i,bool accept){
            setMove(true);
            auto &handle=handles[i];
            auto tip=handle.at(origin,handle.length);
            int x=leftWidth+int(round(tip.X)),y=barHeight+int(round(tip.Y));
            check(beginAxis(x,y) && tool==Grab && mask==(1<<i),"Could not start axis drag");
            for(int pixels:{4,9,16})
                motion(x+int(round(handle.direction.X*pixels)),y+int(round(handle.direction.Y*pixels)));
            V moved=spatialItem()->pos;
            auto delta=moved-initial;
            check(delta.dot(Viewport::axes[i])>0 && delta.cross(Viewport::axes[i]).length()<1e-7,
                  "Motion escaped the selected axis");
            check(d.xml()==xml && history.past.empty(),"Drag committed before release");
            view.render(d,960,640);
            check((d.model.native->stores.at(index).position-moved).length()<1e-6,
                  "Rendered missile did not follow the drag");
            finish(accept);
            check(!tool && !draggingAxis && canMove() && spatialItem()->storeIndex==index,
                  "Lost mount selection or capture after drag");
            return moved;
        };
        for(int i=0;i<3;++i){
            drag(i,false);
            check(!dirty && history.past.empty() && d.xml()==xml && (spatialItem()->pos-initial).length()<1e-7,
                  "Cancel did not restore position and undo history");
        }
        auto moved=drag(1,true);
        check(dirty && history.past.size()==1 && d.xml()!=xml,"Expected one undo step per drag");
        auto after=d.xml();
        auto restored=[&](V expected){
            return canMove() && spatialItem()->storeIndex==index &&
                   (body(xyz(spatialItem()->positionNode()))-expected).length()<1e-6 &&
                   (spatialItem()->pos-expected).length()<1e-6;
        };
        check(restored(moved),"Committed vehicle coordinates disagree with XML");
        auto source=d.file;
        auto saved=fs::absolute("build/editor-position-check.veh");
        d.save(saved);
        d.file=source;
        Document copy;
        copy.file=source; // resolve assets relative to the original vehicle
        copy.doc=createDoc();
        check(copy.doc->load(_variant_t(saved.c_str()))!=0,"Saved document did not parse");
        copy.rebuild();
        auto i=copy.positionIndex(get(copy.root(),L"Weapons/MountPoints/XMLMountPoint[@Name='PortInner']/Location/X"));
        check(i>=0&&(copy.items[i].pos-moved).length()<1e-6&&
              (copy.model.native->stores.at(index).position-moved).length()<1e-6,
              "Saved binding did not survive reload");
        check(copy.positionIndex(get(copy.root(),L"Weapons/MountPoints/XMLMountPoint/Orientation"))<0,
              "Orientation treated as a position");
        stepHistory(false);
        check(!dirty && d.xml()==xml && restored(initial),"Undo did not restore mount");
        stepHistory(true);
        check(dirty && d.xml()==after && restored(moved),"Redo did not restore mount");
        stepHistory(false);
        select(L"Weapons/MountPoints/XMLMountPoint[@Name='StarboardForward']");
        check(canRotateMount(),"No Sparrow rotation tool");
        int station=spatialItem()->storeIndex;
        auto span=[&](auto &rig){
            auto file=rig.folder/"geometry.bin";
            auto stream=fleet::resource::stream(file);
            fleet::legacy::Vertex vertex;
            double lo=1e9,hi=-1e9;
            while(stream.read((char*)&vertex,sizeof(vertex))){
                lo=min(lo,double(vertex.x)); hi=max(hi,double(vertex.x));
            }
            log<<file<<" longitudinal bounds "<<lo<<" "<<hi<<" length "<<hi-lo<<endl;
        };
        span(*d.model.native);
        span(*d.model.native->stores.at(station).model);
        auto beforeAngles=spatialItem()->angles;
        for(bool accept:{false,true}){
            key('R');
            check(tool==Rotate,"Rotate did not start");
            key('Y');
            motion(sx+40,sy);
            check(abs(spatialItem()->angles.y-beforeAngles.y-1)<1e-6,"Pitch drag failed");
            view.render(d,960,640);
            auto expected=spatialItem()->rotation().rotate(X);
            check((d.model.native->stores.at(station).orientation.rotate(X)-expected).length()<1e-6,"Preview orientation mismatch");
            finish(accept);
            if(accept){
                auto rotated=fs::absolute("build/renamed-orientation-check.veh");
                d.save(rotated);
                d.file=source;
                check(copy.doc->load(_variant_t(rotated.c_str()))!=0,"Saved angles did not parse");
                copy.rebuild();
                check((copy.model.native->stores.at(station).orientation.rotate(X)-expected).length()<1e-6,"Native orientation mismatch");
                auto mount=get(copy.root(),L"Weapons/MountPoints/XMLMountPoint[@Name='StarboardForward']");
                setText(mount,L"Orientation/X",L"361");
                copy.rebuild();
                check(copy.storeError.find(L"Invalid missile mount orientation")!=wstring::npos,"Accepted invalid angle");
                stepHistory(false);
            }
            check(d.xml()==xml,"Rotation cancel or undo failed");
        }
        log<<"Sparrow rotation passed"<<endl;
        completeFrame(true);
        check(view.center.length()<1e-7 && abs(view.distance-view.radius*2.55)<1e-7,
              "Frame all did not restore the full vehicle");
        log<<"F-15D live movement, cancel, commit, undo, redo and frame all passed"<<endl;
        open(fs::absolute("vehicles/F14B/F14Bv6.veh"));
        switchPage(Definition);
        auto originalXml=d.xml();
        auto missile=L"Weapons/Missiles/XMLMissile[@Name='SP1']";
        auto mountName=text(get(d.root(),missile),L"@MountName");
        auto path=L"Weapons/MountPoints/XMLMountPoint[@Name='"+mountName+L"']";
        select(path.c_str());
        auto enter=[&](wstring key,const wchar_t *value){
            auto row=find_if(props.fields.begin(),props.fields.end(),[&](auto &f){return f.key.starts_with(key);});
            check(row!=props.fields.end(),"Missing property");
            showField(int(row-props.fields.begin()));
            check(IsWindowEnabled(ctrl(PropertyValue)),"Property not editable");
            SetWindowTextW(ctrl(PropertyValue),value);
            panelCommand(UpdateValue,0);
        };
        enter(L"@Name",L"Test Belly");
        check(text(get(d.root(),missile),L"@MountName")==L"Test Belly" &&
              d.model.native->stores.size()==6,"Rename broke F-14B preview");
        check(canRotateMount(),"Lost selection on rename");
        auto slot=spatialItem()->storeIndex;
        enter(L"Vehicle Y left",L"0");
        check(abs(d.model.native->stores.at(slot).position.y)<1e-8 &&
              xyz(spatialItem()->coordinate).x==0,"Vehicle Y did not center mount");
        command(SourceCoordinates,0);
        enter(L"XML X right",L"2");
        check(abs(spatialItem()->pos.y+2*ft)<1e-6,"Source X did not map to negative vehicle Y");
        command(SourceCoordinates,0);
        check(!showSourceCoordinates && none_of(props.fields.begin(),props.fields.end(),
            [](auto &f){return f.key.starts_with(L"XML ");}),"Source fields stayed visible");
        stepHistory(false);
        enter(L"Vehicle X",L"1.25");
        check(abs(d.model.native->stores.at(slot).position.x-1.25/displayUnits::length())<1e-6,"Vehicle X not updated");
        enter(L"Pitch up",L"2.5");
        check(abs(spatialItem()->angles.y+2.5)<1e-6,"Pitch not updated");
        view.render(d,960,640);
        for(int k=0;k<4;k++)stepHistory(false);
        check(d.xml()==originalXml && d.model.native->stores.size()==6,"F-14B undo failed");
        stepHistory(true);
        check(text(get(d.root(),missile),L"@MountName")==L"Test Belly","Rename redo lost reference");
        auto renamedXml=d.xml();
        for(bool duplicate:{true,false}){
            select(L"Weapons/MountPoints/XMLMountPoint[@Name='Test Belly']");
            bool rejected=false;
            try {
                if(duplicate)enter(L"@Name",text(get(d.root(),L"Weapons/Missiles/XMLMissile[@Name='SP2']"),L"@MountName").c_str());
                else enter(L"Vehicle X",L"invalid");
            }catch(const runtime_error &){rejected=true;}
            check(rejected && d.xml()==renamedXml && d.model.native->stores.size()==6,"Invalid edit damaged bindings");
        }
        stepHistory(false);
        log<<"F-14B rename, preview, optional XML X, vehicle Y and X, pitch, undo/redo and invalid edits passed"<<endl;
        const wstring trigger=L"PrimaryTrigger";
        auto beforeAction=d.xml();
        applyAction({trigger,L"FireSelectedWeapon",L""});
        check(actionRow(browser.selected()) && browser.selected()==findAction(trigger) &&
              text(browser.selected(),L"@Function")==L"FireSelectedWeapon",
              "Named action was not selected");
        auto selectedAction=d.xml();
        enter(L"@Function",L"None");
        check(text(findAction(trigger),L"@Function")==L"None","Input action edit failed");
        stepHistory(false);
        check(d.xml()==selectedAction,"Input action undo failed");
        bool invalid=false;
        try { applyAction({trigger,L"InvalidFunction",L""}); }
        catch(const runtime_error &){invalid=true;}
        check(invalid && d.xml()==selectedAction,"Invalid input action was not rolled back");
        for(auto fn:{L"ToggleActuator",L"ToggleAccessory"}){
            invalid=false;
            try { applyAction({L"Auxiliary2",fn,L"No such target"}); }
            catch(const runtime_error &){invalid=true;}
            check(invalid && d.xml()==selectedAction,"Unknown auxiliary target was accepted");
        }
        auto row=findAction(trigger);
        browser.editList(row,VehicleTree::Action::Remove);
        d.rebuild();
        check(!findAction(trigger),"Input action removal failed");
        restore({beforeAction,-1,browser.path[0],browser.path[1]});
        log<<"Vehicle input action create, update, rollback, undo and removal passed"<<endl;
        return 0;
    }
    catch(...){
        log<<fleet::utf8(message().c_str())<<endl;
        return 1;
    }
}
