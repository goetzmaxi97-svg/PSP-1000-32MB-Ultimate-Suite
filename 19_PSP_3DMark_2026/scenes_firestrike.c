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

#define FS_MAX_PARTICLES 500
#define FS_MAX_DEBRIS    96

static FsParticle s_part[FS_MAX_PARTICLES];
static FsDebris   s_debris[FS_MAX_DEBRIS];
static float g_time = 0.0f;
static float g_cam_x = 0.0f, g_cam_y = 1.35f, g_cam_z = 4.5f;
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
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(26 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 13; ++i) {
            float a = (float)i * (6.2831853f / 12.0f);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (FsLitVtx){ (float)i * 0.25f, 0.0f, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (FsLitVtx){ (float)i * 0.25f, 1.0f, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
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
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(26 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 13; ++i) {
            float a = a0 + sweep * ((float)i / 12.0f);
            float ca = cosf(a), sa = sinf(a);
            unsigned int ci = (i == 0 || i == 12) ? 0u : c1;
            unsigned int co = (i == 0 || i == 12) ? 0u : c2;
            v[i * 2 + 0] = (FsLitVtx){ 0,0, co, 0,1,0, ca * r2, sa * r2, 0 };
            v[i * 2 + 1] = (FsLitVtx){ 0,0, ci, 0,1,0, ca * r1, sa * r1, 0 };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
    }
    sceGumPopMatrix();
    sceGuDisable(GU_BLEND); sceGuEnable(GU_LIGHTING);
}

static void draw_fire_colossus(float swing, float stride) {
    unsigned int obs = 0xFF16121Cu, rock = 0xFF3E2A3Cu, lava = 0xFF1866FFu, gold = 0xFF88F6FFu;
    assets_bind_lava_veins();

    /* Massiver Unterkoerper & gepanzerte Beine (1,02 m) */
    draw_part(0.0f, 1.00f, 0.0f, 0,0,0, 0.22f, 0.16f, 0.20f, 0.15f, 0.12f, obs, rock);
    draw_part(-0.18f, 0.76f,  0.10f + stride * 0.22f, -0.28f - stride * 0.35f, 0, 0.08f, 0.09f, 0.10f, 0.13f, 0.14f, 0.25f, rock, obs);
    draw_part(-0.21f, 0.28f,  0.10f + stride * 0.18f,  0.22f, 0, 0.04f, 0.07f, 0.08f, 0.10f, 0.11f, 0.26f, obs, rock);
    draw_part(-0.21f, 0.04f,  0.14f + stride * 0.18f,  0,0,0, 0.09f, 0.15f, 0.07f, 0.12f, 0.04f, obs, lava);

    draw_part( 0.18f, 0.76f, -0.10f - stride * 0.22f,  0.24f + stride * 0.35f, 0,-0.08f, 0.09f, 0.10f, 0.13f, 0.14f, 0.25f, rock, obs);
    draw_part( 0.22f, 0.28f, -0.16f - stride * 0.18f, -0.20f, 0,-0.04f, 0.07f, 0.08f, 0.10f, 0.11f, 0.26f, obs, rock);
    draw_part( 0.23f, 0.04f, -0.12f - stride * 0.18f,  0,0,0, 0.09f, 0.15f, 0.07f, 0.12f, 0.04f, obs, lava);

    /* Breiter V-Torso (0,46 m Brustbreite) + glühende Magma-Kernfugen */
    draw_part(0.0f, 1.22f, 0.02f, 0.10f, 0, 0, 0.19f, 0.14f, 0.18f, 0.13f, 0.17f, obs, rock);
    draw_part(0.0f, 1.52f, 0.04f, 0.14f, 0, 0, 0.18f, 0.13f, 0.26f, 0.19f, 0.22f, rock, obs);
    sceGuDisable(GU_TEXTURE_2D);
    draw_part(-0.08f, 1.52f, 0.21f, 0.14f, 0,  0.18f, 0.020f, 0.020f, 0.030f, 0.020f, 0.20f, lava, gold);
    draw_part( 0.08f, 1.52f, 0.21f, 0.14f, 0, -0.18f, 0.020f, 0.020f, 0.030f, 0.020f, 0.20f, lava, gold);
    draw_part( 0.00f, 1.50f, -0.16f,-0.14f, 0,  0.00f, 0.025f, 0.020f, 0.040f, 0.020f, 0.21f, lava, gold);

    /* Stachel-Schulterpanzer (0,72 m Spannweite) + Vulkan-Helm mit 2 Obsidian-Hoernern (1,95 m) */
    draw_part(-0.34f, 1.68f, 0.02f, 0, 0,  0.52f, 0.13f, 0.16f, 0.03f, 0.05f, 0.14f, obs, gold);
    draw_part( 0.34f, 1.68f, 0.02f, 0, 0, -0.52f, 0.13f, 0.16f, 0.03f, 0.05f, 0.14f, obs, gold);
    draw_part( 0.00f, 1.82f, 0.06f, 0.08f, 0, 0, 0.10f, 0.11f, 0.09f, 0.10f, 0.11f, lava, gold);
    draw_part(-0.08f, 1.94f, 0.05f, -0.15f, 0,  0.32f, 0.035f, 0.035f, 0.005f, 0.005f, 0.11f, obs, lava);
    draw_part( 0.08f, 1.94f, 0.05f, -0.15f, 0, -0.32f, 0.035f, 0.035f, 0.005f, 0.005f, 0.11f, obs, lava);

    /* Muskulöse Arme + Zwillings-Flammenklingen (1,18 m) */
    draw_part(-0.34f, 1.50f, 0.07f, -0.40f + swing * 0.75f, 0, 0.34f, 0.065f, 0.065f, 0.085f, 0.085f, 0.17f, rock, obs);
    draw_part(-0.42f, 1.30f, 0.20f, -0.90f + swing * 0.95f, 0, 0.18f, 0.058f, 0.058f, 0.070f, 0.070f, 0.16f, rock, lava);
    draw_blade_3d(-0.46f, 1.24f, 0.32f, 0.32f + swing * 1.15f, -0.22f, 0.48f, 0.96f, 0.075f, obs, lava, gold);

    draw_part( 0.34f, 1.50f, 0.07f, -0.50f - swing * 0.75f, 0,-0.34f, 0.065f, 0.065f, 0.085f, 0.085f, 0.17f, rock, obs);
    draw_part( 0.42f, 1.30f, 0.22f, -1.00f - swing * 0.95f, 0,-0.18f, 0.058f, 0.058f, 0.070f, 0.070f, 0.16f, rock, lava);
    draw_blade_3d( 0.46f, 1.25f, 0.34f, 0.22f - swing * 1.15f,  0.22f,-0.48f, 0.96f, 0.075f, obs, lava, gold);
}

static void draw_ice_assassin_1to1(float t, float swing, float stride) {
    unsigned int suit = 0xFF201A16u, arm = 0xFF968A82u, hi = 0xFFF2E8E0u, wht = 0xFFFFFFFFu, ice = 0xFFFFEE55u;
    sceGuDisable(GU_TEXTURE_2D);

    /* Schlanke, schnelle Ninja-Beine (1,04 m) */
    draw_part(0.0f, 1.04f, 0.0f, 0,0,0, 0.15f, 0.11f, 0.14f, 0.10f, 0.10f, suit, arm);
    draw_part(-0.15f, 0.79f,  0.10f - stride * 0.22f, -0.25f + stride * 0.38f, 0,  0.16f, 0.064f, 0.068f, 0.084f, 0.088f, 0.26f, arm, hi);
    draw_part(-0.21f, 0.27f,  0.07f - stride * 0.16f,  0.20f, 0,  0.05f, 0.046f, 0.050f, 0.062f, 0.066f, 0.26f, suit, arm);
    draw_part(-0.22f, 0.03f,  0.10f - stride * 0.16f,  0,0,0, 0.058f, 0.115f, 0.052f, 0.095f, 0.03f, suit, ice);

    draw_part( 0.15f, 0.79f, -0.10f + stride * 0.22f,  0.22f - stride * 0.38f, 0, -0.16f, 0.064f, 0.068f, 0.084f, 0.088f, 0.26f, arm, hi);
    draw_part( 0.21f, 0.27f, -0.05f + stride * 0.16f, -0.18f, 0, -0.05f, 0.046f, 0.050f, 0.062f, 0.066f, 0.26f, suit, arm);
    draw_part( 0.22f, 0.03f, -0.02f + stride * 0.16f,  0,0,0, 0.058f, 0.115f, 0.052f, 0.095f, 0.03f, suit, ice);

    /* Silberne Panzerbrust + gekreuzte weisse Baender */
    draw_part(0.0f, 1.21f, 0.01f, 0.06f, 0, 0, 0.15f, 0.095f, 0.145f, 0.09f, 0.16f, suit, arm);
    draw_part(0.0f, 1.48f, 0.02f, 0.09f, 0, 0, 0.145f, 0.09f, 0.205f, 0.13f, 0.19f, arm, hi);
    draw_part(-0.06f, 1.48f, 0.15f, 0.09f, 0,  0.20f, 0.018f, 0.014f, 0.026f, 0.014f, 0.18f, wht, wht);
    draw_part( 0.06f, 1.48f, 0.15f, 0.09f, 0, -0.20f, 0.018f, 0.014f, 0.026f, 0.014f, 0.18f, wht, wht);

    /* Asymmetrische Eiskristall-Schultern + Kapuzenhelm mit leuchtendem Cyan-Visier + flatternder Schal (1,92 m) */
    draw_part(-0.24f, 1.71f, 0.01f, 0, 0,  0.68f, 0.050f, 0.050f, 0.004f, 0.004f, 0.16f, ice, wht);
    draw_part( 0.24f, 1.73f, 0.01f, 0, 0, -0.62f, 0.050f, 0.050f, 0.004f, 0.004f, 0.18f, ice, wht);
    draw_part( 0.00f, 1.81f, 0.04f, 0.04f, 0, 0, 0.095f, 0.105f, 0.080f, 0.090f, 0.11f, arm, hi);
    draw_part( 0.00f, 1.84f, 0.14f, 0.04f, 0, 0, 0.085f, 0.020f, 0.090f, 0.020f, 0.028f, ice, wht);
    draw_part(-0.05f, 1.56f, -0.28f, 1.22f + sinf(t * 5.2f) * 0.22f, sinf(t * 3.5f) * 0.30f, 0.15f, 0.050f, 0.012f, 0.075f, 0.012f, 0.42f, hi, wht);

    /* Arme + Zwillings-Eiskatanas (1,28 m) */
    draw_part(-0.26f, 1.50f, 0.08f, -0.45f - swing * 0.75f, 0,  0.34f, 0.044f, 0.044f, 0.056f, 0.056f, 0.165f, arm, hi);
    draw_part(-0.29f, 1.34f, 0.22f, -0.95f - swing * 0.95f, 0, -0.18f, 0.038f, 0.038f, 0.046f, 0.046f, 0.160f, suit, arm);
    draw_blade_3d(-0.30f, 1.28f, 0.32f, 0.30f - swing * 1.15f,  0.18f, -0.40f, 1.04f, 0.050f, suit, ice, wht);

    draw_part( 0.26f, 1.50f, 0.08f, -0.45f + swing * 0.75f, 0, -0.34f, 0.044f, 0.044f, 0.056f, 0.056f, 0.165f, arm, hi);
    draw_part( 0.29f, 1.34f, 0.22f, -0.95f + swing * 0.95f, 0,  0.18f, 0.038f, 0.038f, 0.046f, 0.046f, 0.160f, suit, arm);
    draw_blade_3d( 0.30f, 1.28f, 0.32f, 0.30f + swing * 1.15f, -0.18f,  0.40f, 1.04f, 0.050f, suit, ice, wht);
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
    sceGuClearColor(0xFF1E101Au);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(10.0f, 48.0f, 0xFF1E101Au);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(60.0f, 16.0f / 9.0f, 0.50f, 120.00f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();

    /* Echte Original-Kamera-Einstellungen pro Sektor */
    int shot = ((int)(g_time / 4.2f)) & 3;
    float sub = fmodf(g_time, 4.2f) / 4.2f;
    float cx = 0.0f, cy = 1.25f, cz = -0.2f, ly = 1.15f;
    if (sector == 3) {
        /* Physics: Kamerafahrt entlang der 8 Monumental-Statuen */
        cx = sinf(g_time * 0.24f) * 2.2f; cy = 2.35f; cz = 3.2f - sinf(g_time * 0.18f) * 1.2f; ly = 1.65f;
    } else if (sector == 4) {
        /* Combined: Epischer Weitwinkel-Schwenk ueber die Finale Arena + einstuerzende Statuen */
        cx = sinf(g_time * 0.25f) * 4.2f; cy = 2.65f; cz = 2.4f + cosf(g_time * 0.25f) * 1.4f; ly = 1.20f;
    } else if (shot == 0) {
        /* Hero Low-Angle Close-Up auf beide Kaempfer */
        cx = -2.20f + sub * 0.7f; cy = 0.80f; cz = -1.65f; ly = 1.20f;
    } else if (shot == 1) {
        /* 3/4 Side-Action-Tracking fuer Akrobatik-Salto */
        cx = 3.15f; cy = 1.30f; cz = -2.80f - sub * 1.4f; ly = 1.15f;
    } else if (shot == 2) {
        /* Slow-Motion Klingen-Clash Nahaufnahme */
        cx = 1.35f - sub * 2.7f; cy = 1.35f; cz = -1.95f; ly = 1.30f;
    } else {
        /* Dramatische Bruecken-Totale mit Lava-Fluss darunter */
        cx = -2.90f; cy = 1.85f; cz = 0.60f; ly = 0.85f;
    }
    g_cam_x = cx + g_fs_ox; g_cam_y = cy + g_fs_oy; g_cam_z = cz;
    ScePspFVector3 eye = { g_cam_x, g_cam_y, g_cam_z }, ctr = { 0.0f, ly, -4.5f }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);

    sceGuEnable(GU_LIGHTING); sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu); sceGuSpecular(20.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuAmbient(0xFFD8CCC4u);
    ScePspFVector3 p0 = { -1.6f, 2.4f, -3.0f }, p1 = { 1.6f, 2.0f, -6.0f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFFFFCC88u); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(0, 0.20f, 0.04f, 0.005f);
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFF88CCFFu); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(1, 0.20f, 0.04f, 0.005f);

    /* Brodelnder Lava-See unter der Bruecke/Arena (Y = -4,2 m) */
    assets_bind_lava_veins();
    float fl = g_time * 0.16f;
    FsLitVtx *lv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (lv) {
        lv[0]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-20,-4.2f,-35}; lv[1]=(FsLitVtx){0,fl+8,0xFFFFFFFFu,0,1,0,-20,-4.2f,12}; lv[2]=(FsLitVtx){6,fl+8,0xFFFFFFFFu,0,1,0,20,-4.2f,12};
        lv[3]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-20,-4.2f,-35}; lv[4]=(FsLitVtx){6,fl+8,0xFFFFFFFFu,0,1,0,20,-4.2f,12}; lv[5]=(FsLitVtx){6,fl,0xFFFFFFFFu,0,1,0,20,-4.2f,-35};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, lv);
    }

    /* Helle Steinplatten-Arena / 3,80 m Bruecke bei Y = 0,00 m */
    assets_bind_scifi_tile();
    float w = (sector == 1) ? 1.90f : 8.50f;
    FsLitVtx *fv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (fv) {
        fv[0]=(FsLitVtx){0,0,0xFFEEDDCCu,0,1,0,-w,0.00f,-17.75f}; fv[1]=(FsLitVtx){0,14,0xFFCCBBAAu,0,1,0,-w,0.00f,8.75f}; fv[2]=(FsLitVtx){w*2,14,0xFFFFEEDDu,0,1,0,w,0.00f,8.75f};
        fv[3]=(FsLitVtx){0,0,0xFFEEDDCCu,0,1,0,-w,0.00f,-17.75f}; fv[4]=(FsLitVtx){w*2,14,0xFFFFEEDDu,0,1,0,w,0.00f,8.75f}; fv[5]=(FsLitVtx){w*2,0,0xFFD8C8B8u,0,1,0,w,0.00f,-17.75f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, fv);
    }
    sceGuDisable(GU_TEXTURE_2D);

    /* Zerklueftete Basalt-Felsnadeln & Runen-Torboegen in der Schlucht */
    for (int k = 0; k != 4; ++k) {
        float az = 3.0f - (float)k * 9.5f;
        draw_part(-7.5f, 1.5f, az, 0, 0.3f * (float)k, 0.08f, 2.2f, 2.2f, 0.25f, 0.25f, 6.5f, 0xFF2C2234u, 0xFF564664u);
        draw_part( 7.5f, 1.5f, az, 0,-0.3f * (float)k,-0.08f, 2.2f, 2.2f, 0.25f, 0.25f, 6.5f, 0xFF242E42u, 0xFF4C5E80u);
    }
    if (sector == 1) {
        /* Brueckenbogen-Unterzug & Hauptpfeiler + zerbrochene Bruestungsbloecke */
        draw_part(0.0f, -0.78f, -4.5f, 1.57f, 0, 0, 1.90f, 0.70f, 1.90f, 0.70f, 13.25f, 0xFF2E2838u, 0xFF564664u);
        draw_part(0.0f, -2.50f, -4.5f, 0, 0.785f, 0, 1.65f, 1.65f, 1.65f, 1.65f, 2.20f, 0xFF241E2Cu, 0xFF4C4060u);
        for (int b = -2; b != 3; ++b) {
            draw_part(-1.95f, 0.35f, -4.5f + (float)b * 4.5f, 0, 0.2f * (float)b, 0, 0.16f, 0.45f, 0.14f, 0.40f, 0.35f, 0xFF3A3044u, 0xFF66587Cu);
            draw_part( 1.95f, 0.35f, -4.5f + (float)b * 4.5f, 0,-0.2f * (float)b, 0, 0.16f, 0.45f, 0.14f, 0.40f, 0.35f, 0xFF3A3044u, 0xFF66587Cu);
        }
    } else if (sector == 2) {
        /* Gotische Saeulenhalle + brennende Feuerschalen */
        for (int c = -1; c != 2; ++c) {
            float sz = -4.5f + (float)c * 6.5f;
            draw_part(-5.2f, 5.5f, sz, 0,0,0, 0.80f, 0.80f, 0.80f, 0.80f, 5.5f, 0xFF342A3Cu, 0xFF66587Cu);
            draw_part( 5.2f, 5.5f, sz, 0,0,0, 0.80f, 0.80f, 0.80f, 0.80f, 5.5f, 0xFF342A3Cu, 0xFF66587Cu);
            draw_part(-3.8f, 0.9f, sz, 0,0,0, 0.35f, 0.35f, 0.50f, 0.50f, 0.35f, 0xFF1866FFu, 0xFFFFFFFFu);
            draw_part( 3.8f, 0.9f, sz, 0,0,0, 0.35f, 0.35f, 0.50f, 0.50f, 0.35f, 0xFF1866FFu, 0xFFFFFFFFu);
        }
    }
}

static void render_duel_1to1(void) {
    float cz = -4.5f;
    float phase = fmodf(g_time * 0.72f, 6.2831853f);
    float orbit = sinf(g_time * 0.34f) * 0.92f;
    float dist  = 0.90f + cosf(phase) * 0.46f;
    float swing = sinf(phase * 2.0f);
    float salto = (sinf(phase) > 0.55f) ? (sinf(phase) - 0.55f) * 2.22f : 0.0f;

    float fx = -cosf(orbit) * dist, fz = cz - sinf(orbit) * dist;
    float ix =  cosf(orbit) * dist, iz = cz + sinf(orbit) * dist;

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pf = { fx, 0.0f, fz };
    sceGumTranslate(&pf); sceGumRotateY(1.57f - orbit);
    draw_fire_colossus(swing, cosf(phase));

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pi = { ix, salto * 1.20f, iz };
    sceGumTranslate(&pi); sceGumRotateY(-1.57f - orbit);
    if (salto > 0.01f) sceGumRotateX(salto * 6.2831853f);
    draw_ice_assassin_1to1(g_time, -swing, -cosf(phase));

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_ribbon(fx, 0.03f, fz, 0, 1.57f, 0.0f, 0.90f, 0.0f, 6.2831853f, 0x331866FFu, 0x00000000u);
    draw_ribbon(ix, 0.03f, iz, 0, 1.57f, 0.0f, 0.90f, 0.0f, 6.2831853f, 0x33FFEE55u, 0x00000000u);
    if (fabsf(swing) > 0.28f) {
        draw_ribbon(fx + cosf(orbit) * 0.45f, 1.38f, fz + sinf(orbit) * 0.45f, -orbit, 0.35f, 0.48f, 1.45f, -0.8f, 1.95f, 0xFF1866FFu, 0xFFFFEE88u);
        draw_ribbon(ix - cosf(orbit) * 0.45f, 1.38f + salto, iz - sinf(orbit) * 0.45f, -orbit, -0.35f, 0.48f, 1.45f, 1.2f, 1.95f, 0xFFFFEE55u, 0xFFFFFFFFu);
    }
    if (dist < 0.70f) {
        audio_synth_trigger_clash();
        draw_ribbon((fx + ix) * 0.5f, 1.38f, (fz + iz) * 0.5f, 0, 0, 0.10f, 1.35f, 0.0f, 6.2831853f, 0xFFFFFFFFu, 0xFF44AAFFu);
    }
}

static void draw_statues_wave(float z_center) {
    sceGuDisable(GU_TEXTURE_2D);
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
            /* Monumentale 4,50 m Waechter-Statue mit Brustpanzer, Schild & Schwert */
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
