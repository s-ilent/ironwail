/*
Copyright (C) 2026 Ironwail VR Contributors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
*/

#include "quakedef.h"
#include "vr.h"
#include "gl_model.h"

#ifdef USE_VR

vr_weapon_offset_t vr_weapon_offsets[MAX_VR_WEAPON_OFFSETS];
int num_vr_weapon_offsets = 0;

static void InitWeaponCVar (int idx, const char *name, const char *x, const char *y, const char *z, const char *scale)
{
    char buf[64];

    q_snprintf(buf, sizeof(buf), "vr_wofs_x_%d", idx);
    vr_weapon_offsets[idx].x.name = strdup(buf);
    vr_weapon_offsets[idx].x.string = strdup(x);
    vr_weapon_offsets[idx].x.value = atof(x);
    Cvar_RegisterVariable(&(vr_weapon_offsets[idx].x));

    q_snprintf(buf, sizeof(buf), "vr_wofs_y_%d", idx);
    vr_weapon_offsets[idx].y.name = strdup(buf);
    vr_weapon_offsets[idx].y.string = strdup(y);
    vr_weapon_offsets[idx].y.value = atof(y);
    Cvar_RegisterVariable(&(vr_weapon_offsets[idx].y));

    q_snprintf(buf, sizeof(buf), "vr_wofs_z_%d", idx);
    vr_weapon_offsets[idx].z.name = strdup(buf);
    vr_weapon_offsets[idx].z.string = strdup(z);
    vr_weapon_offsets[idx].z.value = atof(z);
    Cvar_RegisterVariable(&(vr_weapon_offsets[idx].z));

    q_snprintf(buf, sizeof(buf), "vr_wofs_scale_%d", idx);
    vr_weapon_offsets[idx].scale.name = strdup(buf);
    vr_weapon_offsets[idx].scale.string = strdup(scale);
    vr_weapon_offsets[idx].scale.value = atof(scale);
    Cvar_RegisterVariable(&(vr_weapon_offsets[idx].scale));

    q_snprintf(buf, sizeof(buf), "vr_wofs_id_%d", idx);
    vr_weapon_offsets[idx].id.name = strdup(buf);
    vr_weapon_offsets[idx].id.string = strdup(name);
    Cvar_RegisterVariable(&(vr_weapon_offsets[idx].id));
}

static qboolean weapon_cvars_registered = false;

void VR_InitWeaponCVars (void)
{
    if (weapon_cvars_registered)
        return;
    weapon_cvars_registered = true;

    int i = 0;

    // Vanilla Quake
    InitWeaponCVar(i++, "progs/v_axe.mdl",    "-4",   "24",   "37",   "0.33");
    InitWeaponCVar(i++, "progs/v_shot.mdl",   "1.5",  "1",    "10",   "0.50");
    InitWeaponCVar(i++, "progs/v_shot2.mdl",  "-3.5", "1",    "8.5",  "0.80");
    InitWeaponCVar(i++, "progs/v_nail.mdl",   "-5",   "3",    "15",   "0.50");
    InitWeaponCVar(i++, "progs/v_nail2.mdl",  "0",    "3",    "19",   "0.50");
    InitWeaponCVar(i++, "progs/v_rock.mdl",   "10",   "1.5",  "13",   "0.50");
    InitWeaponCVar(i++, "progs/v_rock2.mdl",  "10",   "7",    "19",   "0.50");
    InitWeaponCVar(i++, "progs/v_light.mdl",  "3",    "4",    "13",   "0.50");

    // Scourge of Armagon
    InitWeaponCVar(i++, "progs/v_hammer.mdl", "-4",   "17.5", "36",   "0.33");
    InitWeaponCVar(i++, "progs/v_laserg.mdl", "65",   "3.7",  "15",   "0.33");
    InitWeaponCVar(i++, "progs/v_prox.mdl",   "10",   "1.5",  "13",   "0.50");

    // Dissolution of Eternity
    InitWeaponCVar(i++, "progs/v_lava.mdl",   "-5",   "3",    "15",   "0.50");
    InitWeaponCVar(i++, "progs/v_lava2.mdl",  "0",    "3",    "19",   "0.50");
    InitWeaponCVar(i++, "progs/v_multi.mdl",  "10",   "1.5",  "13",   "0.50");
    InitWeaponCVar(i++, "progs/v_multi2.mdl", "10",   "7",    "19",   "0.50");
    InitWeaponCVar(i++, "progs/v_plasma.mdl", "3",    "4",    "13",   "0.50");

    // Arcane Dimensions
    InitWeaponCVar(i++, "progs/v_shadaxe0.mdl", "-1.5", "43.1", "41", "0.25");
    InitWeaponCVar(i++, "progs/v_shot3.mdl",    "-3.5", "0.4",  "8.5", "0.80");

    // Alkaline
    InitWeaponCVar(i++, "progs/v_alkaxe20fps.mdl", "12", "54",  "39.5", "0.25");
    InitWeaponCVar(i++, "progs/v_saw.mdl",         "-6.5", "27.5", "42", "0.25");

    num_vr_weapon_offsets = i;
}

void Mod_Weapon (const char *name, void *hdr_ptr)
{
    aliashdr_t *hdr = (aliashdr_t *)hdr_ptr;
    if (!hdr)
        return;

    int match = -1;
    for (int i = 0; i < num_vr_weapon_offsets; i++) {
        if (vr_weapon_offsets[i].id.string && strcmp(vr_weapon_offsets[i].id.string, name) == 0) {
            match = i;
            break;
        }
    }

    if (match < 0)
        return;

    float scaleCorrect = (vr_world_scale.value / 0.75f) * vr_gunmodelscale.value;
    VectorScale(hdr->scale, vr_weapon_offsets[match].scale.value * scaleCorrect, hdr->scale);

    vec3_t ofs = {
        vr_weapon_offsets[match].x.value,
        vr_weapon_offsets[match].y.value,
        vr_weapon_offsets[match].z.value + vr_gunmodely.value
    };

    VectorAdd(hdr->scale_origin, ofs, hdr->scale_origin);
    VectorScale(hdr->scale_origin, scaleCorrect, hdr->scale_origin);
}

#endif
