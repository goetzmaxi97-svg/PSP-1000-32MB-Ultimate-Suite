#include "scenes_timespy.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include <pspkernel.h>
#include <pspgu.h>
#include <pspgum.h>
#include <malloc.h>
#include <math.h>
#include <string.h>

#define TS_SHARDS    300
#define TS_PARTICLES 1000
#define EXH_VERTS    (24 * 12 * 6)

typedef struct {
    float u, v;
    unsigned int color;
    float nx, ny, nz;
    float x, y, z;
} TsVtx;

typedef struct {
    short u, v;
    unsigned short color;
    short x, y, z;
} TsSprite2D;

static TsVtx *g_exhibit_mesh = NULL;
static TsVtx *g_dome_mesh    = NULL;
static RigidBody *g_shards   = NULL;
static VfpuParticle *g_holo  = NULL;
static float g_ts_time       = 0.0f;
static unsigned int g_ts_seed = 4242u;

static inline float ts_randf(void) {
    g_ts_seed = g_ts_seed * 1664525u + 1013904223u;
    return (float)((g_ts_seed >> 8) & 0xFFFFu) * (1.0f / 65535.0f);
}

static void build_exhibit_and_dome(void) {
    int idx = 0;
    for (int i = 0; i < 24; ++i) {
        float u0 = (float)i / 24.0f * 6.2831853f, u1 = (float)(i + 1) / 24.0f * 6.2831853f;
        for (int j = 0; j < 12; ++j) {
            float v0 = (float)j / 12.0f * 6.2831853f, v1 = (float)(j + 1) / 12.0f * 6.2831853f;
            float uu[4] = { u0, u1, u1, u0 }, vv[4] = { v0, v0, v1, v1 };
            TsVtx q[4];
            for (int k = 0; k < 4; ++k) {
                float cu = cosf(uu[k]), su = sinf(uu[k]), cv = cosf(vv[k]), sv = sinf(vv[k]);
                float r = 0.34f + 0.12f * cv;
                q[k] = (TsVtx){ uu[k] * 0.3f, vv[k] * 0.3f, 0xFFFFFFFFu, cu * cv, sv, su * cv, r * cu, 0.15f * sv, r * su };
            }
            g_exhibit_mesh[idx++] = q[0]; g_exhibit_mesh[idx++] = q[1]; g_exhibit_mesh[idx++] = q[2];
            g_exhibit_mesh[idx++] = q[0]; g_exhibit_mesh[idx++] = q[2]; g_exhibit_mesh[idx++] = q[3];
        }
    }

    int d = 0;
    for (int i = 0; i < 16; ++i) {
        float a0 = (float)i / 16.0f * 6.2831853f, a1 = (float)(i + 1) / 16.0f * 6.2831853f;
        for (int j = 0; j < 8; ++j) {
            float b0 = (float)j / 8.0f * 1.570796f, b1 = (float)(j + 1) / 8.0f * 1.570796f;
            float aa[4] = { a0, a1, a1, a0 }, bb[4] = { b0, b0, b1, b1 };
            TsVtx q[4];
            for (int k = 0; k < 4; ++k) {
                float cb = cosf(bb[k]), sb = sinf(bb[k]);
                float ca = cosf(aa[k]), sa = sinf(aa[k]);
                q[k] = (TsVtx){ 0.0f, 0.0f, 0x55FFCC44u, ca * cb, sb, sa * cb, 0.62f * ca * cb, 0.72f * sb, 0.62f * sa * cb };
            }
            g_dome_mesh[d++] = q[0]; g_dome_mesh[d++] = q[1]; g_dome_mesh[d++] = q[2];
            g_dome_mesh[d++] = q[0]; g_dome_mesh[d++] = q[2]; g_dome_mesh[d++] = q[3];
        }
    }
    sceKernelDcacheWritebackRange(g_exhibit_mesh, EXH_VERTS * sizeof(TsVtx));
    sceKernelDcacheWritebackRange(g_dome_mesh, 16 * 8 * 6 * sizeof(TsVtx));
}

static void reset_crystal_shards(void) {
    for (int i = 0; i < TS_SHARDS; ++i) {
        float ang = ts_randf() * 6.2831853f;
        float rad = ts_randf() * 0.55f;
        float h   = -0.6f + ((float)i / (float)TS_SHARDS) * 2.2f;
        g_shards[i].pos[0] = cosf(ang) * rad;
        g_shards[i].pos[1] = h;
        g_shards[i].pos[2] = -4.2f + sinf(ang) * rad;
        g_shards[i].pos[3] = 0.09f;

        float burst = 1.6f + ts_randf() * 2.8f;
        g_shards[i].vel[0] = cosf(ang) * burst;
        g_shards[i].vel[1] = 1.2f + ts_randf() * 3.2f;
        g_shards[i].vel[2] = sinf(ang) * burst;
        g_shards[i].vel[3] = 1.0f;

        g_shards[i].rot[0] = 0.0f; g_shards[i].rot[1] = 0.0f; g_shards[i].rot[2] = 0.0f; g_shards[i].rot[3] = 1.0f;
        g_shards[i].ang_vel[0] = (ts_randf() - 0.5f) * 9.0f;
        g_shards[i].ang_vel[1] = (ts_randf() - 0.5f) * 9.0f;
        g_shards[i].ang_vel[2] = (ts_randf() - 0.5f) * 9.0f;
        g_shards[i].color = (i % 3 == 0) ? COL565_WHITE : COL565_TIMESPY;
        g_shards[i].active = 1;
    }
}

void ts_scenes_init(void) {
    g_ts_time = 0.0f;
    g_ts_seed = 4242u;
    if (!g_exhibit_mesh) g_exhibit_mesh = (TsVtx *)memalign(16, EXH_VERTS * sizeof(TsVtx));
    if (!g_dome_mesh)    g_dome_mesh    = (TsVtx *)memalign(16, 16 * 8 * 6 * sizeof(TsVtx));
    if (!g_shards)       g_shards       = (RigidBody *)memalign(16, TS_SHARDS * sizeof(RigidBody));
    if (!g_holo)         g_holo         = (VfpuParticle *)memalign(16, TS_PARTICLES * sizeof(VfpuParticle));

    build_exhibit_and_dome();
    reset_crystal_shards();

    for (int i = 0; i < TS_PARTICLES; ++i) {
        g_holo[i].x = (ts_randf() * 2.0f - 1.0f) * 2.8f;
        g_holo[i].y = -1.4f + ts_randf() * 2.8f;
        g_holo[i].z = -1.5f - ts_randf() * 14.0f;
        g_holo[i].life = ts_randf();
        g_holo[i].vx = 0.0f;
        g_holo[i].vy = 0.45f + ts_randf() * 0.7f;
        g_holo[i].vz = 0.0f;
        g_holo[i].decay = 0.35f;
        g_holo[i].color = (i & 1) ? COL565_TIMESPY : COL565_WHITE;
        g_holo[i].size = (unsigned short)(14 + (i % 18));
    }
}

void ts_scenes_free(void) {
    if (g_exhibit_mesh) { free(g_exhibit_mesh); g_exhibit_mesh = NULL; }
    if (g_dome_mesh)    { free(g_dome_mesh);    g_dome_mesh = NULL; }
    if (g_shards)       { free(g_shards);       g_shards = NULL; }
    if (g_holo)         { free(g_holo);         g_holo = NULL; }
}

static void draw_museum_hall(int multipass_lightmap) {
    TsVtx *v = (TsVtx *)sceGuGetMemory(18 * sizeof(TsVtx));
    if (!v) return;
    /* Boden + linke/rechte Korridorwand */
    v[0] = (TsVtx){ 0.0f, 0.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f, -4.5f, -1.5f, -18.0f };
    v[1] = (TsVtx){ 0.0f, 8.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f, -4.5f, -1.5f,   2.0f };
    v[2] = (TsVtx){ 4.0f, 8.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f,  4.5f, -1.5f,   2.0f };
    v[3] = (TsVtx){ 0.0f, 0.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f, -4.5f, -1.5f, -18.0f };
    v[4] = (TsVtx){ 4.0f, 8.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f,  4.5f, -1.5f,   2.0f };
    v[5] = (TsVtx){ 4.0f, 0.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f,  4.5f, -1.5f, -18.0f };

    v[6]  = (TsVtx){ 0.0f, 0.0f, 0xFFDDAA88u, 1.0f, 0.0f, 0.0f, -3.8f,  2.4f, -18.0f };
    v[7]  = (TsVtx){ 0.0f, 3.0f, 0xFFDDAA88u, 1.0f, 0.0f, 0.0f, -3.8f, -1.5f, -18.0f };
    v[8]  = (TsVtx){ 6.0f, 3.0f, 0xFFDDAA88u, 1.0f, 0.0f, 0.0f, -3.8f, -1.5f,   2.0f };
    v[9]  = (TsVtx){ 0.0f, 0.0f, 0xFFDDAA88u, 1.0f, 0.0f, 0.0f, -3.8f,  2.4f, -18.0f };
    v[10] = (TsVtx){ 6.0f, 3.0f, 0xFFDDAA88u, 1.0f, 0.0f, 0.0f, -3.8f, -1.5f,   2.0f };
    v[11] = (TsVtx){ 6.0f, 0.0f, 0xFFDDAA88u, 1.0f, 0.0f, 0.0f, -3.8f,  2.4f,   2.0f };

    v[12] = (TsVtx){ 0.0f, 0.0f, 0xFFDDAA88u,-1.0f, 0.0f, 0.0f,  3.8f,  2.4f,   2.0f };
    v[13] = (TsVtx){ 0.0f, 3.0f, 0xFFDDAA88u,-1.0f, 0.0f, 0.0f,  3.8f, -1.5f,   2.0f };
    v[14] = (TsVtx){ 6.0f, 3.0f, 0xFFDDAA88u,-1.0f, 0.0f, 0.0f,  3.8f, -1.5f, -18.0f };
    v[15] = (TsVtx){ 0.0f, 0.0f, 0xFFDDAA88u,-1.0f, 0.0f, 0.0f,  3.8f,  2.4f,   2.0f };
    v[16] = (TsVtx){ 6.0f, 3.0f, 0xFFDDAA88u,-1.0f, 0.0f, 0.0f,  3.8f, -1.5f, -18.0f };
    v[17] = (TsVtx){ 6.0f, 0.0f, 0xFFDDAA88u,-1.0f, 0.0f, 0.0f,  3.8f,  2.4f, -18.0f };

    /* Pass 1: Base Sci-Fi Diffuse */
    assets_bind_scifi();
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);

    /* Pass 2: Additive Neon-Lightmap (Multitexturing) */
    if (multipass_lightmap) {
        sceGuEnable(GU_BLEND);
        sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x909090u, 0x909090u);
        sceGuDepthFunc(GU_EQUAL);
        assets_bind_lightmap();
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);
        sceGuDepthFunc(GU_GEQUAL);
        sceGuDisable(GU_BLEND);
    }
}

static void draw_6_glass_exhibits(float t) {
    /* 1. Chrom-Exponate mit Hardware Environment Mapping */
    gu_core_begin_env_map(assets_get_env_vram());
    for (int i = 0; i < 6; ++i) {
        float px = (i % 2 == 0) ? -1.65f : 1.65f;
        float pz = -3.2f - (float)(i / 2) * 3.4f;
        sceGumPushMatrix();
        ScePspFVector3 pos = { px, -0.55f + sinf(t * 2.0f + (float)i) * 0.08f, pz };
        sceGumTranslate(&pos);
        sceGumRotateY(t * 1.2f + (float)i);
        sceGumRotateX(t * 0.7f);
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, EXH_VERTS, 0, g_exhibit_mesh);
        sceGumPopMatrix();
    }
    gu_core_end_env_map();

    /* 2. Halbtransparente Glas-Kuppeln (Zwei-Pass CW Innen + CCW Aussen) */
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    for (int pass = 0; pass < 2; ++pass) {
        sceGuFrontFace(pass == 0 ? GU_CCW : GU_CW);
        for (int i = 0; i < 6; ++i) {
            float px = (i % 2 == 0) ? -1.65f : 1.65f;
            float pz = -3.2f - (float)(i / 2) * 3.4f;
            sceGumPushMatrix();
            ScePspFVector3 pos = { px, -1.15f, pz };
            sceGumTranslate(&pos);
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 16 * 8 * 6, 0, g_dome_mesh);
            sceGumPopMatrix();
        }
    }
    sceGuFrontFace(GU_CW);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_TEXTURE_2D);
}

void ts_demo_update(float dt) { g_ts_time += dt; }
void ts_demo_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF1E140Cu); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(58.0f, 480.0f / 272.0f, 0.4f, 45.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 cam = { sinf(g_ts_time * 0.5f) * 0.45f, -0.1f, -0.5f + g_ts_time * 0.55f };
    sceGumTranslate(&cam);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_museum_hall(1);
    draw_6_glass_exhibits(g_ts_time);
}

void ts_gt1_update(float dt) { g_ts_time += dt; }
void ts_gt1_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF1E140Cu); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(60.0f, 480.0f / 272.0f, 0.4f, 45.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 cam = { sinf(g_ts_time * 0.6f) * 0.75f, -0.15f, sinf(g_ts_time * 0.4f) * 1.4f };
    sceGumTranslate(&cam);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_museum_hall(0);
    draw_6_glass_exhibits(g_ts_time);
}

void ts_gt2_update(float dt) { g_ts_time += dt; vfpu_update_particles(g_holo, TS_PARTICLES, dt, 0.12f, &g_ts_seed); }
void ts_gt2_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF1A1008u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(62.0f, 480.0f / 272.0f, 0.4f, 45.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 cam = { sinf(g_ts_time * 0.8f) * 0.55f, cosf(g_ts_time * 0.6f) * 0.25f, fmodf(g_ts_time * 1.8f, 6.0f) };
    sceGumTranslate(&cam);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_museum_hall(1);

    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0xFFFFFFFFu, 0xFFFFFFFFu);
    TsSprite2D *sp = (TsSprite2D *)sceGuGetMemory(TS_PARTICLES * 2 * sizeof(TsSprite2D));
    if (sp) {
        TsSprite2D *unc = (TsSprite2D *)((unsigned int)sp | 0x40000000u);
        for (int i = 0; i < TS_PARTICLES; ++i) {
            float inv_z = 210.0f / (-g_holo[i].z + 1.5f);
            int sx = 240 + (int)(g_holo[i].x * inv_z), sy = 136 - (int)(g_holo[i].y * inv_z);
            unc[i * 2 + 0] = (TsSprite2D){ 0, 0, g_holo[i].color, (short)(sx - 3), (short)(sy - 3), 0 };
            unc[i * 2 + 1] = (TsSprite2D){ 0, 0, g_holo[i].color, (short)(sx + 3), (short)(sy + 3), 0 };
        }
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, TS_PARTICLES * 2, 0, sp);
    }
    sceGuDisable(GU_BLEND);
    gu_core_apply_bloom();
}

void ts_cpu_update(float dt) {
    g_ts_time += dt;
    if (fmodf(g_ts_time, 5.0f) < dt) reset_crystal_shards();
    vfpu_step_rigid_bodies(g_shards, TS_SHARDS, dt, 2.5f, -1.5f, 2.2f);
}

void ts_cpu_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF191614u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(60.0f, 480.0f / 272.0f, 0.4f, 40.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);

    typedef struct { unsigned short col; float x, y, z; } ShardVtx;
    static const ShardVtx tetra[12] = {
        { COL565_TIMESPY,  0.0f,  0.09f,  0.0f }, { COL565_WHITE, -0.08f, -0.06f,  0.08f }, { COL565_TIMESPY,  0.08f, -0.06f,  0.08f },
        { COL565_TIMESPY,  0.0f,  0.09f,  0.0f }, { COL565_TIMESPY,  0.08f, -0.06f,  0.08f }, { COL565_WHITE,  0.0f, -0.06f, -0.09f },
        { COL565_TIMESPY,  0.0f,  0.09f,  0.0f }, { COL565_WHITE,  0.0f, -0.06f, -0.09f }, { COL565_WHITE, -0.08f, -0.06f,  0.08f },
        { COL565_WHITE,   -0.08f, -0.06f,  0.08f }, { COL565_WHITE,  0.0f, -0.06f, -0.09f }, { COL565_TIMESPY,  0.08f, -0.06f,  0.08f }
    };

    for (int i = 0; i < TS_SHARDS; ++i) {
        ScePspFMatrix4 m;
        vfpu_quat_to_matrix(&m, g_shards[i].rot, g_shards[i].pos);
        sceGumMatrixMode(GU_MODEL);
        sceGumLoadMatrix(&m);
        sceGumDrawArray(GU_TRIANGLES, GU_COLOR_5650 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, tetra);
    }
    sceGuEnable(GU_CULL_FACE);
    sceGuEnable(GU_TEXTURE_2D);
}
