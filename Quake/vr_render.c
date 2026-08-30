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

void GL_FrustumMatrix_VR (float matrix[16], float leftTan, float rightTan, float upTan, float downTan, float n, float f)
{
    memset(matrix, 0, 16 * sizeof(float));
    float w = 2.0f / (rightTan - leftTan);
    float h = 2.0f / (upTan - downTan);
    float x = (rightTan + leftTan) / (rightTan - leftTan);
    float y = (upTan + downTan) / (upTan - downTan);

    matrix[0*4 + 0] = -w;
    matrix[1*4 + 1] = h;
    matrix[2*4 + 0] = x;
    matrix[2*4 + 1] = y;

    if (gl_clipcontrol_able) {
        matrix[2*4 + 2] = -n / (f - n);
        matrix[3*4 + 2] = (f * n) / (f - n);
    } else {
        matrix[2*4 + 2] = (f + n) / (f - n);
        matrix[3*4 + 2] = (-2.0f * f * n) / (f - n);
    }
    matrix[2*4 + 3] = 1.0f;
}

#endif
