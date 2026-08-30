/*
Copyright (C) 2026 Ironwail VR Contributors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
*/

#ifndef __VR_H__
#define __VR_H__

#include "quakedef.h"

#ifdef USE_VR

#define XR_EXTENSION_PROTOTYPES 1
#define XR_USE_GRAPHICS_API_OPENGL 1

#if defined(_WIN32)
#define XR_USE_PLATFORM_WIN32 1
#include <windows.h>
#elif defined(__linux__)
#define XR_USE_PLATFORM_XLIB 1
#include <X11/Xlib.h>
#include <GL/glx.h>
#endif

#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#define METERS_TO_UNITS (vr_world_scale.value / (1.5f * 0.0254f))

typedef enum {
    VR_AIMMODE_HEAD_MYAW = 0,
    VR_AIMMODE_HEAD_MYAW_MPITCH,
    VR_AIMMODE_MOUSE_MYAW,
    VR_AIMMODE_MOUSE_MYAW_MPITCH,
    VR_AIMMODE_BLENDED,
    VR_AIMMODE_BLENDED_NOPITCH,
    VR_AIMMODE_CONTROLLER
} vr_aimmode_t;

typedef enum {
    VR_MOVEMENT_MODE_FOLLOW_HEAD = 0,
    VR_MOVEMENT_MODE_FOLLOW_HAND,
    VR_MOVEMENT_MODE_RAW_INPUT
} vr_movement_mode_t;

typedef enum {
    VR_CROSSHAIR_NONE = 0,
    VR_CROSSHAIR_POINT,
    VR_CROSSHAIR_LINE
} vr_crosshair_mode_t;

typedef struct {
    GLuint fbo;
    GLuint color_tex;
    GLuint depth_tex;
    uint32_t width;
    uint32_t height;
} vr_swapchain_image_fbo_t;

typedef struct {
    XrSwapchain swapchain;
    uint32_t image_count;
    XrSwapchainImageOpenGLKHR *images;
    vr_swapchain_image_fbo_t *fbos;
} vr_swapchain_t;

typedef struct {
    XrPosef pose;
    XrFovf fov;
    vr_swapchain_t color_swapchain;
    vr_swapchain_t depth_swapchain;
    uint32_t width;
    uint32_t height;
    float fov_x;
    float fov_y;
} vr_eye_t;

typedef struct {
    XrSpace space;
    XrPosef pose;
    vec3_t position;       // Quake world units
    vec3_t orientation;    // Euler angles (pitch, yaw, roll)
    qboolean active;
} vr_controller_t;

typedef struct {
    qboolean initialized;
    qboolean session_active;
    XrInstance instance;
    XrSession session;
    XrSystemId system_id;
    XrSpace stage_space;
    XrSpace view_space;
    XrFrameState frame_state;
    qboolean frame_begun;

    vr_eye_t eyes[2];
    int current_eye;

    // Controllers: 0 = Offhand/Left, 1 = Dominant/Right
    vr_controller_t controllers[2];

    // Actions
    XrActionSet action_set;
    XrAction aim_pose_action;
    XrAction grip_pose_action;
    XrAction trigger_action;
    XrAction trigger_click_action;
    XrAction grip_action;
    XrAction thumbstick_action;
    XrAction thumbstick_click_action;
    XrAction button_a_action;
    XrAction button_b_action;
    XrAction haptic_action;

    // Tracking & Locomotion state
    float vrYaw;
    qboolean readbackYaw;
    vec3_t vr_viewOffset;
    vec3_t headOrigin;
    vec3_t lastHeadOrigin;
    vec3_t vr_room_scale_move;
    vec3_t lastHudPosition;
    vec3_t lastMenuPosition;
    vec3_t lastAimAngles;

    // UI Rendering
    GLuint ui_fbo;
    GLuint ui_tex;
    GLuint ui_depth;
    int ui_width;
    int ui_height;
    vec3_t ui_laser_origin;
    vec3_t ui_laser_dir;
    qboolean ui_laser_active;
    float ui_cursor_x;
    float ui_cursor_y;
} vr_state_t;

extern vr_state_t vr_state;

// CVars
extern cvar_t vr_enabled;
extern cvar_t vr_world_scale;
extern cvar_t vr_aimmode;
extern cvar_t vr_movement_mode;
extern cvar_t vr_snap_turn;
extern cvar_t vr_turn_speed;
extern cvar_t vr_gunangle;
extern cvar_t vr_gunmodelpitch;
extern cvar_t vr_gunmodely;
extern cvar_t vr_gunmodelscale;
extern cvar_t vr_lefthanded;
extern cvar_t vr_crosshair;
extern cvar_t vr_hud_scale;
extern cvar_t vr_menu_scale;
extern cvar_t vr_floor_offset;
extern cvar_t vr_viewkick;
extern cvar_t vr_joystick_yaw_multi;
extern cvar_t vr_joystick_axis_deadzone;

// Weapon offset database structure
typedef struct {
    cvar_t x;
    cvar_t y;
    cvar_t z;
    cvar_t scale;
    cvar_t id;
} vr_weapon_offset_t;

#define MAX_VR_WEAPON_OFFSETS 64
extern vr_weapon_offset_t vr_weapon_offsets[MAX_VR_WEAPON_OFFSETS];
extern int num_vr_weapon_offsets;

// Core VR functions
qboolean VR_Init (void);
qboolean VR_InitActions (void);
void VR_Shutdown (void);
qboolean VR_BeginFrame (void);
void VR_EndFrame (void);
void VR_UpdateInput (void);
void VR_PushYaw (void);
void VR_SetHandPos (int index);
void VR_Move (usercmd_t *cmd);
void VR_ApplyHaptic (int hand, float duration, float frequency, float amplitude);
void VR_ShowCrosshair (void);

// Math Helpers
void QuatToYawPitchRoll (XrQuaternionf q, vec3_t out);
void Vec3RotateZ (const vec3_t in, float angle_rad, vec3_t out);
void R_ConcatRotations (float in1[3][3], float in2[3][3], float out[3][3]);
void RotMatFromAngleVector (vec3_t angles, vec3_t mat[3]);
void AngleVectorFromRotMat (vec3_t mat[3], vec3_t angles);

// Weapon Offsets
void VR_InitWeaponCVars (void);
void Mod_Weapon (const char *name, void *hdr);

// UI & Render Functions
void VR_InitUIBuffer (void);
void VR_Begin2D (void);
void VR_End2D (void);
void VR_Draw3DUIScreen (void);
void VR_Draw3DHUD (void);
void VR_ProcessUIPointer (void);

// Stereo Render Functions
void GL_FrustumMatrix_VR (float matrix[16], float leftTan, float rightTan, float upTan, float downTan, float n, float f);

#endif // USE_VR

#endif // __VR_H__
