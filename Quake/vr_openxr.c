/*
Copyright (C) 2026 Ironwail VR Contributors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
*/

#include "quakedef.h"
#include "vr.h"

#if defined(SDL_FRAMEWORK) || defined(NO_SDL_CONFIG)
#include <SDL2/SDL.h>
#include <SDL2/SDL_syswm.h>
#else
#include "SDL.h"
#include "SDL_syswm.h"
#endif

#ifdef USE_VR

vr_state_t vr_state;

cvar_t vr_enabled = {"vr_enabled", "1", CVAR_ARCHIVE};
cvar_t vr_world_scale = {"vr_world_scale", "1.0", CVAR_ARCHIVE};
cvar_t vr_aimmode = {"vr_aimmode", "6", CVAR_ARCHIVE}; // Default to 6DoF controller aim (Mode 7 in legacy index, 6 zero-based)
cvar_t vr_movement_mode = {"vr_movement_mode", "0", CVAR_ARCHIVE}; // Follow Head
cvar_t vr_snap_turn = {"vr_snap_turn", "45", CVAR_ARCHIVE};
cvar_t vr_turn_speed = {"vr_turn_speed", "1.5", CVAR_ARCHIVE};
cvar_t vr_gunangle = {"vr_gunangle", "32", CVAR_ARCHIVE};
cvar_t vr_gunmodelpitch = {"vr_gunmodelpitch", "0", CVAR_ARCHIVE};
cvar_t vr_gunmodely = {"vr_gunmodely", "0", CVAR_ARCHIVE};
cvar_t vr_gunmodelscale = {"vr_gunmodelscale", "1.0", CVAR_ARCHIVE};
cvar_t vr_lefthanded = {"vr_lefthanded", "0", CVAR_ARCHIVE};
cvar_t vr_crosshair = {"vr_crosshair", "2", CVAR_ARCHIVE}; // Line
cvar_t vr_hud_scale = {"vr_hud_scale", "1.0", CVAR_ARCHIVE};
cvar_t vr_menu_scale = {"vr_menu_scale", "1.0", CVAR_ARCHIVE};
cvar_t vr_floor_offset = {"vr_floor_offset", "0", CVAR_ARCHIVE};
cvar_t vr_viewkick = {"vr_viewkick", "0", CVAR_ARCHIVE};
cvar_t vr_joystick_yaw_multi = {"vr_joystick_yaw_multi", "1.0", CVAR_ARCHIVE};
cvar_t vr_joystick_axis_deadzone = {"vr_joystick_axis_deadzone", "0.15", CVAR_ARCHIVE};

#define XR_CHECK(res, action_str) \
    do { \
        XrResult _res = (res); \
        if (XR_FAILED(_res)) { \
            Con_Printf("OpenXR Error during %s: %d\n", action_str, _res); \
            return false; \
        } \
    } while (0)

static PFN_xrGetOpenGLGraphicsRequirementsKHR pfnGetOpenGLGraphicsRequirementsKHR = NULL;

static qboolean VR_InitInstanceAndSession (void)
{
    uint32_t extensionCount = 0;
    xrEnumerateInstanceExtensionProperties(NULL, 0, &extensionCount, NULL);
    XrExtensionProperties *extensions = malloc(extensionCount * sizeof(XrExtensionProperties));
    for (uint32_t i = 0; i < extensionCount; i++) {
        extensions[i].type = XR_TYPE_EXTENSION_PROPERTIES;
        extensions[i].next = NULL;
    }
    xrEnumerateInstanceExtensionProperties(NULL, extensionCount, &extensionCount, extensions);

    qboolean openglExtensionFound = false;
    for (uint32_t i = 0; i < extensionCount; i++) {
        if (strcmp(extensions[i].extensionName, XR_KHR_OPENGL_ENABLE_EXTENSION_NAME) == 0) {
            openglExtensionFound = true;
            break;
        }
    }
    free(extensions);

    if (!openglExtensionFound) {
        Con_Printf("OpenXR: Required extension %s not supported by runtime.\n", XR_KHR_OPENGL_ENABLE_EXTENSION_NAME);
        return false;
    }

    const char *enabledExtensions[] = { XR_KHR_OPENGL_ENABLE_EXTENSION_NAME };
    XrInstanceCreateInfo instanceCreateInfo = {
        .type = XR_TYPE_INSTANCE_CREATE_INFO,
        .next = NULL,
        .createFlags = 0,
        .applicationInfo = {
            .applicationName = "Ironwail VR",
            .applicationVersion = 1,
            .engineName = "Ironwail",
            .engineVersion = 1,
            .apiVersion = XR_CURRENT_API_VERSION
        },
        .enabledApiLayerCount = 0,
        .enabledApiLayerNames = NULL,
        .enabledExtensionCount = 1,
        .enabledExtensionNames = enabledExtensions
    };

    XR_CHECK(xrCreateInstance(&instanceCreateInfo, &vr_state.instance), "xrCreateInstance");

    XrSystemGetInfo systemInfo = {
        .type = XR_TYPE_SYSTEM_GET_INFO,
        .next = NULL,
        .formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY
    };
    XR_CHECK(xrGetSystem(vr_state.instance, &systemInfo, &vr_state.system_id), "xrGetSystem");

    XR_CHECK(xrGetInstanceProcAddr(vr_state.instance, "xrGetOpenGLGraphicsRequirementsKHR", (PFN_xrVoidFunction*)&pfnGetOpenGLGraphicsRequirementsKHR), "xrGetInstanceProcAddr");

    XrGraphicsRequirementsOpenGLKHR graphicsRequirements = {
        .type = XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_KHR,
        .next = NULL
    };
    if (pfnGetOpenGLGraphicsRequirementsKHR) {
        pfnGetOpenGLGraphicsRequirementsKHR(vr_state.instance, vr_state.system_id, &graphicsRequirements);
    }

    // Get Native Window Handles from SDL
    SDL_SysWMinfo wmInfo;
    SDL_VERSION(&wmInfo.version);
    void *window_handle = VID_GetWindow();
    if (window_handle && SDL_GetWindowWMInfo((SDL_Window*)window_handle, &wmInfo)) {
        // Platform graphics binding setup
#if defined(_WIN32)
        XrGraphicsBindingOpenGLWin32KHR graphicsBinding = {
            .type = XR_TYPE_GRAPHICS_BINDING_OPENGL_WIN32_KHR,
            .next = NULL,
            .hDC = wmInfo.info.win.hdc,
            .hGLRC = wglGetCurrentContext()
        };
#elif defined(__linux__)
        XrGraphicsBindingOpenGLXlibKHR graphicsBinding = {
            .type = XR_TYPE_GRAPHICS_BINDING_OPENGL_XLIB_KHR,
            .next = NULL,
            .xDisplay = wmInfo.info.x11.display,
            .visualid = 0,
            .glxFBConfig = 0,
            .glxDrawable = wmInfo.info.x11.window,
            .glxContext = glXGetCurrentContext()
        };
#endif

        XrSessionCreateInfo sessionCreateInfo = {
            .type = XR_TYPE_SESSION_CREATE_INFO,
            .next = &graphicsBinding,
            .createFlags = 0,
            .systemId = vr_state.system_id
        };

        XR_CHECK(xrCreateSession(vr_state.instance, &sessionCreateInfo, &vr_state.session), "xrCreateSession");
    } else {
        Con_Printf("OpenXR: Failed to get SDL window handle for graphics binding.\n");
        return false;
    }

    // Reference Spaces
    XrReferenceSpaceCreateInfo spaceCreateInfo = {
        .type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO,
        .next = NULL,
        .referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE,
        .poseInReferenceSpace = {
            .orientation = { 0.0f, 0.0f, 0.0f, 1.0f },
            .position = { 0.0f, 0.0f, 0.0f }
        }
    };
    if (XR_FAILED(xrCreateReferenceSpace(vr_state.session, &spaceCreateInfo, &vr_state.stage_space))) {
        spaceCreateInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        XR_CHECK(xrCreateReferenceSpace(vr_state.session, &spaceCreateInfo, &vr_state.stage_space), "xrCreateReferenceSpace(LOCAL)");
    }

    spaceCreateInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
    XR_CHECK(xrCreateReferenceSpace(vr_state.session, &spaceCreateInfo, &vr_state.view_space), "xrCreateReferenceSpace(VIEW)");

    return true;
}

static qboolean VR_CreateSwapchains (void)
{
    uint32_t viewCount = 0;
    XR_CHECK(xrEnumerateViewConfigurationViews(vr_state.instance, vr_state.system_id, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 0, &viewCount, NULL), "xrEnumerateViewConfigurationViews count");

    if (viewCount != 2) {
        Con_Printf("OpenXR: Stereo view count is %d (expected 2).\n", viewCount);
        return false;
    }

    XrViewConfigurationView configViews[2];
    for (int i = 0; i < 2; i++) {
        configViews[i].type = XR_TYPE_VIEW_CONFIGURATION_VIEW;
        configViews[i].next = NULL;
    }
    XR_CHECK(xrEnumerateViewConfigurationViews(vr_state.instance, vr_state.system_id, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &viewCount, configViews), "xrEnumerateViewConfigurationViews");

    for (int i = 0; i < 2; i++) {
        vr_eye_t *eye = &vr_state.eyes[i];
        eye->width = configViews[i].recommendedImageRectWidth;
        eye->height = configViews[i].recommendedImageRectHeight;

        // Color swapchain
        XrSwapchainCreateInfo swapchainCreateInfo = {
            .type = XR_TYPE_SWAPCHAIN_CREATE_INFO,
            .next = NULL,
            .createFlags = 0,
            .usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT,
            .format = GL_RGBA8,
            .sampleCount = 1,
            .width = eye->width,
            .height = eye->height,
            .faceCount = 1,
            .arraySize = 1,
            .mipCount = 1
        };
        XR_CHECK(xrCreateSwapchain(vr_state.session, &swapchainCreateInfo, &eye->color_swapchain.swapchain), "xrCreateSwapchain color");

        XR_CHECK(xrEnumerateSwapchainImages(eye->color_swapchain.swapchain, 0, &eye->color_swapchain.image_count, NULL), "xrEnumerateSwapchainImages color count");
        eye->color_swapchain.images = malloc(eye->color_swapchain.image_count * sizeof(XrSwapchainImageOpenGLKHR));
        eye->color_swapchain.fbos = malloc(eye->color_swapchain.image_count * sizeof(vr_swapchain_image_fbo_t));

        for (uint32_t img = 0; img < eye->color_swapchain.image_count; img++) {
            eye->color_swapchain.images[img].type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR;
            eye->color_swapchain.images[img].next = NULL;
        }
        XR_CHECK(xrEnumerateSwapchainImages(eye->color_swapchain.swapchain, eye->color_swapchain.image_count, &eye->color_swapchain.image_count, (XrSwapchainImageBaseHeader*)eye->color_swapchain.images), "xrEnumerateSwapchainImages color");

        // Depth swapchain
        swapchainCreateInfo.usageFlags = XR_SWAPCHAIN_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        swapchainCreateInfo.format = GL_DEPTH24_STENCIL8;
        XR_CHECK(xrCreateSwapchain(vr_state.session, &swapchainCreateInfo, &eye->depth_swapchain.swapchain), "xrCreateSwapchain depth");

        XR_CHECK(xrEnumerateSwapchainImages(eye->depth_swapchain.swapchain, 0, &eye->depth_swapchain.image_count, NULL), "xrEnumerateSwapchainImages depth count");
        eye->depth_swapchain.images = malloc(eye->depth_swapchain.image_count * sizeof(XrSwapchainImageOpenGLKHR));
        for (uint32_t img = 0; img < eye->depth_swapchain.image_count; img++) {
            eye->depth_swapchain.images[img].type = XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_KHR;
            eye->depth_swapchain.images[img].next = NULL;
        }
        XR_CHECK(xrEnumerateSwapchainImages(eye->depth_swapchain.swapchain, eye->depth_swapchain.image_count, &eye->depth_swapchain.image_count, (XrSwapchainImageBaseHeader*)eye->depth_swapchain.images), "xrEnumerateSwapchainImages depth");

        // Create FBOs per swapchain image
        for (uint32_t img = 0; img < eye->color_swapchain.image_count; img++) {
            vr_swapchain_image_fbo_t *fbo = &eye->color_swapchain.fbos[img];
            fbo->width = eye->width;
            fbo->height = eye->height;
            fbo->color_tex = eye->color_swapchain.images[img].image;
            fbo->depth_tex = eye->depth_swapchain.images[img].image;

            GL_GenFramebuffersFunc(1, &fbo->fbo);
            GL_BindFramebufferFunc(GL_FRAMEBUFFER, fbo->fbo);
            GL_FramebufferTexture2DFunc(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbo->color_tex, 0);
            GL_FramebufferTexture2DFunc(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, fbo->depth_tex, 0);

            if (GL_CheckFramebufferStatusFunc(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                Con_Printf("OpenXR: FBO %d incomplete!\n", img);
            }
        }
        GL_BindFramebufferFunc(GL_FRAMEBUFFER, 0);
    }

    return true;
}

static qboolean cvars_registered = false;

qboolean VR_Init (void)
{
    if (!cvars_registered)
    {
        cvars_registered = true;
        Cvar_RegisterVariable(&vr_enabled);
        Cvar_RegisterVariable(&vr_world_scale);
        Cvar_RegisterVariable(&vr_aimmode);
        Cvar_RegisterVariable(&vr_movement_mode);
        Cvar_RegisterVariable(&vr_snap_turn);
        Cvar_RegisterVariable(&vr_turn_speed);
        Cvar_RegisterVariable(&vr_gunangle);
        Cvar_RegisterVariable(&vr_gunmodelpitch);
        Cvar_RegisterVariable(&vr_gunmodely);
        Cvar_RegisterVariable(&vr_gunmodelscale);
        Cvar_RegisterVariable(&vr_lefthanded);
        Cvar_RegisterVariable(&vr_crosshair);
        Cvar_RegisterVariable(&vr_hud_scale);
        Cvar_RegisterVariable(&vr_menu_scale);
        Cvar_RegisterVariable(&vr_floor_offset);
        Cvar_RegisterVariable(&vr_viewkick);
        Cvar_RegisterVariable(&vr_joystick_yaw_multi);
        Cvar_RegisterVariable(&vr_joystick_axis_deadzone);

        VR_InitWeaponCVars();
    }

    if (!vr_enabled.value)
        return false;

    if (COM_CheckParm("-vr") || COM_CheckParm("--vr"))
        Cvar_SetValueQuick(&vr_enabled, 1.0f);

    Con_Printf("Initializing OpenXR VR Subsystem...\n");

    if (!VR_InitInstanceAndSession()) {
        Con_Printf("OpenXR Initialization Failed!\n");
        return false;
    }

    if (!VR_CreateSwapchains()) {
        Con_Printf("OpenXR Swapchain Creation Failed!\n");
        return false;
    }

    VR_InitActions();
    VR_InitUIBuffer();

    vr_state.initialized = true;
    Con_Printf("OpenXR VR Subsystem Initialized Successfully!\n");
    return true;
}

void VR_Shutdown (void)
{
    if (!vr_state.initialized)
        return;

    if (vr_state.session) {
        xrDestroySession(vr_state.session);
    }
    if (vr_state.instance) {
        xrDestroyInstance(vr_state.instance);
    }

    memset(&vr_state, 0, sizeof(vr_state));
    Con_Printf("OpenXR Subsystem Shutdown.\n");
}

qboolean VR_BeginFrame (void)
{
    if (!vr_state.initialized || !vr_enabled.value)
        return false;

    // Poll OpenXR events
    XrEventDataBuffer eventData = { .type = XR_TYPE_EVENT_DATA_BUFFER, .next = NULL };
    while (xrPollEvent(vr_state.instance, &eventData) == XR_SUCCESS) {
        switch (eventData.type) {
            case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED: {
                XrEventDataSessionStateChanged *sessionState = (XrEventDataSessionStateChanged*)&eventData;
                if (sessionState->state == XR_SESSION_STATE_READY) {
                    XrSessionBeginInfo beginInfo = {
                        .type = XR_TYPE_SESSION_BEGIN_INFO,
                        .next = NULL,
                        .primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO
                    };
                    xrBeginSession(vr_state.session, &beginInfo);
                    vr_state.session_active = true;
                } else if (sessionState->state == XR_SESSION_STATE_SYNCHRONIZED ||
                           sessionState->state == XR_SESSION_STATE_VISIBLE ||
                           sessionState->state == XR_SESSION_STATE_FOCUSED) {
                    vr_state.session_active = true;
                } else if (sessionState->state == XR_SESSION_STATE_STOPPING) {
                    xrEndSession(vr_state.session);
                    vr_state.session_active = false;
                } else if (sessionState->state == XR_SESSION_STATE_EXITING ||
                           sessionState->state == XR_SESSION_STATE_LOSS_PENDING) {
                    vr_state.session_active = false;
                }
                break;
            }
            default:
                break;
        }
        eventData.type = XR_TYPE_EVENT_DATA_BUFFER;
    }

    if (!vr_state.session_active)
        return false;

    vr_state.frame_state.type = XR_TYPE_FRAME_STATE;
    vr_state.frame_state.next = NULL;
    XrFrameWaitInfo frameWaitInfo = { .type = XR_TYPE_FRAME_WAIT_INFO, .next = NULL };
    XR_CHECK(xrWaitFrame(vr_state.session, &frameWaitInfo, &vr_state.frame_state), "xrWaitFrame");

    XrFrameBeginInfo frameBeginInfo = { .type = XR_TYPE_FRAME_BEGIN_INFO, .next = NULL };
    XR_CHECK(xrBeginFrame(vr_state.session, &frameBeginInfo), "xrBeginFrame");
    vr_state.frame_begun = true;

    // Locate Eye Views
    XrViewLocateInfo viewLocateInfo = {
        .type = XR_TYPE_VIEW_LOCATE_INFO,
        .next = NULL,
        .viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
        .displayTime = vr_state.frame_state.predictedDisplayTime,
        .space = vr_state.stage_space
    };
    XrViewState viewState = { .type = XR_TYPE_VIEW_STATE, .next = NULL };
    XrView views[2] = {
        { .type = XR_TYPE_VIEW, .next = NULL },
        { .type = XR_TYPE_VIEW, .next = NULL }
    };
    uint32_t viewCountOutput = 0;
    XR_CHECK(xrLocateViews(vr_state.session, &viewLocateInfo, &viewState, 2, &viewCountOutput, views), "xrLocateViews");

    for (int i = 0; i < 2; i++) {
        vr_state.eyes[i].pose = views[i].pose;
        vr_state.eyes[i].fov = views[i].fov;

        float leftTan = tanf(views[i].fov.angleLeft);
        float rightTan = tanf(views[i].fov.angleRight);
        float upTan = tanf(views[i].fov.angleUp);
        float downTan = tanf(views[i].fov.angleDown);

        vr_state.eyes[i].fov_x = (atanf(-leftTan) + atanf(rightTan)) * (180.0f / M_PI);
        vr_state.eyes[i].fov_y = (atanf(-upTan) + atanf(downTan)) * (180.0f / M_PI);
    }

    VR_UpdateInput();

    return true;
}

void VR_EndFrame (void)
{
    if (!vr_state.initialized || !vr_state.frame_begun)
        return;

    XrCompositionLayerProjectionView projectionViews[2];
    for (int i = 0; i < 2; i++) {
        projectionViews[i].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
        projectionViews[i].next = NULL;
        projectionViews[i].pose = vr_state.eyes[i].pose;
        projectionViews[i].fov = vr_state.eyes[i].fov;
        projectionViews[i].subImage.swapchain = vr_state.eyes[i].color_swapchain.swapchain;
        projectionViews[i].subImage.imageRect.offset.x = 0;
        projectionViews[i].subImage.imageRect.offset.y = 0;
        projectionViews[i].subImage.imageRect.extent.width = vr_state.eyes[i].width;
        projectionViews[i].subImage.imageRect.extent.height = vr_state.eyes[i].height;
        projectionViews[i].subImage.imageArrayIndex = 0;
    }

    XrCompositionLayerProjection projectionLayer = {
        .type = XR_TYPE_COMPOSITION_LAYER_PROJECTION,
        .next = NULL,
        .layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT,
        .space = vr_state.stage_space,
        .viewCount = 2,
        .views = projectionViews
    };

    const XrCompositionLayerBaseHeader *layers[1] = { (const XrCompositionLayerBaseHeader*)&projectionLayer };

    XrFrameEndInfo frameEndInfo = {
        .type = XR_TYPE_FRAME_END_INFO,
        .next = NULL,
        .displayTime = vr_state.frame_state.predictedDisplayTime,
        .environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE,
        .layerCount = 1,
        .layers = layers
    };

    xrEndFrame(vr_state.session, &frameEndInfo);
    vr_state.frame_begun = false;
}

#endif // USE_VR
