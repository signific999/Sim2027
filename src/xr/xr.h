#pragma once
#include <chrono>
#include "src/rendering/d3d12/gpu.h"
struct XRFailure : runtime_error { using runtime_error::runtime_error; };
#define CHECK(call)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        auto result = (call);                                                                                          \
        if (XR_FAILED(result))                                                                                         \
            throw XRFailure(#call " OpenXR " + to_string(result));                                                 \
    } while (0)
#include "xr_controls.h"
struct XR
{
    XRControls controls;
    XrQuaternionf lastHead{0,0,0,1};
    XrInstance instance{};
    XrSystemId system{};
    XrSession session{};
    XrSpace space{}, headSpace{};
    XrPosef center{{0, 0, 0, 1}, {}};
    bool recenterHeld = false, recenterPending = false;
    void adjust(dyn::V motion, double yaw)
    {
        if (!motion.length() && yaw == 0)
            return;
        auto &r = center.orientation;
        dyn::Q q{r.w, {r.x, r.y, r.z}};
        auto move = q.rotate(motion);
        center.position.x -= float(move.x);
        center.position.y -= float(move.y);
        center.position.z -= float(move.z);
        auto next = q * dyn::Q::rotation(dyn::Y * yaw);
        r = {float(next.v.x), float(next.v.y), float(next.v.z), float(next.w)};
    }
    void recenterAt(const XrPosef &head)
    {
        center.position = head.position;
        // Project OpenXR forward (-Z) onto the LOCAL floor. Keep the previous
        // heading when looking nearly straight up or down, where yaw is unstable.
        auto q = head.orientation;
        auto forward = XMVector3Rotate(XMVectorSet(0, 0, -1, 0), XMVectorSet(q.x, q.y, q.z, q.w));
        float x = XMVectorGetX(forward), z = XMVectorGetZ(forward);
        if (x*x + z*z > .0001f)
        {
            float halfYaw = .5f * atan2f(-x, -z);
            center.orientation = {0, sinf(halfYaw), 0, cosf(halfYaw)};
        }
    }
    void requestRecenter(bool down)
    {
        if (down && !recenterHeld)
            recenterPending = true;
        recenterHeld = down;
    }
    XrSwapchain swap[2]{};
    XrViewConfigurationView sizes[2]{};
    vector<XrSwapchainImageD3D12KHR> images[2];
    bool active = false;
    unsigned submitted = 0;
    uint64_t missed = 0;
    XrTime lastSubmission = 0;
    double period = 0;
    double waitFrameMS = 0;
    static Frame eyeFrame(Frame base, const XrView &v, XrPosef origin = {{0, 0, 0, 1}, {}})
    {
        Frame f = base;
        f.stereoEye = true;
        f.frustum = {tan(v.fov.angleLeft), tan(v.fov.angleRight), tan(v.fov.angleDown), tan(v.fov.angleUp)};
        auto q = v.pose.orientation;
        auto rot = XMVectorSet(q.x, q.y, q.z, q.w);
        // OpenXR uses -Z forward. Apply the inverse seated pose before
        // mapping both directions and displacements into the full camera basis.
        auto r = origin.orientation;
        auto inverse = XMQuaternionConjugate(XMVectorSet(r.x, r.y, r.z, r.w));
        auto convert = [&](XMVECTOR a) {
            auto local = XMVector3Rotate(a, inverse);
            auto world = XMVectorScale(XMLoadFloat4(&base.right), XMVectorGetX(local));
            world = XMVectorAdd(world, XMVectorScale(XMLoadFloat4(&base.up), XMVectorGetY(local)));
            world = XMVectorSubtract(world, XMVectorScale(XMLoadFloat4(&base.forward), XMVectorGetZ(local)));
            XMFLOAT4 out;
            XMStoreFloat4(&out, world);
            return out;
        };
        f.right = convert(XMVector3Rotate(XMVectorSet(1, 0, 0, 0), rot));
        f.up = convert(XMVector3Rotate(XMVectorSet(0, 1, 0, 0), rot));
        f.forward = convert(XMVector3Rotate(XMVectorSet(0, 0, -1, 0), rot));
        auto pos = v.pose.position;
        auto offset =
            convert(XMVectorSet(pos.x - origin.position.x, pos.y - origin.position.y, pos.z - origin.position.z, 0));
        f.right.w = offset.x;
        f.up.w = offset.y;
        f.forward.w = offset.z;
        return f;
    }
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    bool mirrorSupported = true;
    void open(GPU &g)
    {
        const char *extension = XR_KHR_D3D12_ENABLE_EXTENSION_NAME;
        XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
        strcpy_s(info.applicationInfo.applicationName, "Sim2027");
        info.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
        info.enabledExtensionCount = 1;
        info.enabledExtensionNames = &extension;
        CHECK(xrCreateInstance(&info, &instance));
        XrSystemGetInfo request{XR_TYPE_SYSTEM_GET_INFO};
        request.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        CHECK(xrGetSystem(instance, &request, &system));
        PFN_xrGetD3D12GraphicsRequirementsKHR requirements;
        CHECK(
            xrGetInstanceProcAddr(instance, "xrGetD3D12GraphicsRequirementsKHR", (PFN_xrVoidFunction *)&requirements));
        XrGraphicsRequirementsD3D12KHR req{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR};
        CHECK(requirements(instance, system, &req));
        if (!g.dev)
            g.init(&req.adapterLuid, req.minFeatureLevel);
        else
        {
            auto luid = g.dev->GetAdapterLuid();
            if (luid.LowPart != req.adapterLuid.LowPart || luid.HighPart != req.adapterLuid.HighPart)
                throw runtime_error("Headset uses a different GPU. Start Sim2027 in VR.");
            D3D12_FEATURE_DATA_FEATURE_LEVELS levels{1, &req.minFeatureLevel};
            DX(g.dev->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS, &levels, sizeof(levels)));
            if (levels.MaxSupportedFeatureLevel < req.minFeatureLevel)
                throw runtime_error("GPU does not meet the headset feature level");
        }
        XrGraphicsBindingD3D12KHR binding{XR_TYPE_GRAPHICS_BINDING_D3D12_KHR};
        binding.device = g.dev.Get();
        binding.queue = g.queue.Get();
        XrSessionCreateInfo s{XR_TYPE_SESSION_CREATE_INFO, &binding};
        s.systemId = system;
        CHECK(xrCreateSession(instance, &s, &session));
        controls.bind(instance, session);
        XrReferenceSpaceCreateInfo ref{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        ref.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        ref.poseInReferenceSpace.orientation.w = 1;
        CHECK(xrCreateReferenceSpace(session, &ref, &space));
        ref.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
        CHECK(xrCreateReferenceSpace(session, &ref, &headSpace));
        uint32_t n;
        CHECK(xrEnumerateSwapchainFormats(session, 0, &n, nullptr));
        vector<int64_t> formats(n);
        CHECK(xrEnumerateSwapchainFormats(session, n, &n, formats.data()));
        recenterPending = true;
        for (auto f : {DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_B8G8R8A8_UNORM})
            if (find(formats.begin(), formats.end(), f) != formats.end())
            {
                format = f;
                break;
            }
        if (!format)
            throw runtime_error("Unsupported headset format");
        for (auto &v : sizes)
            v.type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
        CHECK(xrEnumerateViewConfigurationViews(instance, system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &n,
                                                sizes));
        if (n != 2)
            throw runtime_error("Expected stereo views");
        for (int i = 0; i < 2; i++)
        {
            XrSwapchainCreateInfo ci{XR_TYPE_SWAPCHAIN_CREATE_INFO};
            ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
            ci.format = format;
            ci.width = sizes[i].recommendedImageRectWidth;
            ci.height = sizes[i].recommendedImageRectHeight;
            ci.sampleCount = ci.faceCount = ci.arraySize = ci.mipCount = 1;
            if (i == 0)
            {
                ci.usageFlags |= XR_SWAPCHAIN_USAGE_TRANSFER_SRC_BIT;
                auto result = xrCreateSwapchain(session, &ci, &swap[i]);
                if (XR_FAILED(result))
                {
                    mirrorSupported = false;
                    cerr << "OpenXR mirror unavailable, retrying without transfer source: " << result << endl;
                    ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
                    CHECK(xrCreateSwapchain(session, &ci, &swap[i]));
                }
            }
            else
                CHECK(xrCreateSwapchain(session, &ci, &swap[i]));
            CHECK(xrEnumerateSwapchainImages(swap[i], 0, &n, nullptr));
            images[i].resize(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
            CHECK(xrEnumerateSwapchainImages(swap[i], n, &n, (XrSwapchainImageBaseHeader *)images[i].data()));
            cout << "Eye " << i << " " << ci.width << "x" << ci.height << endl;
        }
    }
    bool draw(GPU &g, Frame base, double &ms, ID3D12Resource *mirror = nullptr,
              void (*eyeOverlay)(GPU &,const Frame &)=nullptr)
    {
        XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
        XrResult poll;
        while ((poll = xrPollEvent(instance, &event)) == XR_SUCCESS)
        {
            if (event.type == XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING)
                return false;
            if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED)
            {
                auto state = ((XrEventDataSessionStateChanged *)&event)->state;
                if (state == XR_SESSION_STATE_READY)
                {
                    XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                    begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    CHECK(xrBeginSession(session, &begin));
                    active = true;
                }
                if (state == XR_SESSION_STATE_STOPPING)
                {
                    CHECK(xrEndSession(session));
                    active = false;
                }
                if (state == XR_SESSION_STATE_EXITING || state == XR_SESSION_STATE_LOSS_PENDING)
                    return false;
            }
            event = {XR_TYPE_EVENT_DATA_BUFFER};
        }
        CHECK(poll);
        if (!active)
        {
            controls.rayValid=false;
            input::xrValues.fill(0);
            Sleep(20);
            return true;
        }
        XrFrameState state{XR_TYPE_FRAME_STATE};
        auto waitStart=std::chrono::steady_clock::now();
        CHECK(xrWaitFrame(session, nullptr, &state));
        waitFrameMS=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-waitStart).count();
        CHECK(xrBeginFrame(session, nullptr));
        controls.sync(session);
        controls.locatePanelRay(session,space,state.predictedDisplayTime);
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
        end.displayTime = state.predictedDisplayTime;
        end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        layer.space = space;
        XrCompositionLayerProjectionView proj[2] = {};
        auto header = (const XrCompositionLayerBaseHeader *)&layer;
        if (state.shouldRender)
        {
            XrViewLocateInfo loc{XR_TYPE_VIEW_LOCATE_INFO};
            loc.space = space;
            loc.displayTime = end.displayTime;
            loc.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
            XrViewState valid{XR_TYPE_VIEW_STATE};
            XrView views[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
            uint32_t n;
            CHECK(xrLocateViews(session, &loc, &valid, 2, &n, views));
            if (n == 2 && (valid.viewStateFlags & 3) == 3)
            {
                if (recenterPending)
                {
                    // Capture a single head pose shared by both eyes. Keep compositor
                    // poses in the original LOCAL space for runtime reprojection.
                    XrSpaceLocation head{XR_TYPE_SPACE_LOCATION};
                    CHECK(xrLocateSpace(headSpace, space, end.displayTime, &head));
                    constexpr auto required =
                        XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
                    if ((head.locationFlags & required) == required)
                    {
                        recenterAt(head.pose);
                        recenterPending = false;
                    }
                }
                lastHead=views[0].pose.orientation;
                ms = 0;
                for (int i = 0; i < 2; i++)
                {
                    auto &v = views[i];
                    auto &p = proj[i];
                    p.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
                    p.pose = v.pose;
                    p.fov = v.fov;
                    p.subImage.swapchain = swap[i];
                    p.subImage.imageRect.extent = {int(sizes[i].recommendedImageRectWidth),
                                                   int(sizes[i].recommendedImageRectHeight)};
                    Frame f = eyeFrame(base, v, center);
                    if(eyeOverlay)eyeOverlay(g,f);
                    if(g.binoculars){
                        auto &r=f.frustum;
                        r={r.x/3,r.y/3,r.z/3,r.w/3};
                    }
                    f.patch.w = format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
                    uint32_t k;
                    CHECK(xrAcquireSwapchainImage(swap[i], nullptr, &k));
                    XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
                    wait.timeout = XR_INFINITE_DURATION;
                    CHECK(xrWaitSwapchainImage(swap[i], &wait));
                    ms += g.render(images[i][k].texture, f, i == 1, i == 0 ? mirror : nullptr);
                    CHECK(xrReleaseSwapchainImage(swap[i], nullptr));
                }
                layer.viewCount = 2;
                layer.views = proj;
                end.layerCount = 1;
                end.layers = &header;
            }
        }
        CHECK(xrEndFrame(session, &end));
        // Count gaps in predicted application display slots, not compositor drops.
        if (end.layerCount)
        {
            if (lastSubmission && state.predictedDisplayPeriod > 0)
            {
                auto slots = (state.predictedDisplayTime - lastSubmission + state.predictedDisplayPeriod / 2)
                             / state.predictedDisplayPeriod;
                if (slots > 1) missed += slots - 1;
            }
            lastSubmission = state.predictedDisplayTime;
        }
        else lastSubmission = 0;
        submitted += end.layerCount;
        period = state.predictedDisplayPeriod * 1e-6;
        return true;
    }
    ~XR()
    {
        for (auto s : swap)
            if (s)
                xrDestroySwapchain(s);
        if(controls.aimSpace)xrDestroySpace(controls.aimSpace);
        if (headSpace)
            xrDestroySpace(headSpace);
        if (space)
            xrDestroySpace(space);
        if (session)
            xrDestroySession(session);
        if (controls.set)
            xrDestroyActionSet(controls.set);
        if (instance)
            xrDestroyInstance(instance);
    }
};
