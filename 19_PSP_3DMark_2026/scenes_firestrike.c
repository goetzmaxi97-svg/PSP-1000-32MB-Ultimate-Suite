#include "scenes_firestrike.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include "audio_synth.h"
#include <pspgu.h>
#include <pspgum.h>
#include <pspkernel.h>
#include <math.h>

typedef struct { float u, v; unsigned int color; float nx, ny, nz; float x, y, z; } FsLitVtx;
typedef struct { short u, v; unsigned short color; short x, y, z; } FsSprite2D;
typedef struct { float x, y, z, vx, vy, vz; unsigned short color; } FsParticle;
typedef struct { float vx, vy, vz, rx, ry; } FsDebris;

#define FS_MAX_PARTICLES 512
#define FS_MAX_DEBRIS    96

static FsParticle s_part[FS_MAX_PARTICLES];
static FsDebris   s_debris[FS_MAX_DEBRIS];
static float g_time = 0.0f, g_cam_x = 0.0f, g_cam_y = 1.25f, g_cam_z = 4.5f;
static float g_fs_ox = 0.0f, g_fs_oy = 0.0f;
static unsigned int g_rng = 0x1337C0DEu;

void fs_set_cam_offset(float ox, float oy) { g_fs_ox = ox; g_fs_oy = oy; }

static float fs_randf(void) {
    g_rng = g_rng * 1664525u + 1013904223u;
    return (float)((g_rng >> 8) & 0xFFFFu) * (1.0f / 65535.0f);
}

static void draw_limb_hd(float tx, float ty, float tz, float rx, float ry, float rz,
                         float rxb, float rzb, float rxt, float rzt, float h,
                         unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(50 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 25; ++i) {
            float a = (float)i * (6.2831853f / 24.0f);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (FsLitVtx){ (float)i * 0.125f, 0.0f, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (FsLitVtx){ (float)i * 0.125f, 1.0f, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 50, 0, v);
    }
    sceGumPopMatrix();
}

static void draw_box_hd(float tx, float ty, float tz, float rx, float ry, float rz,
                        float wxb, float wzb, float wxt, float wzt, float h,
                        unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(10 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 5; ++i) {
            float a = 0.785398f + (float)i * 1.570796f;
            float ca = cosf(a) * 1.4142f, sa = sinf(a) * 1.4142f;
            v[i * 2 + 0] = (FsLitVtx){ (float)i, 0.0f, ctop, ca * 0.7f, 0.25f, sa * 0.7f, ca * wxt,  h, sa * wzt };
            v[i * 2 + 1] = (FsLitVtx){ (float)i, 1.0f, cbot, ca * 0.7f, 0.25f, sa * 0.7f, ca * wxb, -h, sa * wzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 10, 0, v);
    }
    sceGumPopMatrix();
}

static void draw_blade_hd(float tx, float ty, float tz, float rx, float ry, float rz,
                          float len, float width, unsigned int chilt, unsigned int cedge, unsigned int ccore, int trail) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(18 * sizeof(FsLitVtx));
    if (v) {
        v[0]=(FsLitVtx){0,0,chilt,0,0,1,-0.022f,0,0}; v[1]=(FsLitVtx){0,0,chilt,0,0,1,0.022f,0,0}; v[2]=(FsLitVtx){0,0,chilt,0,0,1,0.022f,0.22f,0};
        v[3]=(FsLitVtx){0,0,chilt,0,0,1,-0.022f,0,0}; v[4]=(FsLitVtx){0,0,chilt,0,0,1,0.022f,0.22f,0}; v[5]=(FsLitVtx){0,0,chilt,0,0,1,-0.022f,0.22f,0};
        v[6]=(FsLitVtx){0,0,cedge,0,0,1,-0.12f,0.22f,0}; v[7]=(FsLitVtx){0,0,cedge,0,0,1,0.12f,0.22f,0}; v[8]=(FsLitVtx){0,0,cedge,0,0,1,0.12f,0.26f,0};
        v[9]=(FsLitVtx){0,0,cedge,0,0,1,-0.12f,0.22f,0}; v[10]=(FsLitVtx){0,0,cedge,0,0,1,0.12f,0.26f,0}; v[11]=(FsLitVtx){0,0,cedge,0,0,1,-0.12f,0.26f,0};
        v[12]=(FsLitVtx){0,0,cedge,0,0,1,-width,0.26f,0}; v[13]=(FsLitVtx){0,0,ccore,0,0,1,0,0.26f,0.03f}; v[14]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,0,0.26f+len,0};
        v[15]=(FsLitVtx){0,0,ccore,0,0,1,0,0.26f,0.03f}; v[16]=(FsLitVtx){0,0,cedge,0,0,1,width,0.26f,0}; v[17]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,0,0.26f+len,0};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);
    }
    if (trail) {
        sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
        sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xAAAAAAu, 0xAAAAAAu);
        FsLitVtx *tv = (FsLitVtx *)sceGuGetMemory(14 * sizeof(FsLitVtx));
        if (tv) {
            for (int i = 0; i != 7; ++i) {
                float f = (float)i / 6.0f;
                float ang = -f * 0.95f;
                unsigned int col = (i == 6) ? 0u : ccore;
                tv[i * 2 + 0] = (FsLitVtx){ 0,0, col, 0,1,0, 0.0f, 0.26f + len, 0.0f };
                tv[i * 2 + 1] = (FsLitVtx){ 0,0, 0u,  0,1,0, sinf(ang) * (len * 0.72f), 0.26f + cosf(ang) * (len * 0.72f), -f * 0.35f };
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 14, 0, tv);
        }
        sceGuDisable(GU_BLEND); sceGuEnable(GU_LIGHTING);
    }
    sceGumPopMatrix();
}

static void draw_ribbon(float cx, float cy, float cz, float ry, float rx, float r1, float r2,
                        float a0, float sweep, unsigned int c1, unsigned int c2) {
    assets_disable_envmap();
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xBBBBBBu, 0xBBBBBBu);
    sceGumPushMatrix();
    ScePspFVector3 tr = { cx, cy, cz };
    sceGumTranslate(&tr);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(50 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 25; ++i) {
            float a = a0 + sweep * ((float)i / 24.0f);
            float ca = cosf(a), sa = sinf(a);
            unsigned int ci = (i == 0 || i == 24) ? 0u : c1;
            unsigned int co = (i == 0 || i == 24) ? 0u : c2;
            v[i * 2 + 0] = (FsLitVtx){ 0,0, co, 0,1,0, ca * r2, sa * r2, 0 };
            v[i * 2 + 1] = (FsLitVtx){ 0,0, ci, 0,1,0, ca * r1, sa * r1, 0 };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 50, 0, v);
    }
    sceGumPopMatrix();
    sceGuDisable(GU_BLEND); sceGuEnable(GU_LIGHTING);
}

static void bone_hd(float rx, float ry, float rz, float r_top, float r_bot, float len,
                    unsigned int c_top, unsigned int c_bot) {
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    draw_limb_hd(0.0f, -len * 0.5f, 0.0f, 0,0,0, r_bot, r_bot * 1.08f, r_top, r_top * 1.08f, len * 0.5f, c_bot, c_top);
    ScePspFVector3 end_p = { 0.0f, -len, 0.0f };
    sceGumTranslate(&end_p);
}

static void draw_fire_colossus(float swing, float stride, float crouch) {
    unsigned int obs = 0xFF221A28u, rock = 0xFF664858u, lava = 0xFF1866FFu, gold = 0xFF88F6FFu;
    assets_disable_envmap();
    assets_bind_lava_veins();

    float hip_y = 0.98f - crouch * 0.24f;
    sceGumPushMatrix();
    ScePspFVector3 hip = { 0.0f, hip_y, 0.0f };
    sceGumTranslate(&hip);
    sceGumRotateY(swing * 0.38f);

    draw_limb_hd(0.0f, 0.0f, 0.0f, 0,0,0, 0.22f, 0.17f, 0.20f, 0.16f, 0.11f, obs, rock);
    sceGumPushMatrix();
    sceGumRotateX(0.18f + crouch * 0.22f);
    draw_limb_hd(0.0f, 0.22f, 0.0f, 0,0,0, 0.19f, 0.14f, 0.18f, 0.13f, 0.16f, obs, rock);
    draw_limb_hd(0.0f, 0.50f, 0.0f, 0,0,0, 0.18f, 0.13f, 0.28f, 0.20f, 0.21f, rock, gold);
    draw_box_hd(-0.34f, 0.66f, 0.00f, 0, 0,  0.52f, 0.14f, 0.17f, 0.02f, 0.04f, 0.15f, obs, gold);
    draw_box_hd( 0.34f, 0.66f, 0.00f, 0, 0, -0.52f, 0.14f, 0.17f, 0.02f, 0.04f, 0.15f, obs, gold);
    draw_limb_hd(0.00f, 0.80f, 0.04f, -0.10f, -swing * 0.25f, 0, 0.105f, 0.115f, 0.095f, 0.105f, 0.11f, lava, gold);
    draw_limb_hd(-0.09f, 0.93f, 0.03f, -0.15f, 0,  0.34f, 0.036f, 0.036f, 0.003f, 0.003f, 0.12f, obs, lava);
    draw_limb_hd( 0.09f, 0.93f, 0.03f, -0.15f, 0, -0.34f, 0.036f, 0.036f, 0.003f, 0.003f, 0.12f, obs, lava);

    int tr_on = (fabsf(swing) > 0.28f) ? 1 : 0;
    sceGumPushMatrix();
    ScePspFVector3 sh_l = { -0.31f, 0.58f, 0.0f }; sceGumTranslate(&sh_l);
    bone_hd(-0.65f + swing * 1.15f, 0.25f, 0.28f, 0.088f, 0.070f, 0.32f, obs, rock);
    bone_hd(-0.75f + swing * 0.65f, 0.0f, -0.15f, 0.072f, 0.060f, 0.30f, rock, gold);
    draw_blade_hd(0.0f, 0.0f, 0.0f, 1.35f, 0.0f, 0.0f, 0.98f, 0.080f, obs, lava, gold, tr_on);
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 sh_r = { 0.31f, 0.58f, 0.0f }; sceGumTranslate(&sh_r);
    bone_hd(-0.65f - swing * 1.15f, -0.25f, -0.28f, 0.088f, 0.070f, 0.32f, obs, rock);
    bone_hd(-0.75f - swing * 0.65f, 0.0f,  0.15f, 0.072f, 0.060f, 0.30f, rock, gold);
    draw_blade_hd(0.0f, 0.0f, 0.0f, 1.35f, 0.0f, 0.0f, 0.98f, 0.080f, obs, lava, gold, tr_on);
    sceGumPopMatrix();
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 hl = { -0.17f, 0.0f, 0.0f }; sceGumTranslate(&hl);
    bone_hd(-0.35f - crouch * 0.6f - stride * 0.45f, 0, 0.08f, 0.135f, 0.098f, 0.48f, obs, rock);
    bone_hd( 0.55f + crouch * 0.9f + stride * 0.35f, 0,-0.06f, 0.105f, 0.078f, 0.46f, rock, obs);
    draw_box_hd(0.0f, -0.03f, 0.06f, 0,0,0, 0.09f, 0.15f, 0.07f, 0.12f, 0.04f, obs, lava);
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 hr = { 0.17f, 0.0f, 0.0f }; sceGumTranslate(&hr);
    bone_hd(-0.15f - crouch * 0.6f + stride * 0.45f, 0,-0.08f, 0.135f, 0.098f, 0.48f, obs, rock);
    bone_hd( 0.45f + crouch * 0.9f - stride * 0.35f, 0, 0.06f, 0.105f, 0.078f, 0.46f, rock, obs);
    draw_box_hd(0.0f, -0.03f, 0.06f, 0,0,0, 0.09f, 0.15f, 0.07f, 0.12f, 0.04f, obs, lava);
    sceGumPopMatrix();

    sceGumPopMatrix();
}

static void draw_ice_assassin_1to1(float t, float swing, float stride, float crouch, float tuck) {
    unsigned int suit = 0xFF28221Eu, arm = 0xFFD0C4BCu, hi = 0xFFFFFFFFu, wht = 0xFFFFFFFFu, ice = 0xFFFFEE55u;
    assets_bind_armor_ice();
    assets_enable_envmap();

    float hip_y = 1.02f - crouch * 0.32f;
    sceGumPushMatrix();
    ScePspFVector3 hip = { 0.0f, hip_y, 0.0f };
    sceGumTranslate(&hip);
    sceGumRotateY(-swing * 0.42f);

    draw_limb_hd(0.0f, 0.0f, 0.0f, 0,0,0, 0.15f, 0.11f, 0.14f, 0.10f, 0.09f, suit, arm);
    sceGumPushMatrix();
    sceGumRotateX(0.18f + crouch * 0.28f + tuck * 0.45f);
    draw_limb_hd(0.0f, 0.19f, 0.0f, 0,0,0, 0.145f, 0.09f, 0.14f, 0.085f, 0.14f, suit, arm);
    draw_limb_hd(0.0f, 0.45f, 0.0f, 0,0,0, 0.14f, 0.085f, 0.205f, 0.13f, 0.18f, arm, hi);
    draw_box_hd(-0.24f, 0.66f, 0.00f, 0, 0,  0.68f, 0.050f, 0.050f, 0.003f, 0.003f, 0.15f, ice, wht);
    draw_box_hd( 0.24f, 0.68f, 0.00f, 0, 0, -0.62f, 0.050f, 0.050f, 0.003f, 0.003f, 0.17f, ice, wht);
    draw_limb_hd(0.00f, 0.76f, 0.03f, -0.10f, swing * 0.30f, 0, 0.095f, 0.105f, 0.080f, 0.090f, 0.11f, arm, hi);
    draw_box_hd( 0.00f, 0.79f, 0.13f, -0.10f, swing * 0.30f, 0, 0.088f, 0.020f, 0.092f, 0.020f, 0.028f, ice, wht);
    draw_box_hd(-0.05f, 0.54f, -0.26f, 1.25f + sinf(t * 6.0f) * 0.25f, sinf(t * 4.0f) * 0.35f, 0.15f, 0.048f, 0.012f, 0.072f, 0.012f, 0.42f, hi, wht);
    draw_box_hd( 0.04f, 0.52f, -0.30f, 1.32f + cosf(t * 5.5f) * 0.28f,-sinf(t * 3.6f) * 0.32f,-0.12f, 0.040f, 0.010f, 0.062f, 0.010f, 0.46f, ice, wht);

    int tr_on = (fabsf(swing) > 0.28f) ? 1 : 0;
    sceGumPushMatrix();
    ScePspFVector3 sh_l = { -0.23f, 0.56f, 0.0f }; sceGumTranslate(&sh_l);
    bone_hd(-0.70f - swing * 1.15f, 0.20f, 0.26f, 0.058f, 0.046f, 0.31f, hi, arm);
    bone_hd(-0.80f - swing * 0.65f, 0.0f, -0.15f, 0.048f, 0.040f, 0.29f, arm, suit);
    draw_blade_hd(0.0f, 0.0f, 0.0f, 1.38f, 0.0f, 0.0f, 1.06f, 0.050f, suit, ice, wht, tr_on);
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 sh_r = { 0.23f, 0.56f, 0.0f }; sceGumTranslate(&sh_r);
    bone_hd(-0.70f + swing * 1.15f, -0.20f, -0.26f, 0.058f, 0.046f, 0.31f, hi, arm);
    bone_hd(-0.80f + swing * 0.65f, 0.0f,  0.15f, 0.048f, 0.040f, 0.29f, arm, suit);
    draw_blade_hd(0.0f, 0.0f, 0.0f, 1.38f, 0.0f, 0.0f, 1.06f, 0.050f, suit, ice, wht, tr_on);
    sceGumPopMatrix();
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 hl = { -0.15f, 0.0f, 0.0f }; sceGumTranslate(&hl);
    bone_hd(-0.38f - crouch * 0.7f - tuck * 1.25f - stride * 0.45f, 0, 0.06f, 0.086f, 0.066f, 0.49f, hi, arm);
    bone_hd( 0.62f + crouch * 1.1f + tuck * 1.65f + stride * 0.35f, 0,-0.04f, 0.068f, 0.050f, 0.48f, arm, suit);
    draw_box_hd(0.0f, -0.02f, 0.05f, 0,0,0, 0.058f, 0.115f, 0.052f, 0.095f, 0.03f, suit, ice);
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 hr = { 0.15f, 0.0f, 0.0f }; sceGumTranslate(&hr);
    bone_hd(-0.18f - crouch * 0.7f - tuck * 1.10f + stride * 0.45f, 0,-0.06f, 0.086f, 0.066f, 0.49f, hi, arm);
    bone_hd( 0.52f + crouch * 1.1f + tuck * 1.50f - stride * 0.35f, 0, 0.04f, 0.068f, 0.050f, 0.48f, arm, suit);
    draw_box_hd(0.0f, -0.02f, 0.05f, 0,0,0, 0.058f, 0.115f, 0.052f, 0.095f, 0.03f, suit, ice);
    sceGumPopMatrix();

    sceGumPopMatrix();
    assets_disable_envmap();
}

void fs_scenes_init(void) {
    g_time = 0.0f;
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        s_part[i].x = (fs_randf() - 0.5f) * 16.0f;
        s_part[i].y = -3.0f + fs_randf() * 9.0f;
        s_part[i].z = -1.5f - fs_randf() * 36.0f;
        s_part[i].vx = (fs_randf() - 0.5f) * 0.55f;
        s_part[i].vy = 0.65f + fs_randf() * 1.10f;
        s_part[i].color = (i & 3) ? 0xFB20u : 0xFFE8u;
    }
    for (int i = 0; i != FS_MAX_DEBRIS; ++i) {
        s_debris[i].vx = (fs_randf() - 0.5f) * 4.2f;
        s_debris[i].vy = 1.4f + fs_randf() * 2.8f;
        s_debris[i].vz = (fs_randf() - 0.5f) * 4.2f;
        s_debris[i].rx = fs_randf() * 6.28f;
        s_debris[i].ry = fs_randf() * 6.28f;
    }
}
void fs_scenes_free(void) {}

static void step_fx(float dt) {
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        s_part[i].x += s_part[i].vx * dt;
        s_part[i].y += s_part[i].vy * dt;
        if (s_part[i].y > 6.5f) s_part[i].y = -3.0f;
    }
}

static void draw_environment(int sector) {
    assets_disable_envmap();
    sceGuClearColor(0xFF14184Cu);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(15.0f, 58.0f, 0xFF14184Cu);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(60.0f, 16.0f / 9.0f, 0.50f, 120.00f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();

    int shot = ((int)(g_time / 4.5f)) & 3;
    float sub = fmodf(g_time, 4.5f) / 4.5f;
    float cx = 0.0f, cy = 1.25f, cz = -0.2f, ly = 1.15f;
    if (sector == 3) {
        cx = sinf(g_time * 0.24f) * 2.2f; cy = 2.35f; cz = 3.2f - sinf(g_time * 0.18f) * 1.2f; ly = 1.65f;
    } else if (sector == 4) {
        cx = sinf(g_time * 0.25f) * 4.2f; cy = 2.65f; cz = 2.4f + cosf(g_time * 0.25f) * 1.4f; ly = 1.20f;
    } else if (shot == 0) {
        cx = -2.20f + sub * 0.7f; cy = 0.75f; cz = -1.55f; ly = 1.15f;
    } else if (shot == 1) {
        cx = 3.15f; cy = 1.28f; cz = -2.80f - sub * 1.4f; ly = 1.15f;
    } else if (shot == 2) {
        cx = 1.35f - sub * 2.7f; cy = 1.35f; cz = -1.95f; ly = 1.30f;
    } else {
        cx = -2.90f; cy = 1.85f; cz = 0.65f; ly = 0.85f;
    }
    g_cam_x = cx + g_fs_ox; g_cam_y = cy + g_fs_oy; g_cam_z = cz;
    ScePspFVector3 eye = { g_cam_x, g_cam_y, g_cam_z }, ctr = { 0.0f, ly, -4.5f }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);

    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
    draw_limb_hd(0.0f, 4.0f, -4.5f, 0, g_time * 0.03f, 0, 44.0f, 44.0f, 32.0f, 32.0f, 16.0f, 0xFF1848C8u, 0xFF1A1024u);

    sceGuEnable(GU_LIGHTING); sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu); sceGuSpecular(24.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuAmbient(0xFFD8CCC4u);
    ScePspFVector3 p0 = { -1.8f, 2.2f, -4.5f }, p1 = { 1.8f, 2.2f, -4.5f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFF3388FFu); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(0, 0.22f, 0.04f, 0.005f);
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFEE77u); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(1, 0.22f, 0.04f, 0.005f);

    assets_bind_lava_veins();
    float fl = g_time * 0.16f;
    FsLitVtx *lv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (lv) {
        lv[0]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-24,-4.2f,-38}; lv[1]=(FsLitVtx){0,fl+8,0xFFFFFFFFu,0,1,0,-24,-4.2f,14}; lv[2]=(FsLitVtx){8,fl+8,0xFFFFFFFFu,0,1,0,24,-4.2f,14};
        lv[3]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-24,-4.2f,-38}; lv[4]=(FsLitVtx){8,fl+8,0xFFFFFFFFu,0,1,0,24,-4.2f,14}; lv[5]=(FsLitVtx){8,fl,0xFFFFFFFFu,0,1,0,24,-4.2f,-38};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, lv);
    }

    float w = (sector == 1) ? 1.95f : 8.50f;
    FsLitVtx *uf = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (uf) {
        uf[0]=(FsLitVtx){0,fl,0xFFFFEE88u,0,1,0,-w,-0.04f,-17.5f}; uf[1]=(FsLitVtx){0,fl+4,0xFF1866FFu,0,1,0,-w,-0.04f,8.5f}; uf[2]=(FsLitVtx){4,fl+4,0xFFFFEE88u,0,1,0,w,-0.04f,8.5f};
        uf[3]=(FsLitVtx){0,fl,0xFFFFEE88u,0,1,0,-w,-0.04f,-17.5f}; uf[4]=(FsLitVtx){4,fl+4,0xFFFFEE88u,0,1,0,w,-0.04f,8.5f}; uf[5]=(FsLitVtx){4,fl,0xFF1866FFu,0,1,0,w,-0.04f,-17.5f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, uf);
    }

    assets_bind_scifi_tile();
    int cols = (sector == 1) ? 3 : 7;
    float tile_w = (w * 2.0f) / (float)cols;
    for (int rz = 0; rz != 11; ++rz) {
        float tz = 7.2f - (float)rz * 2.15f;
        for (int cx_i = 0; cx_i != cols; ++cx_i) {
            float tx = -w + ((float)cx_i + 0.5f) * tile_w;
            float lift = ((rz + cx_i) & 1) ? 0.00f : -0.018f;
            unsigned int c_top = ((rz + cx_i) & 1) ? 0xFFE8D8C8u : 0xFFC0B0A0u;
            draw_box_hd(tx, -0.04f + lift, tz, 0, 0, 0,
                        tile_w * 0.47f, 1.02f, tile_w * 0.45f, 0.99f, 0.04f, 0xFF1866FFu, c_top);
        }
    }

    assets_bind_lava_veins();
    for (int k = 0; k != 4; ++k) {
        float az = 2.5f - (float)k * 8.5f;
        draw_box_hd(-8.0f, 1.8f, az, 0.05f, 0.35f * (float)k, 0.14f, 2.2f, 2.0f, 0.75f, 0.65f, 6.8f, 0xFF1866FFu, 0xFF665078u);
        draw_box_hd(-6.3f, 0.4f, az + 1.5f,-0.06f, 0.95f, 0.20f, 1.4f, 1.3f, 0.45f, 0.40f, 4.0f, 0xFF3A283Cu, 0xFF886898u);
        draw_box_hd( 8.0f, 1.8f, az,-0.05f,-0.35f * (float)k,-0.14f, 2.2f, 2.0f, 0.75f, 0.65f, 6.8f, 0xFF283450u, 0xFF556A90u);
        draw_box_hd( 6.3f, 0.4f, az - 1.5f, 0.06f,-0.95f,-0.20f, 1.4f, 1.3f, 0.45f, 0.40f, 4.0f, 0xFF2C3A58u, 0xFF6A84B0u);
        draw_box_hd(-5.2f, 4.8f, az, 0, 0.785f, 0, 0.70f, 0.70f, 0.58f, 0.58f, 4.8f, 0xFF3A3044u, 0xFF786690u);
        draw_box_hd( 5.2f, 4.8f, az, 0, 0.785f, 0, 0.70f, 0.70f, 0.58f, 0.58f, 4.8f, 0xFF3A3044u, 0xFF786690u);
        draw_box_hd( 0.0f, 9.6f, az, 0, 0, 1.57f, 0.55f, 0.55f, 0.55f, 0.55f, 5.6f, 0xFF3A3044u, 0xFF786690u);
    }
    sceGuDisable(GU_TEXTURE_2D);

    if (sector == 1) {
        draw_box_hd(0.0f, -0.82f, -4.5f, 0, 0, 0, 1.95f, 13.25f, 1.95f, 13.25f, 0.72f, 0xFF282030u, 0xFF564664u);
        for (int b = -2; b != 3; ++b) {
            float bz = -4.5f + (float)b * 4.4f;
            draw_box_hd(-2.05f, 0.38f, bz, 0, 0, 0, 0.22f, 0.22f, 0.18f, 0.18f, 0.38f, 0xFF342A3Cu, 0xFF786690u);
            draw_box_hd( 2.05f, 0.38f, bz, 0, 0, 0, 0.22f, 0.22f, 0.18f, 0.18f, 0.38f, 0xFF342A3Cu, 0xFF786690u);
        }
    } else if (sector == 2) {
        for (int c = -1; c != 2; ++c) {
            float sz = -4.5f + (float)c * 6.5f;
            draw_limb_hd(-5.2f, 5.5f, sz, 0, 0, 0, 0.85f, 0.85f, 0.78f, 0.78f, 5.5f, 0xFF342A3Cu, 0xFF66587Cu);
            draw_limb_hd( 5.2f, 5.5f, sz, 0, 0, 0, 0.85f, 0.85f, 0.78f, 0.78f, 5.5f, 0xFF342A3Cu, 0xFF66587Cu);
        }
    }
}

static void render_duel_1to1(void) {
    float cz = -4.5f;
    float cyc = fmodf(g_time, 18.0f);
    float crouch = (cyc < 5.0f) ? (1.0f - cyc * 0.2f) : 0.0f;
    float phase = fmodf(g_time * 0.72f, 6.2831853f);
    float orbit = sinf(g_time * 0.34f) * 0.92f;
    float dist  = (cyc < 5.0f) ? 1.45f : (0.90f + cosf(phase) * 0.46f);
    float swing = (cyc < 5.0f) ? 0.15f : sinf(phase * 2.0f);
    float salto = (cyc >= 5.0f && sinf(phase) > 0.55f) ? (sinf(phase) - 0.55f) * 2.22f : 0.0f;
    float slam_t = (cyc >= 12.0f && cyc < 15.0f) ? ((cyc - 12.0f) / 3.0f) : 0.0f;
    float wj_t   = (cyc >= 15.0f) ? ((cyc - 15.0f) / 3.0f) : 0.0f;

    float fx = -cosf(orbit) * dist, fz = cz - sinf(orbit) * dist;
    float ix =  cosf(orbit) * dist + sinf(wj_t * 3.14159f) * 1.45f, iz = cz + sinf(orbit) * dist;
    if (slam_t > 0.0f) { crouch = 0.85f * sinf(slam_t * 3.14159f); swing = 1.35f; }
    if (wj_t > 0.0f)   { salto = sinf(wj_t * 3.14159f) * 1.35f; }
    float tuck = (salto > 0.05f) ? sinf(salto * 3.14159f) : 0.0f;

    sceGuDisable(GU_DEPTH_TEST);
    sceGuAmbient(0xFF483C44u);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pf_r = { fx, -0.02f, fz }, refl_sc = { 1.0f, -0.78f, 1.0f };
    sceGumTranslate(&pf_r); sceGumScale(&refl_sc); sceGumRotateY(1.57f - orbit);
    draw_fire_colossus(swing, cosf(phase), crouch * 0.5f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pi_r = { ix, -0.02f - salto * 0.52f, iz };
    sceGumTranslate(&pi_r); sceGumScale(&refl_sc); sceGumRotateY(-1.57f - orbit);
    if (salto > 0.01f) sceGumRotateX(salto * 6.2831853f);
    draw_ice_assassin_1to1(g_time, -swing, -cosf(phase), crouch, tuck);
    sceGuAmbient(0xFFD8CCC4u);
    sceGuEnable(GU_DEPTH_TEST);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pf = { fx, 0.0f, fz };
    sceGumTranslate(&pf); sceGumRotateY(1.57f - orbit);
    draw_fire_colossus(swing, cosf(phase), crouch * 0.5f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pi = { ix, salto * 0.68f, iz };
    sceGumTranslate(&pi); sceGumRotateY(-1.57f - orbit);
    if (salto > 0.01f) sceGumRotateX(salto * 6.2831853f);
    draw_ice_assassin_1to1(g_time, -swing, -cosf(phase), crouch, tuck);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    if (dist < 0.72f) {
        audio_synth_trigger_clash();
        float cx_m = (fx + ix) * 0.5f, cz_m = (fz + iz) * 0.5f;
        float sw_r = 0.35f + (0.72f - dist) * 3.8f;
        draw_ribbon(cx_m, 1.38f, cz_m, 0, 0, 0.08f, 0.85f, 0.0f, 6.2831853f, 0x88FFFFFFu, 0x4444AAFFu);
        draw_ribbon(cx_m, 0.04f, cz_m, 0, 1.570796f, sw_r * 0.75f, sw_r, 0.0f, 6.2831853f, 0x88FFFFFFu, 0x442288FFu);
    }
    if (slam_t > 0.15f) {
        for (int fp = 0; fp != 6; ++fp) {
            float rad = 0.85f + slam_t * 2.4f, ang = (float)fp * 1.047197f + g_time * 0.8f;
            float ph = sinf(slam_t * 3.14159f) * 1.65f;
            draw_limb_hd(fx + cosf(ang) * rad, ph * 0.5f, fz + sinf(ang) * rad, 0, g_time * 4.0f, 0, 0.22f, 0.22f, 0.03f, 0.03f, ph * 0.5f, 0xFF1866FFu, 0xFFFFFFFFu);
        }
    }
    if (wj_t > 0.05f) {
        float wx = ix + 0.55f, wy = salto * 0.68f + 0.45f;
        draw_ribbon(wx, wy, iz, 0.4f, 0.8f, 0.15f, 0.75f * sinf(wj_t * 3.14159f) + 0.15f, 0.0f, 6.2831853f, 0x88FFEE55u, 0x44FFFFFFu);
    }
}

static void draw_statues_wave(float z_center) {
    assets_disable_envmap();
    assets_bind_scifi_tile();
    float wave = fmodf(g_time * 0.35f, 9.0f);
    for (int st = 0; st != 8; ++st) {
        float sx = -4.9f + (float)st * 1.4f, sz = z_center - (float)(st & 1) * 2.4f;
        draw_box_hd(sx, 0.45f, sz, 0,0,0, 0.65f, 0.65f, 0.60f, 0.60f, 0.45f, 0xFF3A3044u, 0xFF786690u);
        if ((int)wave == st || (int)wave == st + 1) {
            for (int k = 0; k != 10; ++k) {
                int bi = (st * 10 + k) % FS_MAX_DEBRIS;
                float fall = fmodf(g_time * 1.5f + (float)k * 0.17f, 1.4f);
                draw_box_hd(sx + s_debris[bi].vx * fall * 0.55f, 2.9f - fall * 2.6f, sz + s_debris[bi].vz * fall * 0.55f,
                            fall * 4.5f, fall * 3.5f, 0, 0.22f, 0.16f, 0.04f, 0.04f, 0.22f, 0xFF2266FFu, 0xFFFFEE88u);
            }
        } else {
            float syaw = 0.18f * (float)(st - 3);
            /* High-Poly Beine & Kniepanzer auf dem Sockel */
            draw_limb_hd(sx - 0.22f, 1.48f, sz + 0.05f, -0.08f, syaw, 0.05f, 0.14f, 0.15f, 0.18f, 0.19f, 0.58f, 0xFF3A4458u, 0xFF7788AAu);
            draw_limb_hd(sx + 0.22f, 1.48f, sz - 0.05f,  0.08f, syaw,-0.05f, 0.14f, 0.15f, 0.18f, 0.19f, 0.58f, 0xFF3A4458u, 0xFF7788AAu);
            /* V-Brustpanzer & angeschaerfte Schulterpanzer */
            draw_limb_hd(sx, 2.55f, sz, 0.06f, syaw, 0, 0.36f, 0.26f, 0.54f, 0.34f, 0.56f, 0xFF4E5A72u, 0xFFBBCCE8u);
            draw_box_hd(sx - 0.62f, 2.98f, sz, 0, syaw,  0.42f, 0.22f, 0.24f, 0.06f, 0.08f, 0.24f, 0xFF445066u, 0xFFDDEEFFu);
            draw_box_hd(sx + 0.62f, 2.98f, sz, 0, syaw, -0.42f, 0.22f, 0.24f, 0.06f, 0.08f, 0.24f, 0xFF445066u, 0xFFDDEEFFu);
            /* 24-Segment Ritterhelm mit leuchtendem Visier & Helm-Kamm */
            draw_limb_hd(sx, 3.45f, sz + 0.03f, 0, syaw, 0, 0.24f, 0.26f, 0.20f, 0.22f, 0.30f, 0xFF667799u, 0xFFFFFFFFu);
            draw_box_hd(sx, 3.48f, sz + 0.26f, 0, syaw, 0, 0.18f, 0.04f, 0.18f, 0.04f, 0.045f, 0xFFFFEE66u, 0xFFFFFFFFu);
            draw_box_hd(sx, 3.82f, sz, 0, syaw, 0, 0.04f, 0.24f, 0.02f, 0.18f, 0.14f, 0xFF556688u, 0xFFEEFFFFu);
            /* 24-Segment High-Poly Rundschild & Breitschwert */
            draw_limb_hd(sx - 0.72f, 2.25f, sz + 0.34f, 1.570796f, syaw + 0.25f, 0, 0.62f, 0.62f, 0.56f, 0.56f, 0.07f, 0xFF3A4458u, 0xFFBBDDFFu);
            draw_blade_hd(sx + 0.72f, 1.55f, sz + 0.32f, 0, syaw, 0, 2.25f, 0.15f, 0xFF445566u, 0xFF99BBEEu, 0xFFFFFFFFu, 0);
        }
    }
}

static void render_embers(void) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST);
    assets_bind_glow_sprite();
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFFFFu);
    FsSprite2D *sp = (FsSprite2D *)sceGuGetMemory(FS_MAX_PARTICLES * 2 * sizeof(FsSprite2D));
    if (sp) {
        int n = 0;
        for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
            float z = g_cam_z - s_part[i].z;
            if (z < 1.2f || z > 32.0f) continue;
            int sx = 240 + (int)(((s_part[i].x - g_cam_x * 0.4f) * 240.0f) / z);
            int sy = 136 - (int)(((s_part[i].y - g_cam_y * 0.4f) * 240.0f) / z);
            if ((sx & ~511) != 0 || (sy & ~255) != 0) continue;
            int sz = (z < 7.0f) ? 6 : ((z < 15.0f) ? 4 : 3);
            sp[n++] = (FsSprite2D){ 0, 0, s_part[i].color, (short)(sx - (sz >> 1)), (short)(sy - (sz >> 1)), 0 };
            sp[n++] = (FsSprite2D){ 64, 64, s_part[i].color, (short)(sx + sz), (short)(sy + sz), 0 };
        }
        if (n != 0) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, sp);
    }
    sceGuDisable(GU_BLEND); sceGuDisable(GU_FOG); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void fs_demo_update(float dt) { g_time += dt; step_fx(dt); }
void fs_demo_render(void) { draw_environment(1); render_duel_1to1(); render_embers(); }
void fs_gt1_update(float dt)  { g_time += dt; step_fx(dt); }
void fs_gt1_render(void)  { draw_environment(1); render_duel_1to1(); render_embers(); }
void fs_gt2_update(float dt)  { g_time += dt; step_fx(dt); }
void fs_gt2_render(void)  { draw_environment(2); render_duel_1to1(); render_embers(); gu_core_apply_bloom(); }
void fs_phys_update(float dt) { g_time += dt; step_fx(dt); }
void fs_phys_render(void) { draw_environment(3); draw_statues_wave(-4.5f); render_embers(); }
void fs_comb_update(float dt) { g_time += dt; step_fx(dt); }
void fs_comb_render(void) { draw_environment(4); draw_statues_wave(-10.5f); render_duel_1to1(); render_embers(); gu_core_apply_bloom(); }
void fs_inspect_fire(float t) { draw_fire_colossus(sinf(t * 2.0f) * 0.45f, 0.0f, 0.0f); }
void fs_inspect_ice(float t)  { draw_ice_assassin_1to1(t, sinf(t * 2.0f) * 0.45f, 0.0f, 0.0f, 0.0f); }
