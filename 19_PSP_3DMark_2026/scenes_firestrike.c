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

static void draw_part(float tx, float ty, float tz, float rx, float ry, float rz,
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
            v[i * 2 + 0] = (FsLitVtx){ (float)i * 0.25f, 0.0f, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (FsLitVtx){ (float)i * 0.25f, 1.0f, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 50, 0, v);
    }
    sceGumPopMatrix();
}

static void draw_box(float tx, float ty, float tz, float rx, float ry, float rz,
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

static void draw_blade_3d(float tx, float ty, float tz, float rx, float ry, float rz,
                          float len, float width, unsigned int chilt, unsigned int cedge, unsigned int ccore) {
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
    sceGumPopMatrix();
}

static void draw_ribbon(float cx, float cy, float cz, float ry, float rx, float r1, float r2,
                        float a0, float sweep, unsigned int c1, unsigned int c2) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xEEEEEEu, 0xEEEEEEu);
    sceGumPushMatrix();
    ScePspFVector3 tr = { cx, cy, cz };
    sceGumTranslate(&tr);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(50 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 25; ++i) {
            float a = a0 + sweep * ((float)i / 12.0f);
            float ca = cosf(a), sa = sinf(a);
            unsigned int ci = (i == 0 || i == 12) ? 0u : c1;
            unsigned int co = (i == 0 || i == 12) ? 0u : c2;
            v[i * 2 + 0] = (FsLitVtx){ 0,0, co, 0,1,0, ca * r2, sa * r2, 0 };
            v[i * 2 + 1] = (FsLitVtx){ 0,0, ci, 0,1,0, ca * r1, sa * r1, 0 };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 50, 0, v);
    }
    sceGumPopMatrix();
    sceGuDisable(GU_BLEND); sceGuEnable(GU_LIGHTING);
}

/* Hierarchischer Gliedmassen-Helfer: Dreht exakt um das Gelenk (0,0,0) und verschiebt den Pivot ans Ende! */
static void bone_seg(float rx, float ry, float rz, float r_top, float r_bot, float len,
                     unsigned int c_top, unsigned int c_bot) {
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    draw_box(0.0f, -len * 0.5f, 0.0f, 0,0,0, r_bot * 0.95f, r_bot * 1.05f, r_top * 0.95f, r_top * 1.05f, len * 0.5f, c_bot, c_top);
    ScePspFVector3 end_p = { 0.0f, -len, 0.0f };
    sceGumTranslate(&end_p);
}

static void draw_fire_colossus(float swing, float stride, float crouch) {
    unsigned int obs = 0xFF14101Au, rock = 0xFF3E283Au, lava = 0xFF1866FFu, gold = 0xFF88F6FFu;
    assets_bind_lava_veins();

    float hip_y = 0.98f - crouch * 0.24f;
    sceGumPushMatrix();
    ScePspFVector3 hip = { 0.0f, hip_y, 0.0f };
    sceGumTranslate(&hip);
    sceGumRotateY(swing * 0.38f); /* Echte Hueft- & Oberkoerper-Rotation beim Schlag! */

    /* Becken & V-Torso */
    draw_part(0.0f, 0.0f, 0.0f, 0,0,0, 0.21f, 0.16f, 0.19f, 0.15f, 0.10f, obs, rock);
    sceGumPushMatrix();
    sceGumRotateX(0.16f + crouch * 0.22f); /* Athletisch nach vorn gebeugter Oberkoerper */
    draw_part(0.0f, 0.22f, 0.0f, 0,0,0, 0.18f, 0.13f, 0.17f, 0.12f, 0.15f, obs, rock);
    draw_box(0.0f, 0.50f, 0.0f, 0,0,0, 0.17f, 0.12f, 0.27f, 0.18f, 0.20f, rock, obs);
    sceGuDisable(GU_TEXTURE_2D);
    draw_part(-0.08f, 0.50f, 0.18f, 0, 0,  0.18f, 0.022f, 0.022f, 0.032f, 0.022f, 0.18f, lava, gold);
    draw_part( 0.08f, 0.50f, 0.18f, 0, 0, -0.18f, 0.022f, 0.022f, 0.032f, 0.022f, 0.18f, lava, gold);
    draw_part(-0.34f, 0.66f, 0.00f, 0, 0,  0.52f, 0.14f, 0.17f, 0.03f, 0.05f, 0.14f, obs, gold);
    draw_part( 0.34f, 0.66f, 0.00f, 0, 0, -0.52f, 0.14f, 0.17f, 0.03f, 0.05f, 0.14f, obs, gold);
    /* Kopf & Obsidian-Hoerner */
    draw_part( 0.00f, 0.80f, 0.04f, -0.10f, -swing * 0.25f, 0, 0.10f, 0.11f, 0.09f, 0.10f, 0.11f, lava, gold);
    draw_part(-0.09f, 0.92f, 0.03f, -0.15f, 0,  0.34f, 0.036f, 0.036f, 0.004f, 0.004f, 0.11f, obs, lava);
    draw_part( 0.09f, 0.92f, 0.03f, -0.15f, 0, -0.34f, 0.036f, 0.036f, 0.004f, 0.004f, 0.11f, obs, lava);

    /* Linker Arm -> Ellbogen -> Flammenklinge (100 % verbunden!) */
    sceGumPushMatrix();
    ScePspFVector3 sh_l = { -0.30f, 0.58f, 0.0f };
    sceGumTranslate(&sh_l);
    bone_seg(-0.65f + swing * 1.15f, 0.25f, 0.28f, 0.085f, 0.068f, 0.32f, obs, rock);
    bone_seg(-0.75f + swing * 0.65f, 0.0f, -0.15f, 0.070f, 0.058f, 0.30f, rock, gold);
    draw_blade_3d(0.0f, 0.0f, 0.0f, 1.35f, 0.0f, 0.0f, 0.98f, 0.078f, obs, lava, gold);
    sceGumPopMatrix();

    /* Rechter Arm -> Ellbogen -> Flammenklinge (100 % verbunden!) */
    sceGumPushMatrix();
    ScePspFVector3 sh_r = { 0.30f, 0.58f, 0.0f };
    sceGumTranslate(&sh_r);
    bone_seg(-0.65f - swing * 1.15f, -0.25f, -0.28f, 0.085f, 0.068f, 0.32f, obs, rock);
    bone_seg(-0.75f - swing * 0.65f, 0.0f,  0.15f, 0.070f, 0.058f, 0.30f, rock, gold);
    draw_blade_3d(0.0f, 0.0f, 0.0f, 1.35f, 0.0f, 0.0f, 0.98f, 0.078f, obs, lava, gold);
    sceGumPopMatrix();
    sceGumPopMatrix();

    /* Linkes & rechtes Bein -> Knie -> Stiefel (100 % verbunden!) */
    sceGumPushMatrix();
    ScePspFVector3 hl = { -0.17f, 0.0f, 0.0f }; sceGumTranslate(&hl);
    bone_seg(-0.35f - crouch * 0.6f - stride * 0.45f, 0, 0.08f, 0.13f, 0.095f, 0.48f, obs, rock);
    bone_seg( 0.55f + crouch * 0.9f + stride * 0.35f, 0,-0.06f, 0.10f, 0.075f, 0.46f, rock, obs);
    draw_part(0.0f, -0.03f, 0.06f, 0,0,0, 0.09f, 0.15f, 0.07f, 0.12f, 0.04f, obs, lava);
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 hr = { 0.17f, 0.0f, 0.0f }; sceGumTranslate(&hr);
    bone_seg(-0.15f - crouch * 0.6f + stride * 0.45f, 0,-0.08f, 0.13f, 0.095f, 0.48f, obs, rock);
    bone_seg( 0.45f + crouch * 0.9f - stride * 0.35f, 0, 0.06f, 0.10f, 0.075f, 0.46f, rock, obs);
    draw_part(0.0f, -0.03f, 0.06f, 0,0,0, 0.09f, 0.15f, 0.07f, 0.12f, 0.04f, obs, lava);
    sceGumPopMatrix();

    sceGumPopMatrix();
}

static void draw_ice_assassin_1to1(float t, float swing, float stride, float crouch, float tuck) {
    unsigned int suit = 0xFF2A2420u, arm = 0xFFCCC0B8u, hi = 0xFFFFFFFFu, wht = 0xFFFFFFFFu, ice = 0xFFFFEE55u;
    assets_bind_armor_ice(); assets_enable_envmap();

    float hip_y = 1.02f - crouch * 0.32f;
    sceGumPushMatrix();
    ScePspFVector3 hip = { 0.0f, hip_y, 0.0f };
    sceGumTranslate(&hip);
    sceGumRotateY(-swing * 0.42f);

    draw_part(0.0f, 0.0f, 0.0f, 0,0,0, 0.15f, 0.11f, 0.14f, 0.10f, 0.09f, suit, arm);
    sceGumPushMatrix();
    sceGumRotateX(0.18f + crouch * 0.28f + tuck * 0.45f);
    draw_part(0.0f, 0.19f, 0.0f, 0,0,0, 0.145f, 0.09f, 0.14f, 0.085f, 0.14f, suit, arm);
    draw_box(0.0f, 0.45f, 0.0f, 0,0,0, 0.14f, 0.085f, 0.205f, 0.125f, 0.18f, arm, hi);
    draw_part(-0.06f, 0.45f, 0.13f, 0, 0,  0.20f, 0.018f, 0.014f, 0.026f, 0.014f, 0.17f, wht, wht);
    draw_part( 0.06f, 0.45f, 0.13f, 0, 0, -0.20f, 0.018f, 0.014f, 0.026f, 0.014f, 0.17f, wht, wht);
    draw_part(-0.24f, 0.66f, 0.00f, 0, 0,  0.68f, 0.050f, 0.050f, 0.004f, 0.004f, 0.15f, ice, wht);
    draw_part( 0.24f, 0.68f, 0.00f, 0, 0, -0.62f, 0.050f, 0.050f, 0.004f, 0.004f, 0.17f, ice, wht);
    draw_part( 0.00f, 0.76f, 0.03f, -0.10f, swing * 0.30f, 0, 0.095f, 0.105f, 0.080f, 0.090f, 0.11f, arm, hi);
    draw_part( 0.00f, 0.79f, 0.13f, -0.10f, swing * 0.30f, 0, 0.088f, 0.020f, 0.092f, 0.020f, 0.028f, ice, wht);
    /* 2-teiliger flatternder Ninja-Schal */
    draw_part(-0.05f, 0.54f, -0.26f, 1.25f + sinf(t * 6.0f) * 0.25f, sinf(t * 4.0f) * 0.35f, 0.15f, 0.048f, 0.012f, 0.072f, 0.012f, 0.42f, hi, wht);
    draw_part( 0.04f, 0.52f, -0.30f, 1.32f + cosf(t * 5.5f) * 0.28f,-sinf(t * 3.6f) * 0.32f,-0.12f, 0.040f, 0.010f, 0.062f, 0.010f, 0.46f, ice, wht);

    /* Linker Arm -> Ellbogen -> Eiskatana */
    sceGumPushMatrix();
    ScePspFVector3 sh_l = { -0.23f, 0.56f, 0.0f }; sceGumTranslate(&sh_l);
    bone_seg(-0.70f - swing * 1.15f, 0.20f, 0.26f, 0.056f, 0.044f, 0.31f, hi, arm);
    bone_seg(-0.80f - swing * 0.65f, 0.0f, -0.15f, 0.046f, 0.038f, 0.29f, arm, suit);
    draw_blade_3d(0.0f, 0.0f, 0.0f, 1.38f, 0.0f, 0.0f, 1.06f, 0.050f, suit, ice, wht);
    sceGumPopMatrix();

    /* Rechter Arm -> Ellbogen -> Eiskatana */
    sceGumPushMatrix();
    ScePspFVector3 sh_r = { 0.23f, 0.56f, 0.0f }; sceGumTranslate(&sh_r);
    bone_seg(-0.70f + swing * 1.15f, -0.20f, -0.26f, 0.056f, 0.044f, 0.31f, hi, arm);
    bone_seg(-0.80f + swing * 0.65f, 0.0f,  0.15f, 0.046f, 0.038f, 0.29f, arm, suit);
    draw_blade_3d(0.0f, 0.0f, 0.0f, 1.38f, 0.0f, 0.0f, 1.06f, 0.050f, suit, ice, wht);
    sceGumPopMatrix();
    sceGumPopMatrix();

    /* Linkes & rechtes Bein (beim Salto kompakt angezogen!) */
    sceGumPushMatrix();
    ScePspFVector3 hl = { -0.15f, 0.0f, 0.0f }; sceGumTranslate(&hl);
    bone_seg(-0.38f - crouch * 0.7f - tuck * 1.25f - stride * 0.45f, 0, 0.06f, 0.084f, 0.064f, 0.49f, hi, arm);
    bone_seg( 0.62f + crouch * 1.1f + tuck * 1.65f + stride * 0.35f, 0,-0.04f, 0.066f, 0.048f, 0.48f, arm, suit);
    draw_part(0.0f, -0.02f, 0.05f, 0,0,0, 0.058f, 0.115f, 0.052f, 0.095f, 0.03f, suit, ice);
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 hr = { 0.15f, 0.0f, 0.0f }; sceGumTranslate(&hr);
    bone_seg(-0.18f - crouch * 0.7f - tuck * 1.10f + stride * 0.45f, 0,-0.06f, 0.084f, 0.064f, 0.49f, hi, arm);
    bone_seg( 0.52f + crouch * 1.1f + tuck * 1.50f - stride * 0.35f, 0, 0.04f, 0.066f, 0.048f, 0.48f, arm, suit);
    draw_part(0.0f, -0.02f, 0.05f, 0,0,0, 0.058f, 0.115f, 0.052f, 0.095f, 0.03f, suit, ice);
    sceGumPopMatrix();

    sceGumPopMatrix();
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
    sceGuClearColor(0xFF161C58u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(14.0f, 56.0f, 0xFF161C58u);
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
        cx = -2.20f + sub * 0.7f; cy = 0.78f; cz = -1.55f; ly = 1.15f;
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

    sceGuEnable(GU_LIGHTING); sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu); sceGuSpecular(22.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuAmbient(0xFFD8CCC4u);
    ScePspFVector3 p0 = { -1.8f, 2.2f, -4.5f }, p1 = { 1.8f, 2.2f, -4.5f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFF3388FFu); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(0, 0.22f, 0.04f, 0.005f);
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFEE77u); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(1, 0.22f, 0.04f, 0.005f);

    /* 1. Brodelnder Lava-See (Y = -4,2 m) + Lava-Geysire */
    assets_bind_lava_veins();
    float fl = g_time * 0.16f;
    FsLitVtx *lv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (lv) {
        lv[0]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-24,-4.2f,-38}; lv[1]=(FsLitVtx){0,fl+8,0xFFFFFFFFu,0,1,0,-24,-4.2f,14}; lv[2]=(FsLitVtx){8,fl+8,0xFFFFFFFFu,0,1,0,24,-4.2f,14};
        lv[3]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-24,-4.2f,-38}; lv[4]=(FsLitVtx){8,fl+8,0xFFFFFFFFu,0,1,0,24,-4.2f,14}; lv[5]=(FsLitVtx){8,fl,0xFFFFFFFFu,0,1,0,24,-4.2f,-38};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, lv);
    }
    for (int g = 0; g != 4; ++g) {
        float gx = (g & 1) ? 4.8f : -4.8f, gz = -1.5f - (float)g * 4.5f;
        float gh = 1.4f + sinf(g_time * 2.5f + (float)g * 1.7f) * 0.9f;
        draw_part(gx, -4.2f + gh, gz, 0, g_time, 0, 0.45f, 0.45f, 0.08f, 0.08f, gh, 0xFF1866FFu, 0xFFFFEE88u);
    }

    /* 2. Gluehender Lava-Untergrund direkt unter den Steinplatten-Fugen (Y = -0,04 m) */
    float w = (sector == 1) ? 1.95f : 8.50f;
    FsLitVtx *uf = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (uf) {
        uf[0]=(FsLitVtx){0,fl,0xFFFFEE88u,0,1,0,-w,-0.04f,-17.5f}; uf[1]=(FsLitVtx){0,fl+4,0xFF1866FFu,0,1,0,-w,-0.04f,8.5f}; uf[2]=(FsLitVtx){4,fl+4,0xFFFFEE88u,0,1,0,w,-0.04f,8.5f};
        uf[3]=(FsLitVtx){0,fl,0xFFFFEE88u,0,1,0,-w,-0.04f,-17.5f}; uf[4]=(FsLitVtx){4,fl+4,0xFFFFEE88u,0,1,0,w,-0.04f,8.5f}; uf[5]=(FsLitVtx){4,fl,0xFF1866FFu,0,1,0,w,-0.04f,-17.5f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, uf);
    }

    /* 3. Plastische 3D-Basalt-Steinplatten mit sichtbaren Lava-Fugen (Y = 0,00 m) */
    assets_bind_scifi_tile();
    int cols = (sector == 1) ? 3 : 7;
    float tile_w = (w * 2.0f) / (float)cols;
    for (int rz = 0; rz != 10; ++rz) {
        float tz = 6.5f - (float)rz * 2.2f;
        for (int cx_i = 0; cx_i != cols; ++cx_i) {
            float tx = -w + ((float)cx_i + 0.5f) * tile_w;
            float gap = 0.055f;
            float lift = ((rz + cx_i) & 1) ? 0.00f : -0.015f;
            unsigned int c_top = ((rz + cx_i) & 1) ? 0xFFD8C8B8u : 0xFFB8A898u;
            draw_part(tx, -0.03f + lift, tz, 0, 0.785398f, 0,
                      tile_w * 0.68f - gap, tile_w * 0.68f - gap,
                      tile_w * 0.66f - gap, tile_w * 0.66f - gap, 0.03f, 0xFF282030u, c_top);
        }
    }
    sceGuDisable(GU_TEXTURE_2D);
    /* 4. Mehrstufige Vulkan-Felsmassive, Decken-Stalaktiten & Runen-Torboegen */
    for (int k = 0; k != 4; ++k) {
        float az = 2.5f - (float)k * 8.5f;
        draw_part(-7.8f, 1.8f, az, 0, 0.4f * (float)k, 0.12f, 2.6f, 2.4f, 0.45f, 0.45f, 6.8f, 0xFF1A141Eu, 0xFF4C3C5Cu);
        draw_part(-6.4f, 0.6f, az + 1.4f, 0, 1.1f, 0.18f, 1.5f, 1.5f, 0.25f, 0.25f, 4.2f, 0xFF261C2Cu, 0xFF665078u);
        draw_part( 7.8f, 1.8f, az, 0,-0.4f * (float)k,-0.12f, 2.6f, 2.4f, 0.45f, 0.45f, 6.8f, 0xFF182030u, 0xFF425478u);
        draw_part( 6.4f, 0.6f, az - 1.4f, 0,-1.1f,-0.18f, 1.5f, 1.5f, 0.25f, 0.25f, 4.2f, 0xFF202A3Eu, 0xFF587098u);
        draw_part(-3.2f, 8.8f, az, 3.14159f, 0, 0.05f, 0.75f, 0.75f, 0.04f, 0.04f, 2.4f, 0xFF1A141Eu, 0xFF443654u);
        draw_part( 3.2f, 8.8f, az, 3.14159f, 0,-0.05f, 0.75f, 0.75f, 0.04f, 0.04f, 2.4f, 0xFF182030u, 0xFF3E4E70u);
        draw_part(-5.2f, 4.8f, az, 0, 0.785f, 0, 0.70f, 0.70f, 0.58f, 0.58f, 4.8f, 0xFF2A2234u, 0xFF66587Cu);
        draw_part( 5.2f, 4.8f, az, 0, 0.785f, 0, 0.70f, 0.70f, 0.58f, 0.58f, 4.8f, 0xFF2A2234u, 0xFF66587Cu);
        draw_part(-4.65f, 4.5f, az, 0, 0, 0, 0.05f, 0.05f, 0.05f, 0.05f, 3.8f, 0xFF1866FFu, 0xFFFFEE88u);
        draw_part( 4.65f, 4.5f, az, 0, 0, 0, 0.05f, 0.05f, 0.05f, 0.05f, 3.8f, 0xFFFFEE55u, 0xFFFFFFFFu);
        draw_part( 0.0f, 9.6f, az, 0, 0, 1.57f, 0.55f, 0.55f, 0.55f, 0.55f, 5.6f, 0xFF342A3Cu, 0xFF66587Cu);
    }

    if (sector == 1) {
        draw_part(0.0f, -0.82f, -4.5f, 1.57f, 0, 0, 1.95f, 0.72f, 1.95f, 0.72f, 13.25f, 0xFF282030u, 0xFF564664u);
        draw_part(0.0f, -2.50f, -4.5f, 0, 0.785f, 0, 1.75f, 1.75f, 1.75f, 1.75f, 2.20f, 0xFF201A28u, 0xFF4C4060u);
        for (int b = -2; b != 3; ++b) {
            float bz = -4.5f + (float)b * 4.4f;
            draw_part(-2.05f, 0.38f, bz, 0, 0.785f, 0, 0.24f, 0.24f, 0.20f, 0.20f, 0.38f, 0xFF342A3Cu, 0xFF786690u);
            draw_part( 2.05f, 0.38f, bz, 0, 0.785f, 0, 0.24f, 0.24f, 0.20f, 0.20f, 0.38f, 0xFF342A3Cu, 0xFF786690u);
            if ((b & 1) == 0) {
                draw_part(-2.05f, 0.85f, bz, 0, 0, 0, 0.14f, 0.14f, 0.28f, 0.28f, 0.12f, 0xFF221A28u, 0xFF1866FFu);
                draw_part(-2.05f, 1.15f, bz, 0, g_time * 3.0f, 0, 0.22f, 0.22f, 0.02f, 0.02f, 0.22f, 0xFF1866FFu, 0xFFFFFFFFu);
                draw_part( 2.05f, 0.85f, bz, 0, 0, 0, 0.14f, 0.14f, 0.28f, 0.28f, 0.12f, 0xFF221A28u, 0xFF1866FFu);
                draw_part( 2.05f, 1.15f, bz, 0,-g_time * 3.0f, 0, 0.22f, 0.22f, 0.02f, 0.02f, 0.22f, 0xFF1866FFu, 0xFFFFFFFFu);
            }
        }
    } else if (sector == 2) {
        for (int c = -1; c != 2; ++c) {
            float sz = -4.5f + (float)c * 6.5f;
            draw_part(-5.2f, 5.5f, sz, 0, 0.785f, 0, 0.85f, 0.85f, 0.78f, 0.78f, 5.5f, 0xFF342A3Cu, 0xFF66587Cu);
            draw_part( 5.2f, 5.5f, sz, 0, 0.785f, 0, 0.85f, 0.85f, 0.78f, 0.78f, 5.5f, 0xFF342A3Cu, 0xFF66587Cu);
            draw_part(-3.8f, 0.9f, sz, 0,0,0, 0.35f, 0.35f, 0.50f, 0.50f, 0.35f, 0xFF1866FFu, 0xFFFFFFFFu);
            draw_part( 3.8f, 0.9f, sz, 0,0,0, 0.35f, 0.35f, 0.50f, 0.50f, 0.35f, 0xFF1866FFu, 0xFFFFFFFFu);
        }
    }
}

static void render_duel_1to1(void) {
    float cz = -4.5f;
    float cyc = fmodf(g_time, 18.0f);
    float crouch = (cyc < 5.0f) ? (1.0f - cyc * 0.2f) : 0.0f; /* Staredown-Ninja-Hocke am Anfang */
    float phase = fmodf(g_time * 0.72f, 6.2831853f);
    float orbit = sinf(g_time * 0.34f) * 0.92f;
    float dist  = (cyc < 5.0f) ? 1.45f : (0.90f + cosf(phase) * 0.46f);
    float swing = (cyc < 5.0f) ? 0.15f : sinf(phase * 2.0f);
    float salto = (cyc >= 5.0f && sinf(phase) > 0.55f) ? (sinf(phase) - 0.55f) * 2.22f : 0.0f;
    /* Boss-Finisher Zyklus (alle 18s: Sek. 12-15 Feuersaeulen-Bodenschlag, Sek. 15-18 Wall-Jump der Eis-Assassine) */
    float slam_t = (cyc >= 12.0f && cyc < 15.0f) ? ((cyc - 12.0f) / 3.0f) : 0.0f;
    float wj_t   = (cyc >= 15.0f) ? ((cyc - 15.0f) / 3.0f) : 0.0f;

    float fx = -cosf(orbit) * dist, fz = cz - sinf(orbit) * dist;
    float ix =  cosf(orbit) * dist + sinf(wj_t * 3.14159f) * 1.45f, iz = cz + sinf(orbit) * dist;
    if (slam_t > 0.0f) { crouch = 0.85f * sinf(slam_t * 3.14159f); swing = 1.35f; }
    if (wj_t > 0.0f)   { salto = sinf(wj_t * 3.14159f) * 1.35f; }

    float tuck = (salto > 0.05f) ? sinf(salto * 3.14159f) : 0.0f;

    /* 1. Echte 3D-Boden-Spiegelungen beider Kaempfer im dunklen Basalt-Steinboden */
    sceGuDisable(GU_DEPTH_TEST);
    sceGuAmbient(0xFF483C44u);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pf_r = { fx, -0.02f, fz };
    ScePspFVector3 refl_sc = { 1.0f, -0.78f, 1.0f };
    sceGumTranslate(&pf_r); sceGumScale(&refl_sc); sceGumRotateY(1.57f - orbit);
    draw_fire_colossus(swing, cosf(phase), crouch * 0.5f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pi_r = { ix, -0.02f - salto * 0.52f, iz };
    sceGumTranslate(&pi_r); sceGumScale(&refl_sc); sceGumRotateY(-1.57f - orbit);
    if (salto > 0.01f) sceGumRotateX(salto * 6.2831853f);
    draw_ice_assassin_1to1(g_time, -swing, -cosf(phase), crouch, tuck);
    sceGuAmbient(0xFFD8CCC4u);
    sceGuEnable(GU_DEPTH_TEST);

    /* 2. Feuer-Koloss + abtropfende glühende Magma-Tropfen von den Klingen */
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pf = { fx, 0.0f, fz };
    sceGumTranslate(&pf); sceGumRotateY(1.57f - orbit);
    draw_fire_colossus(swing, cosf(phase), crouch * 0.5f);
    for (int md = 0; md != 5; ++md) {
        float drop_t = fmodf(g_time * 1.9f + (float)md * 0.21f, 1.0f);
        float dx = fx + cosf(orbit) * (0.35f + (float)(md & 1) * 0.22f);
        float dz = fz + sinf(orbit) * (0.35f + (float)(md & 1) * 0.22f) + ((md - 2) * 0.14f);
        float dy = 1.25f - drop_t * drop_t * 1.22f;
        draw_part(dx, dy, dz, 0,0,0, 0.028f, 0.028f, 0.008f, 0.008f, 0.055f, 0xFF1866FFu, 0xFFFFFFFFu);
    }

    /* 3. Eis-Assassine + Akrobatik-Salto */
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pi = { ix, salto * 0.68f, iz };
    sceGumTranslate(&pi); sceGumRotateY(-1.57f - orbit);
    if (salto > 0.01f) sceGumRotateX(salto * 6.2831853f);
    draw_ice_assassin_1to1(g_time, -swing, -cosf(phase), crouch, tuck);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_ribbon(fx, 0.03f, fz, 0, 1.57f, 0.0f, 0.95f, 0.0f, 6.2831853f, 0x441866FFu, 0x00000000u);
    draw_ribbon(ix, 0.03f, iz, 0, 1.57f, 0.0f, 0.95f, 0.0f, 6.2831853f, 0x44FFEE55u, 0x00000000u);
    if (fabsf(swing) > 0.28f) {
        draw_ribbon(fx + cosf(orbit) * 0.45f, 1.28f, fz + sinf(orbit) * 0.45f, 1.57f - orbit, 0.45f, 0.45f, 1.15f, -0.6f + swing * 0.8f, 1.45f, 0xFF1866FFu, 0xFFFFEE88u);
        draw_ribbon(ix - cosf(orbit) * 0.45f, 1.28f + salto * 0.68f, iz - sinf(orbit) * 0.45f, -1.57f - orbit, -0.45f, 0.45f, 1.15f, -0.6f - swing * 0.8f, 1.45f, 0xFFFFEE55u, 0xFFFFFFFFu);
    }
    if (dist < 0.72f) {
        audio_synth_trigger_clash();
        float cx_m = (fx + ix) * 0.5f, cz_m = (fz + iz) * 0.5f;
        float sw_r = 0.45f + (0.72f - dist) * 6.5f;
        draw_ribbon(cx_m, 1.38f, cz_m, 0, 0, 0.10f, 1.35f, 0.0f, 6.2831853f, 0xFFFFFFFFu, 0xFF44AAFFu);
        /* Expandierende 3D-Boden-Schockwelle auf den Basalt-Steinplatten (Y = 0,04 m) */
        draw_ribbon(cx_m, 0.04f, cz_m, 0, 1.570796f, sw_r * 0.72f, sw_r, 0.0f, 6.2831853f, 0xFFFFFFFFu, 0xFF2288FFu);
    }

    /* Boss-Finisher 1: 6 aufsteigende 3D-Feuersaeulen beim Bodenschlag des Feuer-Kolosses */
    if (slam_t > 0.15f) {
        audio_synth_trigger_clash();
        for (int fp = 0; fp != 6; ++fp) {
            float rad = 0.85f + slam_t * 3.2f + (float)(fp & 1) * 0.45f;
            float ang = (float)fp * 1.047197f + g_time * 0.8f;
            float px = fx + cosf(ang) * rad, pz = fz + sinf(ang) * rad;
            float ph = sinf(slam_t * 3.14159f) * 1.85f;
            draw_part(px, ph * 0.5f, pz, 0, g_time * 4.0f, 0, 0.24f, 0.24f, 0.04f, 0.04f, ph * 0.5f, 0xFF1866FFu, 0xFFFFFFFFu);
        }
        draw_ribbon(fx, 0.05f, fz, 0, 1.570796f, slam_t * 2.2f, slam_t * 3.6f, 0.0f, 6.2831853f, 0xFF1866FFu, 0xFFFFEE88u);
    }

    /* Boss-Finisher 2: Eis-Kristall-Abstoss-Plattform & blauer Luft-Schockring beim Wall-Jump */
    if (wj_t > 0.05f) {
        float wx = ix + 0.55f, wy = salto * 0.68f + 0.45f;
        draw_part(wx, wy, iz, 0, 0.785f, 0.35f, 0.32f, 0.32f, 0.04f, 0.04f, 0.45f, 0xFFFFEE55u, 0xFFFFFFFFu);
        draw_ribbon(wx, wy, iz, 0.4f, 0.8f, 0.18f, 0.95f * sinf(wj_t * 3.14159f) + 0.2f, 0.0f, 6.2831853f, 0xFFFFEE55u, 0xFFFFFFFFu);
    }
}

static void draw_statues_wave(float z_center) {
    assets_bind_scifi_tile();
    float wave = fmodf(g_time * 0.35f, 9.0f);
    for (int st = 0; st != 8; ++st) {
        float sx = -4.9f + (float)st * 1.4f, sz = z_center - (float)(st & 1) * 2.4f;
        draw_part(sx, 0.45f, sz, 0,0,0, 0.75f, 0.75f, 0.72f, 0.72f, 0.45f, 0xFF3A3044u, 0xFF66587Cu);
        if ((int)wave == st || (int)wave == st + 1) {
            for (int k = 0; k != 10; ++k) {
                int bi = (st * 10 + k) % FS_MAX_DEBRIS;
                float fall = fmodf(g_time * 1.5f + (float)k * 0.17f, 1.4f);
                draw_part(sx + s_debris[bi].vx * fall * 0.55f, 2.9f - fall * 2.6f, sz + s_debris[bi].vz * fall * 0.55f,
                          fall * 4.5f, fall * 3.5f, 0, 0.24f, 0.18f, 0.04f, 0.04f, 0.24f, 0xFF2266FFu, 0xFFFFEE88u);
            }
        } else {
            draw_part(sx, 1.60f, sz, 0,0,0, 0.32f, 0.26f, 0.36f, 0.28f, 0.70f, 0xFF465066u, 0xFF8899BBu);
            draw_part(sx, 2.85f, sz, 0, 0.15f * (float)st, 0, 0.42f, 0.34f, 0.72f, 0.42f, 0.65f, 0xFF556075u, 0xFFBBCCE8u);
            draw_part(sx, 3.85f, sz, 0,0,0, 0.26f, 0.26f, 0.22f, 0.22f, 0.35f, 0xFF7788AAu, 0xFFFFFFFFu);
            draw_part(sx - 0.68f, 2.35f, sz + 0.35f, 0, 0.3f, 0, 0.42f, 0.08f, 0.36f, 0.08f, 0.85f, 0xFF3A4458u, 0xFF99BBEEu);
            draw_blade_3d(sx + 0.68f, 1.75f, sz + 0.30f, 0,0,0, 2.15f, 0.14f, 0xFF445566u, 0xFF99BBEEu, 0xFFFFFFFFu);
        }
    }
}

static void render_embers(void) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x555555u, 0x888888u);
    FsSprite2D *sp = (FsSprite2D *)sceGuGetMemory(FS_MAX_PARTICLES * 2 * sizeof(FsSprite2D));
    if (sp) {
        int n = 0;
        for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
            float z = g_cam_z - s_part[i].z;
            if (z < 1.2f || z > 32.0f) continue;
            int sx = 240 + (int)(((s_part[i].x - g_cam_x * 0.4f) * 240.0f) / z);
            int sy = 136 - (int)(((s_part[i].y - g_cam_y * 0.4f) * 240.0f) / z);
            if ((sx & ~511) != 0 || (sy & ~255) != 0) continue;
            sp[n++] = (FsSprite2D){ 0,0, s_part[i].color, (short)sx, (short)sy, 0 };
            sp[n++] = (FsSprite2D){ 0,0, s_part[i].color, (short)(sx + 2), (short)(sy + 2), 0 };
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
void fs_gt2_render(void)  {
    draw_environment(2); render_duel_1to1();
    draw_ribbon(-2.2f, 1.35f, -5.8f, 0, 0, 0.0f, 1.75f, 0.0f, 6.2831853f, 0x331866FFu, 0x00000000u);
    draw_ribbon( 2.2f, 1.35f, -5.8f, 0, 0, 0.0f, 1.75f, 0.0f, 6.2831853f, 0x33FFDD77u, 0x00000000u);
    render_embers(); gu_core_apply_bloom();
}
void fs_phys_update(float dt) { g_time += dt; step_fx(dt); }
void fs_phys_render(void) { draw_environment(3); draw_statues_wave(-4.5f); render_embers(); }
void fs_comb_update(float dt) { g_time += dt; step_fx(dt); }
void fs_comb_render(void) { draw_environment(4); draw_statues_wave(-10.5f); render_duel_1to1(); render_embers(); gu_core_apply_bloom(); }
void fs_inspect_fire(float t) { draw_fire_colossus(sinf(t * 2.0f) * 0.45f, 0.0f, 0.0f); }
void fs_inspect_ice(float t)  { draw_ice_assassin_1to1(t, sinf(t * 2.0f) * 0.45f, 0.0f, 0.0f, 0.0f); assets_disable_envmap(); }
