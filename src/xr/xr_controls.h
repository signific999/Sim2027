#pragma once
#include "src/rendering/d3d12/gpu.h"
#include "src/input/controls.h"
struct XRControls
{
    XrActionSet set{};
    XrAction panelAim{},panelPulse{};
    XrSpace aimSpace{};
    XrPosef rayPose{};
    bool rayValid=false;
    void locatePanelRay(XrSession session,XrSpace space,XrTime time){
        rayValid=false;
        if(!aimSpace)return;
        XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};get.action=panelAim;
        XrActionStatePose pose{XR_TYPE_ACTION_STATE_POSE};
        if(XR_FAILED(xrGetActionStatePose(session,&get,&pose))||!pose.isActive)return;
        XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
        constexpr auto flags=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
        if(XR_SUCCEEDED(xrLocateSpace(aimSpace,space,time,&loc)) && (loc.locationFlags&flags)==flags){
            rayPose=loc.pose;rayValid=true;
        }
    }
    void pulse(XrSession session){
        if(!panelPulse)return;
        XrHapticActionInfo info{XR_TYPE_HAPTIC_ACTION_INFO};info.action=panelPulse;
        XrHapticVibration v{XR_TYPE_HAPTIC_VIBRATION};
        v.amplitude=.26f;v.frequency=XR_FREQUENCY_UNSPECIFIED;v.duration=23000000;
        xrApplyHapticFeedback(session,&info,reinterpret_cast<const XrHapticBaseHeader*>(&v));
    }
    array<XrAction, size(input::xrNames)> actions{};
    void bind(XrInstance instance, XrSession session)
    {
        XrActionSetCreateInfo info{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy_s(info.actionSetName, "navigation");
        strcpy_s(info.localizedActionSetName, "Navigation");
        CHECK(xrCreateActionSet(instance, &info, &set));
        for (int i = 0; i < int(actions.size()); i++)
        {
            XrActionCreateInfo a{XR_TYPE_ACTION_CREATE_INFO};
            sprintf_s(a.actionName, "control_%d", i);
            strcpy_s(a.localizedActionName, input::xrNames[i]);
            a.actionType = i < 8 ? XR_ACTION_TYPE_FLOAT_INPUT : XR_ACTION_TYPE_BOOLEAN_INPUT;
            CHECK(xrCreateAction(set, &a, &actions[i]));
        }
        XrActionCreateInfo panel{XR_TYPE_ACTION_CREATE_INFO};
        strcpy_s(panel.actionName,"panel_aim");strcpy_s(panel.localizedActionName,"Cockpit pointer");
        panel.actionType=XR_ACTION_TYPE_POSE_INPUT;
        if(XR_FAILED(xrCreateAction(set,&panel,&panelAim)))panelAim={};
        strcpy_s(panel.actionName,"panel_pulse");strcpy_s(panel.localizedActionName,"Cockpit feedback");
        panel.actionType=XR_ACTION_TYPE_VIBRATION_OUTPUT;
        if(XR_FAILED(xrCreateAction(set,&panel,&panelPulse)))panelPulse={};
        auto path = [&](const string &s) {
            XrPath p;
            CHECK(xrStringToPath(instance, s.c_str(), &p));
            return p;
        };
        auto suggest = [&](const char *profile, bool simple, bool touch) {
            vector<XrActionSuggestedBinding> pairs;
            auto add = [&](int index, int hand, const char *control) {
                string prefix = hand ? "/user/hand/right/input/" : "/user/hand/left/input/";
                pairs.push_back({actions[index], path(prefix + control)});
            };
            for (int hand = 0; hand < 2; ++hand)
            {
                if (simple)
                {
                    add(hand ? 10 : 8, hand, "select/click");
                    continue;
                }
                add(hand * 2, hand, "thumbstick/x");
                add(hand * 2 + 1, hand, "thumbstick/y");
                add(4 + hand, hand, "trigger/value");
                add(6 + hand, hand, touch ? "squeeze/value" : "squeeze/click");
                add(12 + hand, hand, "thumbstick/click");
                if (touch)
                {
                    add(8 + hand * 2, hand, hand ? "a/click" : "x/click");
                    add(9 + hand * 2, hand, hand ? "b/click" : "y/click");
                }
            }
            auto standardCount=uint32_t(pairs.size());
            if(panelAim)pairs.push_back({panelAim,path("/user/hand/right/input/aim/pose")});
            if(panelPulse)pairs.push_back({panelPulse,path("/user/hand/right/output/haptic")});
            XrInteractionProfileSuggestedBinding b{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            b.interactionProfile = path(profile);
            b.countSuggestedBindings = uint32_t(pairs.size());
            b.suggestedBindings = pairs.data();
            auto status = xrSuggestInteractionProfileBindings(instance, &b);
            if(XR_FAILED(status)){
                b.countSuggestedBindings=standardCount;
                status=xrSuggestInteractionProfileBindings(instance,&b);
            }
            if (XR_FAILED(status))
                cerr << "Controller profile unavailable " << profile << " (" << status << ")\n";
        };
        suggest("/interaction_profiles/oculus/touch_controller", false, true);
        suggest("/interaction_profiles/microsoft/motion_controller", false, false);
        suggest("/interaction_profiles/khr/simple_controller", true, false);
        XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        attach.countActionSets = 1;
        attach.actionSets = &set;
        CHECK(xrAttachSessionActionSets(session, &attach));
        if(panelAim){
            XrActionSpaceCreateInfo spec{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            spec.action=panelAim;spec.poseInActionSpace.orientation.w=1;
            if(XR_FAILED(xrCreateActionSpace(session,&spec,&aimSpace)))aimSpace={};
        }
    }
    void sync(XrSession session)
    {
        input::xrValues.fill(0);
        XrActiveActionSet active{set, XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.countActiveActionSets = 1;
        sync.activeActionSets = &active;
        if (xrSyncActions(session, &sync) != XR_SUCCESS)
            return;
        for (int i = 0; i < int(actions.size()); i++)
        {
            XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
            get.action = actions[i];
            if (i < 8)
            {
                XrActionStateFloat state{XR_TYPE_ACTION_STATE_FLOAT};
                CHECK(xrGetActionStateFloat(session, &get, &state));
                if (state.isActive)
                    input::xrValues[i] = state.currentState;
            }
            else
            {
                XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
                CHECK(xrGetActionStateBoolean(session, &get, &state));
                if (state.isActive)
                    input::xrValues[i] = float(state.currentState);
            }
        }
    }
};
