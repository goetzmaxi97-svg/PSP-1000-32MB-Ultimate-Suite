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
typedef struct { float x, y, z, vx, vy, vz, life; unsigned short color; } FsParticle;
typedef struct { float pos[3], vel[3], rot[3], rot_v[3]; } FsBody;

#define FS_MAX_PARTICLES 480
#define FS_MAX_BODIES    80

static FsParticle *g_particles = 0;
static FsBody     *g_bodies    = 0;
static float g_time = 0.0f;
static float g_cam_x = 0.0f, g_cam_y = 1.4f, g_cam_z = 4.5f;
static float g_fs_ox = 0.0f, g_fs_oy = 0.0f;
static unsigned int g_rng = 0x1337C0DEu;

void fs_set_cam_offset(float ox, float oy) { g_fs_ox = ox; g_fs_oy = oy; }

static float fs_randf(void) {
    g_rng = g_rng * 1664525u + 1013904223u;
    return (float)((g_rng >> 8) & 0xFFFFu) * (1.0f / 65535.0f);
}

static void draw_limb(float tx, float ty, float tz, float rx, float ry, float rz,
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
            v[i * 2 + 0] = (FsLitVtx){ (float)i * 0.25f, 0.0f, ctop, ca, 0.2f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (FsLitVtx){ (float)i * 0.25f, 1.0f, cbot, ca, 0.2f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
    }
    sceGumPopMatrix();
}

static void draw_joint(float cx, float cy, float cz, float rx, float ry, float rz, unsigned int cb, unsigned int ct) {
    draw_limb(cx, cy - ry * 0.45f, cz, 0,0,0, rx * 0.45f, rz * 0.45f, rx, rz, ry * 0.50f, cb, ct);
    draw_limb(cx, cy + ry * 0.45f, cz, 0,0,0, rx, rz, rx * 0.42f, rz * 0.42f, ry * 0.50f, ct, ct);
}

static void draw_blade(float tx, float ty, float tz, float rx, float ry, float rz,
                       float len, float width, unsigned int c_hilt, unsigned int c_edge, unsigned int c_glow) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(18 * sizeof(FsLitVtx));
    if (v) {
        /* Griff + Parierstange + scharfe zweischneidige Klinge */
        v[0]=(FsLitVtx){0,0,c_hilt,0,0,1,-0.02f,0.0f,0}; v[1]=(FsLitVtx){0,0,c_hilt,0,0,1,0.02f,0.0f,0}; v[2]=(FsLitVtx){0,0,c_hilt,0,0,1,0.02f,0.22f,0};
        v[3]=(FsLitVtx){0,0,c_hilt,0,0,1,-0.02f,0.0f,0}; v[4]=(FsLitVtx){0,0,c_hilt,0,0,1,0.02f,0.22f,0}; v[5]=(FsLitVtx){0,0,c_hilt,0,0,1,-0.02f,0.22f,0};
        v[6]=(FsLitVtx){0,0,c_edge,0,0,1,-0.11f,0.22f,0}; v[7]=(FsLitVtx){0,0,c_edge,0,0,1,0.11f,0.22f,0}; v[8]=(FsLitVtx){0,0,c_edge,0,0,1,0.11f,0.26f,0};
        v[9]=(FsLitVtx){0,0,c_edge,0,0,1,-0.11f,0.22f,0}; v[10]=(FsLitVtx){0,0,c_edge,0,0,1,0.11f,0.26f,0}; v[11]=(FsLitVtx){0,0,c_edge,0,0,1,-0.11f,0.26f,0};
        v[12]=(FsLitVtx){0,0,c_edge,0,0,1,-width,0.26f,0}; v[13]=(FsLitVtx){0,0,c_glow,0,0,1,0.0f,0.26f,0.025f}; v[14]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,0.0f,0.26f+len,0};
        v[15]=(FsLitVtx){0,0,c_glow,0,0,1,0.0f,0.26f,0.025f}; v[16]=(FsLitVtx){0,0,c_edge,0,0,1,width,0.26f,0}; v[17]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,0.0f,0.26f+len,0};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);
    }
    sceGumPopMatrix();
}

/* Leuchtender 3D-Schwert-Schweif (Ribbon-Trail wie im echten Fire Strike!) */
static void draw_slash_arc(float cx, float cy, float cz, float ry, float rx, float r_inner, float r_outer,
                           float start_a, float sweep_a, unsigned int c_inner, unsigned int c_outer) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xDDDDDDu, 0xDDDDDDu);
    sceGumPushMatrix();
    ScePspFVector3 tr = { cx, cy, cz };
    sceGumTranslate(&tr);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(26 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 13; ++i) {
            float f = (float)i / 12.0f;
            float a = start_a + sweep_a * f;
            float ca = cosf(a), sa = sinf(a);
            unsigned int ci = (i == 0 || i == 12) ? 0x00000000u : c_inner;
            unsigned int co = (i == 0 || i == 12) ? 0x00000000u : c_outer;
            v[i * 2 + 0] = (FsLitVtx){ 0,0, co, 0,1,0, ca * r_outer, sa * r_outer, 0.0f };
            v[i * 2 + 1] = (FsLitVtx){ 0,0, ci, 0,1,0, ca * r_inner, sa * r_inner, 0.0f };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
    }
    sceGumPopMatrix();
    sceGuDisable(GU_BLEND); sceGuEnable(GU_LIGHTING);
}

/* 1. Feuer-Krieger (1,95 m Normhoehe, Sohle Y=0,00 m -> Scheitel Y=+1,95 m, Obsidian-Ruestung + glühende Magma-Adern) */
static void draw_fire_warrior(float swing, float stride) {
    unsigned int obs = 0xFF1A1520u, rock = 0xFF3A2838u, lava = 0xFF1866FFu, gold = 0xFF66EEFFu;
    assets_bind_lava_veins();

    /* Beine (1,02 m) in dynamischer Kampf-Schrittstellung */
    draw_joint(0.0f, 1.02f, 0.0f, 0.17f, 0.12f, 0.13f, obs, rock);
    draw_limb(-0.15f, 0.78f,  0.08f + stride * 0.18f, -0.25f - stride * 0.3f, 0, 0.06f, 0.08f, 0.09f, 0.11f, 0.12f, 0.25f, rock, obs);
    draw_joint(-0.17f, 0.54f, 0.15f + stride * 0.25f, 0.08f, 0.08f, 0.08f, obs, lava);
    draw_limb(-0.17f, 0.28f,  0.08f + stride * 0.15f,  0.22f, 0, 0.03f, 0.06f, 0.07f, 0.08f, 0.09f, 0.26f, obs, rock);
    draw_limb(-0.17f, 0.03f,  0.11f + stride * 0.15f,  0,0,0, 0.07f, 0.12f, 0.06f, 0.10f, 0.03f, obs, lava);

    draw_limb( 0.15f, 0.78f, -0.08f - stride * 0.18f,  0.22f + stride * 0.3f, 0,-0.06f, 0.08f, 0.09f, 0.11f, 0.12f, 0.25f, rock, obs);
    draw_joint( 0.18f, 0.54f,-0.14f - stride * 0.25f, 0.08f, 0.08f, 0.08f, obs, lava);
    draw_limb( 0.20f, 0.28f, -0.16f - stride * 0.15f, -0.20f, 0,-0.04f, 0.06f, 0.07f, 0.08f, 0.09f, 0.26f, obs, rock);
    draw_limb( 0.21f, 0.03f, -0.13f - stride * 0.15f,  0,0,0, 0.07f, 0.12f, 0.06f, 0.10f, 0.03f, obs, lava);

    /* Massiver V-Torso (Taille 0,34 m, Brust 0,46 x 0,32 m) + leuchtende Magma-Risse */
    draw_limb(0.0f, 1.20f, 0.01f, 0.08f, 0, 0, 0.17f, 0.12f, 0.165f, 0.115f, 0.17f, obs, rock);
    draw_limb(0.0f, 1.50f, 0.03f, 0.12f, 0, 0, 0.165f, 0.115f, 0.23f, 0.16f, 0.21f, rock, obs);
    sceGuDisable(GU_TEXTURE_2D);
    draw_limb(-0.07f, 1.50f, 0.18f, 0.12f, 0,  0.16f, 0.016f, 0.016f, 0.024f, 0.016f, 0.19f, lava, gold);
    draw_limb( 0.07f, 1.50f, 0.18f, 0.12f, 0, -0.16f, 0.016f, 0.016f, 0.024f, 0.016f, 0.19f, lava, gold);
    draw_limb( 0.00f, 1.48f, -0.14f, -0.12f, 0, 0.0f, 0.020f, 0.016f, 0.030f, 0.016f, 0.20f, lava, gold);

    /* Schulterbreite 0,66 m (+0,08 m ueberragende Magma-Schulterplatten) & Vulkan-Kopf (Scheitel = 1,95 m) */
    draw_joint(-0.26f, 1.66f, 0.02f, 0.09f, 0.09f, 0.09f, obs, lava);
    draw_joint( 0.26f, 1.66f, 0.02f, 0.09f, 0.09f, 0.09f, obs, lava);
    draw_limb(-0.31f, 1.71f, 0.02f, 0, 0,  0.55f, 0.10f, 0.13f, 0.04f, 0.06f, 0.09f, obs, gold);
    draw_limb( 0.31f, 1.71f, 0.02f, 0, 0, -0.55f, 0.10f, 0.13f, 0.04f, 0.06f, 0.09f, obs, gold);
    draw_joint(0.0f, 1.83f, 0.05f, 0.095f, 0.12f, 0.10f, lava, gold);
    draw_limb(0.0f, 1.91f, 0.04f, 0, 0.4f, 0, 0.08f, 0.08f, 0.02f, 0.02f, 0.05f, obs, lava);

    /* Arme (0,64 m) + Zwillings-Feuerklingen (1,18 m) */
    draw_limb(-0.31f, 1.52f, 0.06f, -0.35f + swing * 0.7f, 0, 0.34f, 0.055f, 0.055f, 0.07f, 0.07f, 0.165f, rock, obs);
    draw_limb(-0.38f, 1.32f, 0.18f, -0.85f + swing * 0.9f, 0, 0.18f, 0.050f, 0.050f, 0.06f, 0.06f, 0.155f, rock, lava);
    draw_blade(-0.42f, 1.25f, 0.30f, 0.35f + swing * 1.1f, -0.2f, 0.45f, 0.94f, 0.06f, obs, lava, gold);

    draw_limb( 0.31f, 1.52f, 0.06f, -0.45f - swing * 0.7f, 0,-0.34f, 0.055f, 0.055f, 0.07f, 0.07f, 0.165f, rock, obs);
    draw_limb( 0.38f, 1.32f, 0.20f, -0.95f - swing * 0.9f, 0,-0.18f, 0.050f, 0.050f, 0.06f, 0.06f, 0.155f, rock, lava);
    draw_blade( 0.42f, 1.26f, 0.32f, 0.25f - swing * 1.1f,  0.2f,-0.45f, 0.94f, 0.06f, obs, lava, gold);
}

/* 2. Eis-Assassine (1,92 m Normhoehe, Sohle Y=0,00 m -> Scheitel Y=+1,92 m, Ninja-Kapuze, wehender weisser Schal & Zwillings-Eisklingen) */
static void draw_ice_warrior(float t, float swing, float stride) {
    unsigned int suit = 0xFF241E1Au, arm = 0xFF887C74u, hi = 0xFFE8DDD4u, wht = 0xFFFFFFFFu, ice = 0xFFFFEE55u;
    sceGuDisable(GU_TEXTURE_2D);

    /* Sehnige Beine (1,04 m) */
    draw_joint(0.0f, 1.04f, 0.0f, 0.145f, 0.10f, 0.10f, suit, arm);
    draw_limb(-0.15f, 0.79f,  0.08f - stride * 0.20f, -0.22f + stride * 0.35f, 0,  0.18f, 0.062f, 0.066f, 0.08f, 0.084f, 0.26f, arm, hi);
    draw_joint(-0.20f, 0.54f, 0.14f - stride * 0.25f, 0.062f, 0.062f, 0.062f, arm, hi);
    draw_limb(-0.22f, 0.27f,  0.06f - stride * 0.15f,  0.18f, 0,  0.06f, 0.044f, 0.048f, 0.06f, 0.064f, 0.26f, suit, arm);
    draw_limb(-0.23f, 0.025f, 0.09f - stride * 0.15f,  0,0,0, 0.055f, 0.105f, 0.05f, 0.085f, 0.025f, suit, hi);

    draw_limb( 0.15f, 0.79f, -0.08f + stride * 0.20f,  0.20f - stride * 0.35f, 0, -0.18f, 0.062f, 0.066f, 0.08f, 0.084f, 0.26f, arm, hi);
    draw_joint( 0.20f, 0.54f,-0.12f + stride * 0.25f, 0.062f, 0.062f, 0.062f, arm, hi);
    draw_limb( 0.22f, 0.27f, -0.05f + stride * 0.15f, -0.16f, 0, -0.06f, 0.044f, 0.048f, 0.06f, 0.064f, 0.26f, suit, arm);
    draw_limb( 0.23f, 0.025f,-0.02f + stride * 0.15f,  0,0,0, 0.055f, 0.105f, 0.05f, 0.085f, 0.025f, suit, hi);

    /* Athletischer Torso (Taille 0,30 m, Brust 0,40 m) + gekreuzte weisse Brustbaender */
    draw_limb(0.0f, 1.21f, 0.01f, 0.06f, 0, 0, 0.15f, 0.095f, 0.145f, 0.09f, 0.16f, suit, arm);
    draw_limb(0.0f, 1.48f, 0.02f, 0.09f, 0, 0, 0.145f, 0.09f, 0.20f, 0.125f, 0.19f, arm, hi);
    draw_limb(-0.055f, 1.48f, 0.14f, 0.09f, 0,  0.18f, 0.016f, 0.012f, 0.024f, 0.012f, 0.18f, wht, wht);
    draw_limb( 0.055f, 1.48f, 0.14f, 0.09f, 0, -0.18f, 0.016f, 0.012f, 0.024f, 0.012f, 0.18f, wht, wht);

    /* Schulterbreite 0,56 m mit Eiskristall-Spitzen + Kapuze & wehender Schal (Scheitel = 1,92 m) */
    draw_joint(-0.21f, 1.63f, 0.02f, 0.068f, 0.068f, 0.068f, arm, hi);
    draw_joint( 0.21f, 1.63f, 0.02f, 0.068f, 0.068f, 0.068f, arm, hi);
    draw_limb(-0.24f, 1.72f, 0.01f, 0, 0,  0.68f, 0.045f, 0.045f, 0.005f, 0.005f, 0.14f, ice, wht);
    draw_limb( 0.24f, 1.74f, 0.01f, 0, 0, -0.62f, 0.045f, 0.045f, 0.005f, 0.005f, 0.16f, ice, wht);
    draw_joint(0.0f, 1.82f, 0.04f, 0.090f, 0.11f, 0.098f, arm, hi);
    draw_limb(0.0f, 1.86f, 0.13f, 0.04f, 0, 0, 0.08f, 0.02f, 0.085f, 0.02f, 0.025f, ice, wht);
    /* Wehender weisser Ninja-Schal im Wind */
    draw_limb(-0.06f, 1.58f, -0.24f, 1.15f + sinf(t * 4.5f) * 0.18f, sinf(t * 3.2f) * 0.25f, 0.15f, 0.045f, 0.012f, 0.065f, 0.012f, 0.34f, hi, wht);

    /* Arme (0,65 m) + Kristall-Zwillingsklingen (1,28 m) */
    draw_limb(-0.25f, 1.50f, 0.08f, -0.45f - swing * 0.7f, 0,  0.34f, 0.042f, 0.042f, 0.054f, 0.054f, 0.165f, arm, hi);
    draw_limb(-0.28f, 1.34f, 0.22f, -0.95f - swing * 0.9f, 0, -0.18f, 0.036f, 0.036f, 0.044f, 0.044f, 0.160f, suit, arm);
    draw_blade(-0.28f, 1.28f, 0.32f, 0.30f - swing * 1.1f,  0.18f, -0.38f, 1.02f, 0.045f, suit, ice, wht);

    draw_limb( 0.25f, 1.50f, 0.08f, -0.45f + swing * 0.7f, 0, -0.34f, 0.042f, 0.042f, 0.054f, 0.054f, 0.165f, arm, hi);
    draw_limb( 0.28f, 1.34f, 0.22f, -0.95f + swing * 0.9f, 0,  0.18f, 0.036f, 0.036f, 0.044f, 0.044f, 0.160f, suit, arm);
    draw_blade( 0.28f, 1.28f, 0.32f, 0.30f + swing * 1.1f, -0.18f,  0.38f, 1.02f, 0.045f, suit, ice, wht);
}

static FsParticle s_part_pool[FS_MAX_PARTICLES];
static FsBody     s_body_pool[FS_MAX_BODIES];

void fs_scenes_init(void) {
    g_time = 0.0f;
    g_particles = s_part_pool;
    g_bodies = s_body_pool;
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() - 0.5f) * 14.0f;
        g_particles[i].y = -2.0f + fs_randf() * 8.0f;
        g_particles[i].z = -2.0f - fs_randf() * 40.0f;
        g_particles[i].vx = (fs_randf() - 0.5f) * 0.45f;
        g_particles[i].vy = 0.55f + fs_randf() * 0.95f;
        g_particles[i].color = (i & 3) ? 0xFB20u : 0xFFE8u;
    }
    for (int i = 0; i != FS_MAX_BODIES; ++i) {
        g_bodies[i].vel[0] = (fs_randf() - 0.5f) * 3.8f;
        g_bodies[i].vel[1] = 1.2f + fs_randf() * 2.5f;
        g_bodies[i].vel[2] = (fs_randf() - 0.5f) * 3.8f;
        g_bodies[i].rot[0] = fs_randf() * 6.28f;
        g_bodies[i].rot[1] = fs_randf() * 6.28f;
    }
}
void fs_scenes_free(void) {}

static void step_fx(float dt) {
    if (!g_particles) fs_scenes_init();
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x += g_particles[i].vx * dt;
        g_particles[i].y += g_particles[i].vy * dt;
        if (g_particles[i].y > 6.5f) g_particles[i].y = -2.0f;
    }
}

static void draw_arena_world(int sector, float cz) {
    sceGuClearColor(0xFF1A101Cu);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(9.0f, 45.0f, 0xFF1A101Cu);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(60.0f, 16.0f / 9.0f, 0.50f, 120.00f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();

    /* Dramatische 3/4-Kino-Perspektive schraeg vor den Kaempfern (Y=1,35m Froschperspektive) */
    float orbit = sinf(g_time * 0.22f) * 1.45f;
    float cam_dist = (sector == 3) ? 7.8f : ((sector == 4) ? 6.8f : 4.6f);
    g_cam_x = sinf(orbit) * cam_dist + g_fs_ox;
    g_cam_y = ((sector == 3) ? 2.5f : 1.35f) + g_fs_oy;
    g_cam_z = cz + cosf(orbit) * cam_dist;
    ScePspFVector3 eye = { g_cam_x, g_cam_y, g_cam_z }, ctr = { 0.0f, 1.05f, cz }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);

    sceGuEnable(GU_LIGHTING); sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu); sceGuSpecular(18.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuAmbient(0xFFD0C4BCu);
    ScePspFVector3 p0 = { -1.5f, 2.5f, cz + 1.5f }, p1 = { 1.5f, 1.8f, cz - 1.5f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFFFFCC88u); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(0, 0.20f, 0.04f, 0.005f);
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFF88CCFFu); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(1, 0.20f, 0.04f, 0.005f);

    /* Leuchtender Lava-See darunter (Y = -4,5 m) */
    assets_bind_lava_veins();
    float fl = g_time * 0.14f;
    FsLitVtx *lv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (lv) {
        lv[0]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-18,-4.5f,cz-35}; lv[1]=(FsLitVtx){0,fl+8,0xFFFFFFFFu,0,1,0,-18,-4.5f,cz+18}; lv[2]=(FsLitVtx){6,fl+8,0xFFFFFFFFu,0,1,0,18,-4.5f,cz+18};
        lv[3]=(FsLitVtx){0,fl,0xFFFFFFFFu,0,1,0,-18,-4.5f,cz-35}; lv[4]=(FsLitVtx){6,fl+8,0xFFFFFFFFu,0,1,0,18,-4.5f,cz+18}; lv[5]=(FsLitVtx){6,fl,0xFFFFFFFFu,0,1,0,18,-4.5f,cz-35};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, lv);
    }

    /* Helles Steinplatten-Deck bei Y = 0,00 m */
    assets_bind_scifi_tile();
    float w = (sector == 1) ? 2.1f : 8.5f;
    FsLitVtx *fv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (fv) {
        fv[0]=(FsLitVtx){0,0,0xFFEEDDCCu,0,1,0,-w,0.00f,cz-14}; fv[1]=(FsLitVtx){0,14,0xFFCCBBAAu,0,1,0,-w,0.00f,cz+14}; fv[2]=(FsLitVtx){w*2,14,0xFFFFEEDDu,0,1,0,w,0.00f,cz+14};
        fv[3]=(FsLitVtx){0,0,0xFFEEDDCCu,0,1,0,-w,0.00f,cz-14}; fv[4]=(FsLitVtx){w*2,14,0xFFFFEEDDu,0,1,0,w,0.00f,cz+14}; fv[5]=(FsLitVtx){w*2,0,0xFFD8C8B8u,0,1,0,w,0.00f,cz-14};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, fv);
    }
    sceGuDisable(GU_TEXTURE_2D);

    /* Runen-Torboegen & Unterwelt-Saeulen */
    float seg = floorf((-cz) / 12.0f) * 12.0f;
    for (int k = 0; k != 3; ++k) {
        float az = -4.0f - seg - (float)k * 12.0f;
        draw_limb(-5.2f, 4.5f, az, 0,0,0, 0.65f, 0.65f, 0.55f, 0.55f, 4.5f, 0xFF342A3Cu, 0xFF66587Cu);
        draw_limb( 5.2f, 4.5f, az, 0,0,0, 0.65f, 0.65f, 0.55f, 0.55f, 4.5f, 0xFF2C364Cu, 0xFF556A90u);
        draw_limb( 0.0f, 9.2f, az, 0,0,1.57f, 0.55f, 0.55f, 0.55f, 0.55f, 5.4f, 0xFF3A3044u, 0xFF1866FFu);
    }
}

static void render_duel_1to1(float cz) {
    float phase = fmodf(g_time * 0.65f, 6.2831853f);
    float orbit = sinf(g_time * 0.28f) * 0.72f;
    float dist  = 0.95f + cosf(phase) * 0.42f;
    float swing = sinf(phase * 2.0f);
    float jump  = (sinf(phase) > 0.65f) ? (sinf(phase) - 0.65f) * 1.45f : 0.0f;

    float fx = -cosf(orbit) * dist, fz = cz - sinf(orbit) * dist;
    float ix =  cosf(orbit) * dist, iz = cz + sinf(orbit) * dist;

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pf = { fx, 0.0f, fz };
    sceGumTranslate(&pf); sceGumRotateY(1.57f - orbit);
    draw_fire_warrior(swing, cosf(phase));

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 pi = { ix, jump, iz };
    sceGumTranslate(&pi); sceGumRotateY(-1.57f - orbit + jump * 2.5f);
    draw_ice_warrior(g_time, -swing, -cosf(phase));

    /* Leuchtende 3D-Schwert-Trails + Clash-Schockwelle */
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    if (fabsf(swing) > 0.35f) {
        draw_slash_arc(fx + cosf(orbit) * 0.45f, 1.35f, fz + sinf(orbit) * 0.45f, -orbit, 0.35f, 0.55f, 1.35f, -0.8f, 1.8f, 0xFF1866FFu, 0xFFFFEE88u);
        draw_slash_arc(ix - cosf(orbit) * 0.45f, 1.35f + jump, iz - sinf(orbit) * 0.45f, -orbit, -0.35f, 0.55f, 1.35f, 1.2f, 1.8f, 0xFFFFEE55u, 0xFFFFFFFFu);
    }
    if (dist < 0.72f) {
        audio_synth_trigger_clash();
        float cx = (fx + ix) * 0.5f, czz = (fz + iz) * 0.5f;
        draw_slash_arc(cx, 1.35f, czz, 0, 0, 0.15f, 1.15f, 0.0f, 6.2831853f, 0xFFFFFFFFu, 0xFF44AAFFu);
    }
}

static void render_embers(void) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x555555u, 0x888888u);
    if (g_particles) {
        FsSprite2D *sp = (FsSprite2D *)sceGuGetMemory(FS_MAX_PARTICLES * 2 * sizeof(FsSprite2D));
        if (sp) {
            int n = 0;
            for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
                float dz = fmodf(g_particles[i].z - g_cam_z, 34.0f);
                if (dz > 0.0f) dz -= 34.0f;
                float z = -dz;
                if (z < 1.2f || z > 32.0f) continue;
                int sx = 240 + (int)(((g_particles[i].x - g_cam_x * 0.4f) * 240.0f) / z);
                int sy = 136 - (int)(((g_particles[i].y - g_cam_y * 0.4f) * 240.0f) / z);
                if ((sx & ~511) != 0 || (sy & ~255) != 0) continue;
                sp[n++] = (FsSprite2D){ 0,0, g_particles[i].color, (short)sx, (short)sy, 0 };
                sp[n++] = (FsSprite2D){ 0,0, g_particles[i].color, (short)(sx + 2), (short)(sy + 2), 0 };
            }
            if (n != 0) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, sp);
        }
    }
    sceGuDisable(GU_BLEND); sceGuDisable(GU_FOG); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void fs_demo_update(float dt) { g_time += dt; step_fx(dt); }
void fs_demo_render(void) { float cz = -4.5f - g_time * 0.35f; draw_arena_world(1, cz); render_duel_1to1(cz); render_embers(); }

void fs_gt1_update(float dt)  { g_time += dt; step_fx(dt); }
void fs_gt1_render(void)  { float cz = -4.5f - g_time * 0.45f; draw_arena_world(1, cz); render_duel_1to1(cz); render_embers(); }

void fs_gt2_update(float dt)  { g_time += dt; step_fx(dt); }
void fs_gt2_render(void)  {
    float cz = -4.5f - g_time * 0.40f;
    draw_arena_world(2, cz); render_duel_1to1(cz);
    /* Weiche, leuchtende Rauchschwaden seitlich hinter den Kaempfern */
    draw_slash_arc(-2.1f, 1.3f, cz - 1.2f, 0, 0, 0.0f, 1.6f, 0.0f, 6.2831853f, 0x331866FFu, 0x00000000u);
    draw_slash_arc( 2.1f, 1.3f, cz - 1.2f, 0, 0, 0.0f, 1.6f, 0.0f, 6.2831853f, 0x33FFDD77u, 0x00000000u);
    render_embers(); gu_core_apply_bloom();
}

void fs_phys_update(float dt) { g_time += dt; step_fx(dt); }
void fs_phys_render(void) {
    float cz = -4.5f - g_time * 0.25f;
    draw_arena_world(3, cz); sceGuDisable(GU_TEXTURE_2D);
    float wave = fmodf(g_time * 0.35f, 9.0f);
    for (int st = 0; st != 8; ++st) {
        float sx = -4.9f + (float)st * 1.4f, sz = cz - 2.0f - (float)(st & 1) * 2.5f;
        draw_limb(sx, 0.45f, sz, 0,0,0, 0.75f, 0.75f, 0.72f, 0.72f, 0.45f, 0xFF3A3044u, 0xFF66587Cu);
        if ((int)wave == st || (int)wave == st + 1) {
            for (int k = 0; k != 8; ++k) {
                int bi = st * 8 + k;
                float fall = fmodf(g_time * 1.5f + (float)k * 0.19f, 1.4f);
                draw_limb(sx + g_bodies[bi].vel[0] * fall * 0.5f, 2.8f - fall * 2.5f, sz + g_bodies[bi].vel[2] * fall * 0.5f,
                          fall * 4.0f, fall * 3.0f, 0, 0.22f, 0.18f, 0.05f, 0.05f, 0.24f, 0xFF2266FFu, 0xFFFFEE88u);
            }
        } else {
            draw_limb(sx, 2.35f, sz, 0, 0.2f * (float)st, 0, 0.45f, 0.36f, 0.72f, 0.42f, 1.45f, 0xFF556075u, 0xFFBBCCE8u);
            draw_joint(sx, 4.10f, sz, 0.32f, 0.38f, 0.32f, 0xFF7788AAu, 0xFFFFFFFFu);
            draw_blade(sx + 0.65f, 1.80f, sz + 0.3f, 0,0,0, 2.10f, 0.14f, 0xFF445566u, 0xFF99BBEEu, 0xFFFFFFFFu);
        }
    }
    render_embers();
}

void fs_comb_update(float dt) { g_time += dt; step_fx(dt); }
void fs_comb_render(void) { float cz = -4.5f - g_time * 0.40f; draw_arena_world(4, cz); render_duel_1to1(cz); render_embers(); gu_core_apply_bloom(); }
