/*
Copyright (C) 2026 Ironwail VR Contributors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
*/

#include "quakedef.h"
#include "vr.h"
#include "client.h"

#ifdef USE_VR

static float GetAxis (float raw_val, float deadzone)
{
    float abs_val = fabsf(raw_val);
    if (abs_val < deadzone)
        return 0.0f;

    float sign = raw_val < 0.0f ? -1.0f : 1.0f;
    float scaled = (abs_val - deadzone) / (1.0f - deadzone);
    return sign * (scaled * scaled); // Exponential response curve
}

qboolean VR_InitActions (void)
{
    if (!vr_state.instance || !vr_state.session)
        return false;

    XrActionSetCreateInfo actionSetInfo = {
        .type = XR_TYPE_ACTION_SET_CREATE_INFO,
        .next = NULL,
        .actionSetName = "gameplay",
        .localizedActionSetName = "Gameplay",
        .priority = 0
    };
    if (XR_FAILED(xrCreateActionSet(vr_state.instance, &actionSetInfo, &vr_state.action_set)))
        return false;

    // Create Actions
    XrActionCreateInfo actionInfo = {
        .type = XR_TYPE_ACTION_CREATE_INFO,
        .next = NULL,
        .actionType = XR_ACTION_TYPE_POSE_INPUT,
        .actionName = "aim_pose",
        .localizedActionName = "Aim Pose",
        .countSubactionPaths = 0,
        .subactionPaths = NULL
    };
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.aim_pose_action);

    strcpy(actionInfo.actionName, "grip_pose");
    strcpy(actionInfo.localizedActionName, "Grip Pose");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.grip_pose_action);

    actionInfo.actionType = XR_ACTION_TYPE_FLOAT_INPUT;
    strcpy(actionInfo.actionName, "trigger");
    strcpy(actionInfo.localizedActionName, "Trigger");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.trigger_action);

    actionInfo.actionType = XR_ACTION_TYPE_BOOLEAN_INPUT;
    strcpy(actionInfo.actionName, "trigger_click");
    strcpy(actionInfo.localizedActionName, "Trigger Click");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.trigger_click_action);

    strcpy(actionInfo.actionName, "grip");
    strcpy(actionInfo.localizedActionName, "Grip Button");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.grip_action);

    actionInfo.actionType = XR_ACTION_TYPE_VECTOR2F_INPUT;
    strcpy(actionInfo.actionName, "thumbstick");
    strcpy(actionInfo.localizedActionName, "Thumbstick");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.thumbstick_action);

    actionInfo.actionType = XR_ACTION_TYPE_BOOLEAN_INPUT;
    strcpy(actionInfo.actionName, "thumbstick_click");
    strcpy(actionInfo.localizedActionName, "Thumbstick Click");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.thumbstick_click_action);

    strcpy(actionInfo.actionName, "button_a");
    strcpy(actionInfo.localizedActionName, "Button A");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.button_a_action);

    strcpy(actionInfo.actionName, "button_b");
    strcpy(actionInfo.localizedActionName, "Button B");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.button_b_action);

    actionInfo.actionType = XR_ACTION_TYPE_VIBRATION_OUTPUT;
    strcpy(actionInfo.actionName, "haptic");
    strcpy(actionInfo.localizedActionName, "Haptic Vibration");
    xrCreateAction(vr_state.action_set, &actionInfo, &vr_state.haptic_action);

    // Create Action Spaces for Controllers
    XrActionSpaceCreateInfo spaceInfo = {
        .type = XR_TYPE_ACTION_SPACE_CREATE_INFO,
        .next = NULL,
        .action = vr_state.aim_pose_action,
        .subactionPath = XR_NULL_PATH,
        .poseInActionSpace = {
            .orientation = { 0.0f, 0.0f, 0.0f, 1.0f },
            .position = { 0.0f, 0.0f, 0.0f }
        }
    };
    xrCreateActionSpace(vr_state.session, &spaceInfo, &vr_state.controllers[0].space);
    xrCreateActionSpace(vr_state.session, &spaceInfo, &vr_state.controllers[1].space);

    // Attach Action Set
    XrSessionActionSetsAttachInfo attachInfo = {
        .type = XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO,
        .next = NULL,
        .countActionSets = 1,
        .actionSets = &vr_state.action_set
    };
    xrAttachSessionActionSets(vr_state.session, &attachInfo);

    return true;
}

void VR_UpdateInput (void)
{
    if (!vr_state.initialized || !vr_state.session_active)
        return;

    XrActiveActionSet activeActionSet = {
        .actionSet = vr_state.action_set,
        .subactionPath = XR_NULL_PATH
    };
    XrActionsSyncInfo syncInfo = {
        .type = XR_TYPE_ACTIONS_SYNC_INFO,
        .next = NULL,
        .countActiveActionSets = 1,
        .activeActionSets = &activeActionSet
    };
    xrSyncActions(vr_state.session, &syncInfo);

    // Update Controller Poses
    for (int i = 0; i < 2; i++) {
        vr_controller_t *cont = &vr_state.controllers[i];
        if (cont->space == XR_NULL_HANDLE)
            continue;

        XrSpaceLocation spaceLocation = {
            .type = XR_TYPE_SPACE_LOCATION,
            .next = NULL
        };
        if (XR_SUCCEEDED(xrLocateSpace(cont->space, vr_state.stage_space, vr_state.frame_state.predictedDisplayTime, &spaceLocation))) {
            if ((spaceLocation.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT) &&
                (spaceLocation.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)) {
                cont->active = true;
                cont->pose = spaceLocation.pose;

                QuatToYawPitchRoll(cont->pose.orientation, cont->orientation);

                // Convert tracking space meters to Quake world units
                cont->position[0] = -cont->pose.position.z * METERS_TO_UNITS;
                cont->position[1] = -cont->pose.position.x * METERS_TO_UNITS;
                cont->position[2] =  cont->pose.position.y * METERS_TO_UNITS;
            } else {
                cont->active = false;
            }
        }
    }

    // Set Hand Positions in World
    for (int i = 0; i < 2; i++) {
        VR_SetHandPos(i);
    }
}

void VR_SetHandPos (int index)
{
    if (!vr_state.controllers[index].active)
        return;

    entity_t *player = &cl_entities[cl.viewentity];

    // Transform tracking relative controller position to Quake player world space
    vec3_t headLocalPreRot, headLocal;
    vec3_t headOrigin = {
        -vr_state.eyes[0].pose.position.z * METERS_TO_UNITS,
        -vr_state.eyes[0].pose.position.x * METERS_TO_UNITS,
         vr_state.eyes[0].pose.position.y * METERS_TO_UNITS
    };

    VectorSubtract(vr_state.controllers[index].position, headOrigin, headLocalPreRot);
    Vec3RotateZ(headLocalPreRot, vr_state.vrYaw * (M_PI / 180.0f), headLocal);

    cl.handpos[index][0] = -headLocal[0] + player->origin[0];
    cl.handpos[index][1] = -headLocal[1] + player->origin[1];
    cl.handpos[index][2] =  headLocal[2] + player->origin[2] + vr_floor_offset.value;

    VectorCopy(vr_state.controllers[index].orientation, cl.handrot[index]);
}

void VR_PushYaw (void)
{
    vr_state.readbackYaw = true;
}

void VR_Move (usercmd_t *cmd)
{
    if (!vr_state.initialized || !vr_enabled.value)
        return;

    static qboolean snap_released = true;
    float deadzone = vr_joystick_axis_deadzone.value;

    // Read movement stick (left controller by default)
    XrActionStateVector2f stickState = { .type = XR_TYPE_ACTION_STATE_VECTOR2F };
    XrActionStateGetInfo getInfo = {
        .type = XR_TYPE_ACTION_STATE_GET_INFO,
        .action = vr_state.thumbstick_action,
        .subactionPath = XR_NULL_PATH
    };
    xrGetActionStateVector2f(vr_state.session, &getInfo, &stickState);

    float move_x = GetAxis(stickState.currentState.x, deadzone);
    float move_y = GetAxis(stickState.currentState.y, deadzone);

    // Turning (Right stick)
    float turn_x = GetAxis(stickState.currentState.x, deadzone); // simplified fallback

    if (vr_snap_turn.value > 0.0f) {
        if (fabsf(turn_x) > 0.5f) {
            if (snap_released) {
                vr_state.vrYaw += (turn_x > 0.0f ? -vr_snap_turn.value : vr_snap_turn.value);
                snap_released = false;
            }
        } else {
            snap_released = true;
        }
    } else {
        vr_state.vrYaw -= (turn_x * host_frametime * 100.0f * vr_joystick_yaw_multi.value) * vr_turn_speed.value;
    }

    // Determine locomotion forward direction
    vec3_t lfwd, lright, lup;
    vec3_t move_angles;
    VectorCopy(cl.viewangles, move_angles);

    if (vr_movement_mode.value == VR_MOVEMENT_MODE_FOLLOW_HAND && vr_state.controllers[0].active) {
        VectorCopy(vr_state.controllers[0].orientation, move_angles);
    } else if (vr_movement_mode.value == VR_MOVEMENT_MODE_RAW_INPUT) {
        move_angles[PITCH] = 0.0f;
        move_angles[ROLL] = 0.0f;
    }

    AngleVectors(move_angles, lfwd, lright, lup);

    // Gimbal Lock & Pitch speed compensation
    if (fabsf(lfwd[2]) > 0.8f) {
        if (lfwd[2] < -0.8f) { lfwd[0] *= -1.0f; lfwd[1] *= -1.0f; lfwd[2] *= -1.0f; }
        else                 { lup[0]  *= -1.0f; lup[1]  *= -1.0f; lup[2]  *= -1.0f; }
        vec3_t temp;
        VectorCopy(lup, temp);
        VectorCopy(lfwd, lup);
        VectorCopy(temp, lfwd);
    }

    float fac = (lup[2] != 0.0f) ? (1.0f / lup[2]) : 1.0f;
    lfwd[0] *= fac;   lfwd[1] *= fac;
    lright[0] *= fac; lright[1] *= fac;

    cmd->forwardmove += (move_y * cl_forwardspeed.value);
    cmd->sidemove += (move_x * cl_sidespeed.value);
}

void VR_ApplyHaptic (int hand, float duration, float frequency, float amplitude)
{
    if (!vr_state.initialized || !vr_state.session_active)
        return;

    XrHapticVibration vibration = {
        .type = XR_TYPE_HAPTIC_VIBRATION,
        .next = NULL,
        .duration = (XrDuration)(duration * 1e9f),
        .frequency = frequency,
        .amplitude = amplitude
    };

    XrHapticActionInfo hapticActionInfo = {
        .type = XR_TYPE_HAPTIC_ACTION_INFO,
        .next = NULL,
        .action = vr_state.haptic_action,
        .subactionPath = XR_NULL_PATH
    };

    xrApplyHapticFeedback(vr_state.session, &hapticActionInfo, (const XrHapticBaseHeader*)&vibration);
}

void VR_ShowCrosshair (void)
{
    if (!vr_state.initialized || !vr_enabled.value || vr_crosshair.value == VR_CROSSHAIR_NONE)
        return;

    int gun_hand = (vr_lefthanded.value != 0) ? 0 : 1;
    if (!vr_state.controllers[gun_hand].active)
        return;

    vec3_t start, forward, right, up, end;
    AngleVectors(cl.handrot[gun_hand], forward, right, up);

    VectorCopy(cl.handpos[gun_hand], start);
    VectorMA(start, 4096.0f, forward, end);

    trace_t trace = SV_Move(start, vec3_origin, vec3_origin, end, 0, NULL);

    // Draw laser pointer beam or reticle point in world
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glColor4f(1.0f, 0.0f, 0.0f, 0.75f);
    glVertex3fv(start);
    glVertex3fv(trace.endpos);
    glEnd();
}

#endif
