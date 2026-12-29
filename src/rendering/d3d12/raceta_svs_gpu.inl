    // One reusable copy per sequential eye, before airfields and cockpit geometry.
    Resource surveyDepth;
    void captureSurveyDepth(D3D12_CPU_DESCRIPTOR_HANDLE color,D3D12_CPU_DESCRIPTOR_HANDLE z){
        auto d=depth->GetDesc();
        if(!surveyDepth || surveyDepth->GetDesc().Width!=d.Width || surveyDepth->GetDesc().Height!=d.Height){
            d.Flags=D3D12_RESOURCE_FLAG_NONE;
            surveyDepth=make(d,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            D3D12_SHADER_RESOURCE_VIEW_DESC v{};
            v.Format=DXGI_FORMAT_R32_FLOAT;
            v.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            v.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;
            v.Texture2D.MipLevels=1;
            dev->CreateShaderResourceView(surveyDepth.Get(),&v,irisSlot(environmentSlot+10));
        }
        list->OMSetRenderTargets(0,nullptr,false,nullptr);
        barrier(depth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,D3D12_RESOURCE_STATE_COPY_SOURCE);
        barrier(surveyDepth.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyResource(surveyDepth.Get(),depth.Get());
        barrier(surveyDepth.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        barrier(depth.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_DEPTH_WRITE);
        list->OMSetRenderTargets(1,&color,false,&z);
    }
