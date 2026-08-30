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

void QuatToYawPitchRoll (XrQuaternionf q, vec3_t out)
{
    double sqw = (double)q.w * q.w;
    double sqx = (double)q.x * q.x;
    double sqy = (double)q.y * q.y;
    double sqz = (double)q.z * q.z;

    double roll_rad = -atan2(2.0 * ((double)q.x * q.y + (double)q.w * q.z), sqw - sqx + sqy - sqz);
    double pitch_rad = -asin(-2.0 * ((double)q.y * q.z - (double)q.w * q.x));
    double yaw_rad = atan2(2.0 * ((double)q.x * q.z + (double)q.w * q.y), sqw - sqx - sqy + sqz);

    out[ROLL] = (float)(roll_rad * (180.0 / M_PI));
    out[PITCH] = (float)(pitch_rad * (180.0 / M_PI));
    out[YAW] = (float)(yaw_rad * (180.0 / M_PI) + vr_state.vrYaw);
}

void Vec3RotateZ (const vec3_t in, float angle_rad, vec3_t out)
{
    float c = cosf(angle_rad);
    float s = sinf(angle_rad);

    out[0] = in[0] * c - in[1] * s;
    out[1] = in[0] * s + in[1] * c;
    out[2] = in[2];
}

void RotMatFromAngleVector (vec3_t angles, vec3_t mat[3])
{
    float angle;
    float sr, sp, sy, cr, cp, cy;

    angle = angles[YAW] * (M_PI * 2.0f / 360.0f);
    sy = sinf(angle);
    cy = cosf(angle);
    angle = angles[PITCH] * (M_PI * 2.0f / 360.0f);
    sp = sinf(angle);
    cp = cosf(angle);
    angle = angles[ROLL] * (M_PI * 2.0f / 360.0f);
    sr = sinf(angle);
    cr = cosf(angle);

    mat[0][0] = cp * cy;
    mat[0][1] = cp * sy;
    mat[0][2] = -sp;
    mat[1][0] = (-1.0f * sr * sp * cy + -1.0f * cr * -sy);
    mat[1][1] = (-1.0f * sr * sp * sy + -1.0f * cr * cy);
    mat[1][2] = -1.0f * sr * cp;
    mat[2][0] = (cr * sp * cy + -sr * -sy);
    mat[2][1] = (cr * sp * sy + -sr * cy);
    mat[2][2] = cr * cp;
}

void AngleVectorFromRotMat (vec3_t mat[3], vec3_t angles)
{
    vec3_t forward;
    forward[0] = mat[0][0];
    forward[1] = mat[0][1];
    forward[2] = mat[0][2];

    vec3_t temp;
    temp[0] = forward[0];
    temp[1] = forward[1];
    temp[2] = 0.0f;

    angles[PITCH] = -atan2f(forward[2], VectorLength(temp)) * (180.0f / M_PI);
    angles[YAW] = atan2f(forward[1], forward[0]) * (180.0f / M_PI);
    angles[ROLL] = 0.0f; // Roll simplified for Quake angles
}

#endif
