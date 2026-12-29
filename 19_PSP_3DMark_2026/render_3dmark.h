#ifndef RENDER_3DMARK_H
#define RENDER_3DMARK_H

#include <pspgu.h>
#include <pspgum.h>
#include <math.h>
#include "scenes_3dmark.h"

#define PI 3.14159265f
#define TORUS_U 44
#define TORUS_V 22
#define TORUS_VERTS (TORUS_U * TORUS_V * 6)
#define PHYS_COUNT 512

typedef struct { unsigned int color; float x, y, z; } Vtx3D;
typedef struct { float x, y, z, vx, vy, vz; unsigned int col; } PhysBody;

static Vtx3D __attribute__((aligned(16))) torus_fire[TORUS_VERTS];
static Vtx3D __attribute__((aligned(16))) torus_spy[TORUS_VERTS];
static Vtx3D __attribute__((aligned(16))) phys_lines[PHYS_COUNT * 2];
static PhysBody bodies[PHYS_COUNT];

static inline void build_meshes(void) {
    float R = 1.35f, r = 0.46f;
    int idx = 0;
    for (int i = 0; i < TORUS_U; ++i) {
        float u0 = (float)i / TORUS_U * 2.0f * PI, u1 = (float)(i + 1) / TORUS_U * 2.0f * PI;
        for (int j = 0; j < TORUS_V; ++j) {
            float v0 = (float)j / TORUS_V * 2.0f * PI, v1 = (float)(j + 1) / TORUS_V * 2.0f * PI;
            float uu[4] = { u0, u1, u1, u0 }, vv[4] = { v0, v0, v1, v1 };
            Vtx3D qf[4], qs[4];
            for (int k = 0; k < 4; ++k) {
                float cu = cosf(uu[k]), su = sinf(uu[k]), cv = cosf(vv[k]), sv = sinf(vv[k]);
                float x = (R + r * cv) * cu, y = (R + r * cv) * su, z = r * sv;
                float sh = 0.45f + 0.55f * (0.5f + 0.5f * sv);
                qf[k] = (Vtx3D){ mk_abgr((int)(255*sh), (int)((90+145*(0.5f+0.5f*cv))*sh), (int)(25*sh), 255), x, y, z };
                qs[k] = (Vtx3D){ mk_abgr((int)(45*sh), (int)((195+60*(0.5f+0.5f*cv))*sh), (int)(255*sh), 180), x, y, z };
            }
            torus_fire[idx] = qf[0]; torus_spy[idx++] = qs[0];
            torus_fire[idx] = qf[1]; torus_spy[idx++] = qs[1];
            torus_fire[idx] = qf[2]; torus_spy[idx++] = qs[2];
            torus_fire[idx] = qf[0]; torus_spy[idx++] = qs[0];
            torus_fire[idx] = qf[2]; torus_spy[idx++] = qs[2];
            torus_fire[idx] = qf[3]; torus_spy[idx++] = qs[3];
        }
    }
}

static inline void init_physics(void) {
    unsigned int seed = 0x20261001u;
    for (int i = 0; i < PHYS_COUNT; ++i) {
        seed = seed * 1664525u + 1013904223u; bodies[i].x = ((float)((seed >> 16) & 0xFF) / 128.0f - 1.0f) * 2.2f;
        seed = seed * 1664525u + 1013904223u; bodies[i].y = ((float)((seed >> 16) & 0xFF) / 128.0f - 1.0f) * 1.3f;
        seed = seed * 1664525u + 1013904223u; bodies[i].z = ((float)((seed >> 16) & 0xFF) / 128.0f - 1.0f) * 2.2f;
        bodies[i].vx = ((i % 7) - 3) * 0.015f; bodies[i].vy = ((i % 5) - 2) * 0.017f; bodies[i].vz = ((i % 9) - 4) * 0.013f;
        bodies[i].col = (i & 1) ? 0xFF38BDF8u : 0xFFF8B48Au;
    }
}

static inline void step_physics(float t) {
    for (int i = 0; i < PHYS_COUNT; ++i) {
        bodies[i].x += bodies[i].vx; bodies[i].y += bodies[i].vy + sinf(t + i * 0.05f) * 0.008f; bodies[i].z += bodies[i].vz;
        if (bodies[i].x > 2.4f || bodies[i].x < -2.4f) bodies[i].vx = -bodies[i].vx;
        if (bodies[i].y > 1.4f || bodies[i].y < -1.4f) bodies[i].vy = -bodies[i].vy;
        if (bodies[i].z > 2.4f || bodies[i].z < -2.4f) bodies[i].vz = -bodies[i].vz;
        phys_lines[i * 2 + 0] = (Vtx3D){ bodies[i].col, bodies[i].x, bodies[i].y, bodies[i].z };
        phys_lines[i * 2 + 1] = (Vtx3D){ 0xFFFFFFFFu, bodies[i].x - bodies[i].vx * 7.0f, bodies[i].y - bodies[i].vy * 7.0f, bodies[i].z - bodies[i].vz * 7.0f };
    }
}

static inline void render_fire_strike(float t, int gt2) {
    sceGuClearColor(0xFF0A0D1Eu); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(62.0f, 480.0f / 272.0f, 0.4f, 60.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 cam = { sinf(t * 0.55f) * 1.4f, -0.25f + cosf(t * 0.4f) * 0.35f, -5.8f + sinf(t * 0.35f) * 1.8f };
    sceGumTranslate(&cam); sceGumRotateY(sinf(t * 0.45f) * 0.32f);

    sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_8888, 0, 0, 0); sceGuTexImage(0, TEX_SZ, TEX_SZ, TEX_SZ, tex_magma);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_hall_floor(-1.85f, 5.5f, 4.0f, -18.0f, 0xFFFFFFFFu);
    for (int p = 0; p < 4; ++p) {
        draw_textured_pillar(-3.4f, 0.2f, -2.0f - p * 4.2f, 0.42f, 2.2f, 0.42f, 0xFF8899BBu);
        draw_textured_pillar( 3.4f, 0.2f, -2.0f - p * 4.2f, 0.42f, 2.2f, 0.42f, 0xFF8899BBu);
    }
    sceGuDisable(GU_TEXTURE_2D);

    sceGumPushMatrix();
    ScePspFVector3 cp = { 0.0f, 0.05f, -4.5f }; sceGumTranslate(&cp); sceGumRotateY(t * 1.1f); sceGumRotateX(t * 0.65f);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, TORUS_VERTS, 0, torus_fire);
    if (gt2) {
        sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0xFFFFFFFFu, 0xFFFFFFFFu);
        sceGumRotateZ(-t * 1.7f); ScePspFVector3 sc = { 1.32f, 1.32f, 1.32f }; sceGumScale(&sc);
        sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, TORUS_VERTS, 0, torus_fire);
        sceGuDisable(GU_BLEND);
    }
    sceGumPopMatrix();
}

static inline void render_time_spy(float t, int gt2) {
    sceGuClearColor(0xFF1A1008u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(60.0f, 480.0f / 272.0f, 0.4f, 60.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 cam = { cosf(t * 0.5f) * 1.6f, -0.35f, -5.6f + cosf(t * 0.4f) * 1.6f };
    sceGumTranslate(&cam); sceGumRotateY(-cosf(t * 0.45f) * 0.35f);

    sceGuEnable(GU_TEXTURE_2D); sceGuTexMode(GU_PSM_8888, 0, 0, 0); sceGuTexImage(0, TEX_SZ, TEX_SZ, TEX_SZ, tex_scifi);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); sceGuTexFilter(GU_LINEAR, GU_LINEAR); sceGuTexWrap(GU_REPEAT, GU_REPEAT);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_hall_floor(-1.85f, 6.0f, 4.0f, -18.0f, 0xFFFFFFFFu);
    for (int p = 0; p < 4; ++p) {
        draw_textured_pillar(-3.2f, 0.0f, -2.2f - p * 4.0f, 0.36f, 2.0f, 0.36f, 0xFFFFD8A0u);
        draw_textured_pillar( 3.2f, 0.0f, -2.2f - p * 4.0f, 0.36f, 2.0f, 0.36f, 0xFFFFD8A0u);
    }
    sceGuDisable(GU_TEXTURE_2D);

    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGumPushMatrix();
    ScePspFVector3 hp = { 0.0f, 0.1f, -4.4f }; sceGumTranslate(&hp); sceGumRotateY(-t * 0.95f); sceGumRotateZ(t * 0.7f);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, TORUS_VERTS, 0, torus_spy);
    if (gt2) {
        sceGumRotateX(t * 1.5f); ScePspFVector3 sc = { 0.68f, 0.68f, 0.68f }; sceGumScale(&sc);
        sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, TORUS_VERTS, 0, torus_spy);
    }
    sceGumPopMatrix();
    sceGuDisable(GU_BLEND);
}

#endif
