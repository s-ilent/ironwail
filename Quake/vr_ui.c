/*
Copyright (C) 2026 Ironwail VR Contributors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
*/

#include "quakedef.h"
#include "vr.h"

#ifdef USE_VR

void VR_InitUIBuffer (void)
{
    vr_state.ui_width = 1920;
    vr_state.ui_height = 1080;

    GL_GenFramebuffersFunc(1, &vr_state.ui_fbo);
    GL_BindFramebufferFunc(GL_FRAMEBUFFER, vr_state.ui_fbo);

    glGenTextures(1, &vr_state.ui_tex);
    glBindTexture(GL_TEXTURE_2D, vr_state.ui_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, vr_state.ui_width, vr_state.ui_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    GL_FramebufferTexture2DFunc(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, vr_state.ui_tex, 0);

    glGenTextures(1, &vr_state.ui_depth);
    glBindTexture(GL_TEXTURE_2D, vr_state.ui_depth);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, vr_state.ui_width, vr_state.ui_height, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    GL_FramebufferTexture2DFunc(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, vr_state.ui_depth, 0);

    if (GL_CheckFramebufferStatusFunc(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        Con_Printf("VR UI FBO incomplete!\n");
    }

    GL_BindFramebufferFunc(GL_FRAMEBUFFER, 0);
}

void VR_Begin2D (void)
{
    if (!vr_state.initialized || !vr_enabled.value)
        return;

    GL_BindFramebufferFunc(GL_FRAMEBUFFER, vr_state.ui_fbo);
    glViewport(0, 0, vr_state.ui_width, vr_state.ui_height);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void VR_End2D (void)
{
    if (!vr_state.initialized || !vr_enabled.value)
        return;

    GL_BindFramebufferFunc(GL_FRAMEBUFFER, 0);
}

void VR_ProcessUIPointer (void)
{
    if (!vr_state.initialized || !vr_enabled.value)
        return;

    int aim_hand = (vr_lefthanded.value != 0) ? 1 : 0;
    if (!vr_state.controllers[aim_hand].active) {
        vr_state.ui_laser_active = false;
        return;
    }

    // Aim ray from controller
    vec3_t forward, right, up;
    AngleVectors(cl.handrot[aim_hand], forward, right, up);

    VectorCopy(cl.handpos[aim_hand], vr_state.ui_laser_origin);
    VectorCopy(forward, vr_state.ui_laser_dir);

    // Quad plane positioned 48 units in front of player gaze
    vec3_t head_org, gaze_fwd, quad_center;
    entity_t *player = &cl_entities[cl.viewentity];
    VectorCopy(player->origin, head_org);
    head_org[2] += cl.viewheight;

    AngleVectors(cl.viewangles, gaze_fwd, right, up);
    VectorMA(head_org, 48.0f, gaze_fwd, quad_center);

    // Ray-plane intersection test
    vec3_t plane_norm;
    VectorScale(gaze_fwd, -1.0f, plane_norm); // Plane faces player

    float denom = DotProduct(vr_state.ui_laser_dir, plane_norm);
    if (fabsf(denom) > 1e-4f) {
        vec3_t diff;
        VectorSubtract(quad_center, vr_state.ui_laser_origin, diff);
        float t = DotProduct(diff, plane_norm) / denom;

        if (t > 0.0f) {
            vec3_t hit_pos, local_hit;
            VectorMA(vr_state.ui_laser_origin, t, vr_state.ui_laser_dir, hit_pos);
            VectorSubtract(hit_pos, quad_center, local_hit);

            float local_x = DotProduct(local_hit, right);
            float local_y = DotProduct(local_hit, up);

            // Plane extents ~ 64x36 units
            float u = (local_x / 32.0f + 1.0f) * 0.5f;
            float v = (1.0f - (local_y / 18.0f + 1.0f) * 0.5f);

            if (u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f) {
                vr_state.ui_laser_active = true;
                vr_state.ui_cursor_x = u * vr_state.ui_width;
                vr_state.ui_cursor_y = v * vr_state.ui_height;

                // Route laser pointer mouse movement to menu & console
                M_Mousemove((int)vr_state.ui_cursor_x, (int)vr_state.ui_cursor_y);
                return;
            }
        }
    }

    vr_state.ui_laser_active = false;
}

void VR_Draw3DUIScreen (void)
{
    if (!vr_state.initialized || !vr_enabled.value)
        return;

    if (key_dest == key_game && !cl.paused && !cl.intermission)
        return;

    // Render 3D textured quad facing player
    vec3_t head_org, gaze_fwd, right, up, quad_center;
    entity_t *player = &cl_entities[cl.viewentity];
    VectorCopy(player->origin, head_org);
    head_org[2] += cl.viewheight;

    AngleVectors(cl.viewangles, gaze_fwd, right, up);
    VectorMA(head_org, 48.0f, gaze_fwd, quad_center);

    GL_UseProgram(glprogs.debug3d);
    GL_SetState(GLS_BLEND_ALPHA | GLS_NO_ZWRITE | GLS_CULL_NONE | GLS_ATTRIBS(0));
    GL_BindNative(GL_TEXTURE0, GL_TEXTURE_2D, vr_state.ui_tex);

    // Quad geometry (64x36 units)
    float half_w = 32.0f * vr_menu_scale.value;
    float half_h = 18.0f * vr_menu_scale.value;

    vec3_t p0, p1, p2, p3;
    VectorMA(quad_center, -half_w, right, p0); VectorMA(p0,  half_h, up, p0);
    VectorMA(quad_center,  half_w, right, p1); VectorMA(p1,  half_h, up, p1);
    VectorMA(quad_center,  half_w, right, p2); VectorMA(p2, -half_h, up, p2);
    VectorMA(quad_center, -half_w, right, p3); VectorMA(p3, -half_h, up, p3);

    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex3fv(p0);
    glTexCoord2f(1.0f, 0.0f); glVertex3fv(p1);
    glTexCoord2f(1.0f, 1.0f); glVertex3fv(p2);
    glTexCoord2f(0.0f, 1.0f); glVertex3fv(p3);
    glEnd();

    // Render 3D Laser Beam if active
    if (vr_state.ui_laser_active) {
        glLineWidth(2.0f);
        glBegin(GL_LINES);
        glColor4f(0.0f, 1.0f, 0.0f, 0.8f);
        glVertex3fv(vr_state.ui_laser_origin);
        vec3_t laser_end;
        VectorMA(vr_state.ui_laser_origin, 100.0f, vr_state.ui_laser_dir, laser_end);
        glVertex3fv(laser_end);
        glEnd();
    }
}

void VR_Draw3DHUD (void)
{
    // Render status bar floating or attached to off-hand wrist
}

#endif
