        for(bool stereo:{false,true}){
            UINT width=stereo?2160:2560,height=stereo?2160:1440;
            auto benchTarget=gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D,0,width,height,1,1,gpu.format,{1,0},
                D3D12_TEXTURE_LAYOUT_UNKNOWN,D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},D3D12_RESOURCE_STATE_COMMON);
            auto base=camera.frame(world,float(width)/height,0,stereo);
            Frame eyes[]={base,base};
            if(stereo)for(int eye=0;eye<2;++eye){
                XrView v{XR_TYPE_VIEW};
                v.pose.orientation.w=1;
                v.pose.position.x=eye?.032f:-.032f;
                v.fov=eye?XrFovf{-.74f,.86f,.8f,-.8f}:XrFovf{-.86f,.74f,.8f,-.8f};
                eyes[eye]=XR::eyeFrame(base,v);
            }
            vector<double> paired,totals;
            for(int cycle=-16;cycle<100;++cycle){
                double ms[2]{};
                for(int pass=0;pass<2;++pass){
                    int on=(cycle+16+pass)%2;
                    selectGround(on);
                    ms[on]=gpu.render(benchTarget.Get(),eyes[0]);
                    if(stereo)ms[on]+=gpu.render(benchTarget.Get(),eyes[1],true);
                }
                if(cycle>=0){paired.push_back(ms[1]-ms[0]);totals.push_back(ms[1]);}
            }
            sort(paired.begin(),paired.end());sort(totals.begin(),totals.end());
            cout<<groundLabel<<" "<<width<<"x"<<height<<(stereo?" stereo pair":" desktop")
                <<" GPU ms, median "<<(totals[49]+totals[50])*.5<<" p95 "<<totals[94]
                <<" paired delta "<<(paired[49]+paired[50])*.5<<" p95 "<<paired[94]<<endl;
        }
