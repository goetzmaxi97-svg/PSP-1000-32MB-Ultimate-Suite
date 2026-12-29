#include "scenes_firestrike.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include "audio_synth.h"
#include <pspkernel.h>
#include <pspgu.h>
#include <pspgum.h>
#include <malloc.h>
#include <math.h>
#include <string.h>

#define FS_MAX_PARTICLES 900
#define FS_MAX_BODIES    64

typedef struct {
    float u, v;
    unsigned int color;
    float nx, ny, nz;
    float x, y, z;
} FsLitVtx;

typedef struct {
    short u, v;
    unsigned short color;
    short x, y, z;
} FsSprite2D;

static VfpuParticle *g_particles = NULL;
static RigidBody *g_bodies = NULL;
static float g_time = 0.0f;
static float g_cam_x = 0.0f, g_cam_y = 1.25f, g_cam_z = 0.0f;
static float g_fs_ox = 0.0f, g_fs_oy = 0.0f;
void fs_set_cam_offset(float ox, float oy) { g_fs_ox = ox; g_fs_oy = oy; }
static unsigned int g_seed = 1337u;

static inline float fs_randf(void) {
    g_seed = g_seed * 1664525u + 1013904223u;
    return (float)((g_seed >> 8) & 0xFFFFu) * (1.0f / 65535.0f);
}

static void draw_limb16(float tx, float ty, float tz, float rx, float ry, float rz,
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
            float u = (float)i * 0.25f;
            v[i * 2 + 0] = (FsLitVtx){ u, 0.0f, ctop, ca, 0.22f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (FsLitVtx){ u, 1.0f, cbot, ca, 0.22f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
    }
    sceGumPopMatrix();
}

static void draw_joint_ball(float tx, float ty, float tz, float rx, float ry, float rz,
                            unsigned int cbot, unsigned int ctop) {
    draw_limb16(tx, ty - ry * 0.42f, tz, 0,0,0, rx * 0.55f, rz * 0.55f, rx, rz, ry * 0.52f, cbot, ctop);
    draw_limb16(tx, ty + ry * 0.42f, tz, 0,0,0, rx, rz, rx * 0.50f, rz * 0.50f, ry * 0.52f, ctop, ctop);
}

static void draw_spike(float tx, float ty, float tz, float rx, float ry, float rz,
                       float base, float len, unsigned int c_base, unsigned int c_tip) {
    draw_limb16(tx, ty, tz, rx, ry, rz, base, base, 0.002f, 0.002f, len, c_base, c_tip);
}

static void draw_katana(float tx, float ty, float tz, float rx, float ry, float rz,
                        float len, float curve, unsigned int c_hilt, unsigned int c_mid, unsigned int c_tip) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(14 * sizeof(FsLitVtx));
    if (v) {
        for (int s = 0; s != 7; ++s) {
            float f = (float)s / 6.0f;
            float y = f * len;
            float xo = f * f * curve;
            float w = 0.026f * (1.0f - f * 0.88f);
            unsigned int c = (s == 0) ? c_hilt : ((s >= 5) ? c_tip : c_mid);
            v[s * 2 + 0] = (FsLitVtx){ 0, f, c, 0, 0, 1, xo - w, y, 0.0f };
            v[s * 2 + 1] = (FsLitVtx){ 1, f, c, 0, 0, 1, xo + w, y, 0.0f };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 14, 0, v);
    }
    sceGumPopMatrix();
}
/* 1. Feuer-Krieger (1,95 m auf Ebene 2: Sohle Y = 0,00 m -> Scheitel Y = +1,95 m) */
static void draw_fire_demon(float slash) {
    unsigned int obs = 0xFF1A1722u, rock = 0xFF342636u, lava = 0xFF1866FFu, core = 0xFF99F6FFu;

    /* Hueftbecken (Y = 1.02 m) + Beine (1,02 m: Sohle 0.05 m, Unterschenkel 0.52 m, Oberschenkel 0.50 m) */
    draw_joint_ball(0.0f, 1.02f, 0.0f, 0.17f, 0.12f, 0.13f, obs, rock);
    draw_limb16(-0.14f, 0.79f,  0.06f, -0.24f, 0.08f,  0.07f, 0.078f, 0.085f, 0.105f, 0.112f, 0.25f, rock, obs);
    draw_joint_ball(-0.17f, 0.55f, 0.12f, 0.076f, 0.076f, 0.076f, obs, lava);
    draw_spike(-0.18f, 0.57f, 0.19f, -0.20f, 0, 0.18f, 0.042f, 0.12f, obs, lava);
    draw_limb16(-0.17f, 0.29f,  0.06f,  0.20f, 0.08f,  0.03f, 0.056f, 0.064f, 0.078f, 0.086f, 0.26f, obs, rock);
    draw_limb16(-0.17f, 0.025f, 0.09f,  0.0f,  0.08f,  0.0f,  0.065f, 0.115f, 0.060f, 0.095f, 0.025f, obs, rock);

    draw_limb16( 0.14f, 0.79f, -0.05f,  0.18f, 0.08f, -0.09f, 0.078f, 0.085f, 0.105f, 0.112f, 0.25f, rock, obs);
    draw_joint_ball( 0.18f, 0.55f,-0.09f, 0.076f, 0.076f, 0.076f, obs, lava);
    draw_limb16( 0.21f, 0.29f, -0.13f, -0.18f, 0.08f, -0.06f, 0.056f, 0.064f, 0.078f, 0.086f, 0.26f, obs, rock);
    draw_limb16( 0.22f, 0.025f,-0.10f,  0.0f,  0.08f,  0.0f,  0.065f, 0.115f, 0.060f, 0.095f, 0.025f, obs, rock);

    /* Taille (0,34 m) & Brust (0,46 m x 0,32 m) + Glutfugen */
    draw_limb16(0.0f, 1.20f, 0.01f, 0.08f, 0.16f, 0, 0.170f, 0.120f, 0.165f, 0.115f, 0.17f, obs, rock);
    draw_limb16(0.0f, 1.50f, 0.03f, 0.12f, 0.16f, 0, 0.165f, 0.115f, 0.230f, 0.160f, 0.21f, rock, obs);
    draw_limb16(-0.07f, 1.51f, 0.175f, 0.12f, 0.16f,  0.14f, 0.014f, 0.015f, 0.022f, 0.015f, 0.19f, lava, core);
    draw_limb16( 0.07f, 1.51f, 0.175f, 0.12f, 0.16f, -0.14f, 0.014f, 0.015f, 0.022f, 0.015f, 0.19f, lava, core);

    /* Schulterbreite 0,66 m (+0,08 m Panzerplatten) & Kopf (0,25 m hoch, Scheitel Y = +1,95 m) */
    draw_joint_ball(-0.25f, 1.66f, 0.02f, 0.085f, 0.085f, 0.085f, obs, rock);
    draw_joint_ball( 0.25f, 1.66f, 0.02f, 0.085f, 0.085f, 0.085f, obs, rock);
    draw_limb16(-0.29f, 1.70f, 0.02f, 0, 0,  0.55f, 0.095f, 0.125f, 0.045f, 0.065f, 0.09f, obs, lava);
    draw_limb16( 0.29f, 1.70f, 0.02f, 0, 0, -0.55f, 0.095f, 0.125f, 0.045f, 0.065f, 0.09f, obs, lava);
    draw_limb16(0.0f, 1.71f, 0.04f, 0.10f, 0.16f, 0, 0.075f, 0.075f, 0.070f, 0.070f, 0.05f, obs, rock);
    draw_joint_ball(0.0f, 1.83f, 0.06f, 0.095f, 0.120f, 0.100f, lava, core);
    draw_spike(-0.04f, 1.91f, 0.05f, -0.10f, 0.16f,  0.22f, 0.045f, 0.08f, obs, lava);
    draw_spike( 0.04f, 1.92f, 0.05f, -0.10f, 0.16f, -0.18f, 0.045f, 0.09f, obs, core);

    /* Arme (0,64 m) + 2x Zwillingsklingen (1,18 m) */
    draw_limb16(-0.30f, 1.52f, 0.05f, 0.10f + slash * 0.45f, 0, 0.36f, 0.052f, 0.052f, 0.068f, 0.068f, 0.165f, rock, obs);
    draw_joint_ball(-0.36f, 1.37f, 0.08f, 0.055f, 0.055f, 0.055f, obs, lava);
    draw_limb16(-0.41f, 1.23f, 0.14f, 0.32f + slash * 0.8f, 0, 0.20f, 0.048f, 0.048f, 0.058f, 0.058f, 0.155f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D);
    draw_limb16(-0.45f, 1.24f, 0.22f, -0.15f + slash, 0.15f, 0.85f, 0.022f, 0.022f, 0.022f, 0.022f, 0.12f, 0xFF181822u, rock);
    draw_limb16(-0.46f, 1.28f, 0.25f, -0.15f + slash, 0.15f, 0.85f + 1.57f, 0.025f, 0.025f, 0.015f, 0.015f, 0.09f, obs, lava);
    draw_katana(-0.47f, 1.30f, 0.26f, -0.15f + slash, 0.15f, 0.85f, 0.94f, 0.11f, 0xFF181822u, lava, core);
    assets_bind_lava_veins();

    draw_limb16( 0.30f, 1.52f, 0.06f,-0.22f - slash * 0.45f, 0,-0.34f, 0.052f, 0.052f, 0.068f, 0.068f, 0.165f, rock, obs);
    draw_joint_ball( 0.36f, 1.38f, 0.11f, 0.055f, 0.055f, 0.055f, obs, lava);
    draw_limb16( 0.39f, 1.28f, 0.22f,-0.58f - slash * 0.8f, 0.18f,-0.18f, 0.048f, 0.048f, 0.058f, 0.058f, 0.155f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D);
    draw_limb16( 0.41f, 1.22f, 0.32f, 0.05f, 0.20f, -1.45f - slash * 0.4f, 0.022f, 0.022f, 0.022f, 0.022f, 0.12f, 0xFF181822u, rock);
    draw_limb16( 0.43f, 1.22f, 0.35f, 0.05f, 0.20f, -1.45f - slash * 0.4f + 1.57f, 0.025f, 0.025f, 0.015f, 0.015f, 0.09f, obs, lava);
    draw_katana( 0.44f, 1.22f, 0.36f, 0.05f, 0.20f, -1.45f - slash * 0.4f, 0.94f, 0.11f, 0xFF181822u, lava, core);
    assets_bind_lava_veins();
}

static void draw_magma_drone(float t, float phase) {
    float bob = sinf(t * 2.8f + phase) * 0.07f;
    sceGuDisable(GU_TEXTURE_2D);
    draw_limb16(0, bob + 0.04f, 0, 0.12f, t * 0.7f + phase, 0, 0.24f, 0.18f, 0.12f, 0.09f, 0.05f, 0xFF334455u, 0xFF88AAEEu);
    draw_joint_ball(-0.08f, bob - 0.03f, 0.07f, 0.035f, 0.025f, 0.035f, 0xFFFFEEAAu, 0xFFFFFFFFu);
    draw_joint_ball( 0.08f, bob - 0.03f, 0.07f, 0.035f, 0.025f, 0.035f, 0xFFFFEEAAu, 0xFFFFFFFFu);
    for (int a = 0; a != 6; ++a) {
        float side = (a != 0 && a != 1 && a != 2) ? 1.0f : -1.0f;
        float zoff = (float)((a % 3) - 1) * 0.12f;
        draw_limb16(side * 0.28f, bob - 0.04f, zoff, 0, 0, side * 0.85f, 0.015f, 0.015f, 0.004f, 0.004f, 0.20f, 0xFF556677u, 0xFFFFEEAAu);
    }
}

/* 2. Eis-Krieger (1,92 m auf Ebene 2: Sohle Y = 0,00 m -> Scheitel Y = +1,92 m) */
static void draw_ice_assassin(float t, float guard) {
    unsigned int suit_blk = 0xFF221C16u, chr_mid = 0xFF5E544Cu, chr_hi = 0xFFD0C4B8u, band_wht = 0xFFFFF8DCu, blade_bl = 0xFFFFEE55u;

    draw_joint_ball(0.0f, 1.04f, 0.01f, 0.145f, 0.100f, 0.100f, suit_blk, chr_mid);
    draw_limb16(-0.15f, 0.79f,  0.05f, -0.14f, 0,  0.22f, 0.062f, 0.066f, 0.080f, 0.084f, 0.26f, chr_mid, chr_hi);
    draw_limb16(-0.17f, 0.79f,  0.11f, -0.14f, 0,  0.22f, 0.014f, 0.01f, 0.018f, 0.01f, 0.25f, band_wht, 0xFFFFFFFFu);
    draw_joint_ball(-0.21f, 0.54f, 0.08f, 0.062f, 0.062f, 0.062f, chr_mid, chr_hi);
    draw_limb16(-0.24f, 0.27f,  0.04f,  0.14f, 0,  0.08f, 0.044f, 0.048f, 0.060f, 0.064f, 0.26f, suit_blk, chr_mid);

    draw_limb16( 0.15f, 0.79f, -0.04f,  0.14f, 0, -0.22f, 0.062f, 0.066f, 0.080f, 0.084f, 0.26f, chr_mid, chr_hi);
    draw_limb16( 0.17f, 0.79f,  0.03f,  0.14f, 0, -0.22f, 0.014f, 0.01f, 0.018f, 0.01f, 0.25f, band_wht, 0xFFFFFFFFu);
    draw_joint_ball( 0.21f, 0.54f,-0.06f, 0.062f, 0.062f, 0.062f, chr_mid, chr_hi);
    draw_limb16( 0.24f, 0.27f, -0.03f, -0.14f, 0, -0.08f, 0.044f, 0.048f, 0.060f, 0.064f, 0.26f, suit_blk, chr_mid);
    draw_limb16(-0.25f, 0.020f, 0.07f, 0, 0, 0, 0.055f, 0.105f, 0.050f, 0.085f, 0.020f, suit_blk, chr_hi);
    draw_limb16( 0.25f, 0.020f,-0.01f, 0, 0, 0, 0.055f, 0.105f, 0.050f, 0.085f, 0.020f, suit_blk, chr_hi);

    draw_limb16(0.0f, 1.21f, 0.01f, 0.06f, -0.16f, 0, 0.150f, 0.095f, 0.145f, 0.090f, 0.16f, suit_blk, chr_mid);
    draw_limb16(0.0f, 1.48f, 0.02f, 0.09f, -0.16f, 0, 0.145f, 0.090f, 0.200f, 0.125f, 0.19f, chr_mid, chr_hi);
    draw_limb16(-0.055f, 1.48f, 0.135f, 0.09f, -0.16f,  0.18f, 0.016f, 0.01f, 0.024f, 0.01f, 0.18f, band_wht, 0xFFFFFFFFu);
    draw_limb16( 0.055f, 1.48f, 0.135f, 0.09f, -0.16f, -0.18f, 0.016f, 0.01f, 0.024f, 0.01f, 0.18f, band_wht, 0xFFFFFFFFu);

    draw_joint_ball(-0.21f, 1.63f, 0.02f, 0.068f, 0.068f, 0.068f, chr_mid, chr_hi);
    draw_joint_ball( 0.21f, 1.63f, 0.02f, 0.068f, 0.068f, 0.068f, chr_mid, chr_hi);
    draw_spike(-0.24f, 1.71f, 0.01f, 0, 0,  0.72f, 0.042f, 0.16f, blade_bl, 0xFFFFFFFFu);
    draw_spike( 0.24f, 1.73f, 0.01f, 0, 0, -0.62f, 0.042f, 0.19f, blade_bl, 0xFFFFFFFFu);

    draw_limb16(0.0f, 1.70f, 0.03f, 0, -0.16f, 0, 0.055f, 0.055f, 0.050f, 0.050f, 0.06f, suit_blk, chr_mid);
    draw_joint_ball(0.0f, 1.82f, 0.04f, 0.088f, 0.110f, 0.096f, chr_mid, chr_hi);
    draw_limb16(0.0f, 1.86f, 0.13f, 0.04f, -0.16f, 0, 0.078f, 0.02f, 0.084f, 0.02f, 0.024f, band_wht, 0xFFFFFFFFu);
    draw_limb16(-0.08f, 1.70f, -0.10f, 0.35f + sinf(t * 3.0f) * 0.08f, 0, 0.22f, 0.014f, 0.014f, 0.028f, 0.028f, 0.22f, suit_blk, band_wht);

    float pulse = 0.02f * sinf(t * 5.0f);
    draw_limb16(-0.25f, 1.51f, 0.08f, -0.45f, 0.18f,  0.38f, 0.042f, 0.042f, 0.054f, 0.054f, 0.165f, chr_mid, chr_hi);
    draw_joint_ball(-0.29f, 1.38f, 0.15f, 0.044f, 0.044f, 0.044f, suit_blk, chr_hi);
    draw_limb16(-0.20f, 1.47f, 0.25f, -1.15f, 0.32f, -0.32f, 0.035f, 0.035f, 0.042f, 0.042f, 0.160f, suit_blk, chr_mid);

    draw_limb16( 0.25f, 1.51f, 0.09f, -0.45f,-0.18f, -0.38f, 0.042f, 0.042f, 0.054f, 0.054f, 0.165f, chr_mid, chr_hi);
    draw_joint_ball( 0.29f, 1.38f, 0.16f, 0.044f, 0.044f, 0.044f, suit_blk, chr_hi);
    draw_limb16( 0.20f, 1.47f, 0.26f, -1.15f,-0.32f,  0.32f, 0.035f, 0.035f, 0.042f, 0.042f, 0.160f, suit_blk, chr_mid);

    sceGuDisable(GU_TEXTURE_2D);
    draw_katana(-0.28f, 1.48f + pulse, 0.30f, -0.22f, -0.15f, -0.58f - guard * 0.3f, 1.28f, 0.015f, blade_bl, 0xFFFFFFFFu, 0xFFFFFFFFu);
    draw_katana( 0.28f, 1.42f - pulse, 0.28f, -0.18f,  0.15f,  0.62f + guard * 0.3f, 1.28f, -0.015f, blade_bl, 0xFFFFFFFFu, 0xFFFFFFFFu);
}

void fs_scenes_init(void) {
    g_time = 0.0f; g_seed = 1337u;
    if (!g_particles) g_particles = (VfpuParticle *)memalign(16, FS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (!g_bodies)    g_bodies    = (RigidBody *)memalign(16, FS_MAX_BODIES * sizeof(RigidBody));
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() * 2.0f - 1.0f) * 2.8f;
        g_particles[i].y = 0.1f + fs_randf() * 3.8f;
        g_particles[i].z = -2.0f - fs_randf() * 90.0f;
        g_particles[i].vx = (fs_randf() - 0.5f) * 0.45f;
        g_particles[i].vy = 0.65f + fs_randf() * 1.15f;
        g_particles[i].vz = (fs_randf() - 0.5f) * 0.45f;
        g_particles[i].color = (i & 1) ? 0x033Fu : 0x05BFu;
    }
    for (int i = 0; i != FS_MAX_BODIES; ++i) {
        g_bodies[i].pos[0] = ((i % 8) - 3.5f) * 0.52f;
        g_bodies[i].pos[1] = -0.8f + ((i / 8) % 8) * 0.36f;
        g_bodies[i].pos[2] = -3.0f - (i / 64) * 0.65f;
        g_bodies[i].vel[0] = (fs_randf() - 0.5f) * 2.2f;
        g_bodies[i].vel[1] = fs_randf() * 1.8f;
        g_bodies[i].vel[2] = (fs_randf() - 0.5f) * 2.2f;
        g_bodies[i].rot[0] = g_bodies[i].rot[1] = g_bodies[i].rot[2] = 0.0f;
        g_bodies[i].ang_vel[0] = 1.8f; g_bodies[i].ang_vel[1] = 2.4f; g_bodies[i].ang_vel[2] = 1.3f;
        g_bodies[i].active = 1;
    }
}

void fs_scenes_free(void) {
    if (g_particles) { free(g_particles); g_particles = NULL; }
    if (g_bodies)    { free(g_bodies);    g_bodies = NULL; }
}

static void step_particles(float dt) {
    if (!g_particles) return;
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x += g_particles[i].vx * dt;
        g_particles[i].y += g_particles[i].vy * dt;
        g_particles[i].z += g_particles[i].vz * dt;
        if ((int)(g_particles[i].y * 10.0f) == 24) g_particles[i].y = 0.1f;
    }
}

static void step_bodies(int count, float dt) {
    if (!g_bodies) return;
    for (int i = 0; i != count; ++i) {
        g_bodies[i].vel[1] -= 4.5f * dt;
        g_bodies[i].pos[0] += g_bodies[i].vel[0] * dt;
        g_bodies[i].pos[1] += g_bodies[i].vel[1] * dt;
        g_bodies[i].pos[2] += g_bodies[i].vel[2] * dt;
        g_bodies[i].rot[0] += g_bodies[i].ang_vel[0] * dt;
        g_bodies[i].rot[1] += g_bodies[i].ang_vel[1] * dt;
        if ((int)(g_bodies[i].pos[1] * 10.0f) == -15) { g_bodies[i].pos[1] = -1.45f; g_bodies[i].vel[1] = 1.6f; }
        if ((int)(g_bodies[i].pos[1] * 10.0f) ==  22) { g_bodies[i].pos[1] =  2.20f; g_bodies[i].vel[1] = -1.2f; }
        if ((int)(fabsf(g_bodies[i].pos[0]) * 10.0f) == 36) g_bodies[i].vel[0] = -g_bodies[i].vel[0];
    }
}
static void setup_4_hardware_lights(float t) {
    sceGuEnable(GU_LIGHTING);
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu);
    sceGuSpecular(18.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuEnable(GU_LIGHT2); sceGuEnable(GU_LIGHT3);
    sceGuAmbient(0xFF4A4A5Cu);

    ScePspFVector3 p0 = { -1.5f + sinf(t * 3.0f) * 0.25f, 0.5f, -3.5f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFF1877FFu); sceGuLightColor(0, GU_SPECULAR, 0xFF99EEFFu);
    sceGuLightAtt(0, 0.45f, 0.10f, 0.02f);

    ScePspFVector3 p1 = { 1.5f - sinf(t * 2.7f) * 0.25f, 0.6f, -3.5f };
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFEE99u); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu);
    sceGuLightAtt(1, 0.45f, 0.10f, 0.02f);

    ScePspFVector3 p2 = { 1.8f, 3.2f, -6.0f }, d2 = { -0.2f, -1.0f, 0.3f };
    sceGuLight(2, GU_SPOTLIGHT, GU_DIFFUSE, &p2); sceGuLightSpot(2, &d2, 5.0f, 0.7f);
    sceGuLightColor(2, GU_DIFFUSE, 0xFFDDEEFFu); sceGuLightAtt(2, 0.4f, 0.08f, 0.02f);

    ScePspFVector3 p3 = { 0.0f, -1.4f, -4.5f };
    sceGuLight(3, GU_POINTLIGHT, GU_DIFFUSE, &p3);
    sceGuLightColor(3, GU_DIFFUSE, 0xFF1866FFu); sceGuLightAtt(3, 0.5f, 0.12f, 0.03f);
}

static void draw_disc(float cx, float cy, float cz, float r, unsigned int cc, unsigned int ce) {
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(26 * sizeof(FsLitVtx));
    if (!v) return;
    v[0] = (FsLitVtx){ 0.5f, 0.5f, cc, 0,0,1, cx, cy, cz };
    for (int i = 0; i != 25; ++i) {
        float a = (float)i * (6.2831853f / 24.0f);
        v[i + 1] = (FsLitVtx){ 0.5f, 0.5f, ce, 0,0,1, cx + cosf(a) * r, cy + sinf(a) * r, cz };
    }
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
}

/* Offene 360-Grad Vulkan-Schlucht (kein grauer Kasten! Gluehender Lava-Fluss + gezackte Basalt-Klippen) */
typedef struct { float t, dx, dy, dry, dslash, ax, ay, ary, aguide, clash; } FsKeyframe;
static void sample_fight_kf(float tm, FsKeyframe *out);

/* 4-Ebenen Unterwelt (Y=-20m Lava, Y=-9m Felsvorspruenge, Y=0m Kampf-Ebene, Y=+18m geschlossene Tempeldecke) */
static void draw_underworld_planes(float march_z) {
    sceGuDisable(GU_TEXTURE_2D);
    /* Ebene 3: Geschlossene Tempeldecke & Decken-Stalaktiten (Y = +14,0 m bis +24,0 m -> kein offener Himmel!) */
    FsLitVtx *ceil_v = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (ceil_v) {
        ceil_v[0]=(FsLitVtx){0,0,0xFF342A3Cu,0,-1,0,-24.0f,18.0f,march_z-55.0f};
        ceil_v[1]=(FsLitVtx){0,0,0xFF0E0B14u,0,-1,0,-24.0f,18.0f,march_z+15.0f};
        ceil_v[2]=(FsLitVtx){0,0,0xFF342A3Cu,0,-1,0, 24.0f,18.0f,march_z+15.0f};
        ceil_v[3]=(FsLitVtx){0,0,0xFF342A3Cu,0,-1,0,-24.0f,18.0f,march_z-55.0f};
        ceil_v[4]=(FsLitVtx){0,0,0xFF342A3Cu,0,-1,0, 24.0f,18.0f,march_z+15.0f};
        ceil_v[5]=(FsLitVtx){0,0,0xFF1C1624u,0,-1,0, 24.0f,18.0f,march_z-55.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, ceil_v);
    }

    /* Ebene 0: Lava-Abgrund bei Y = -20,00 m (Breite 32,0 m -> X = -16,00 m bis +16,00 m) */
    assets_bind_lava_veins();
    float flow = g_time * 0.12f;
    FsLitVtx *lava_v = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (lava_v) {
        lava_v[0]=(FsLitVtx){0.0f, flow,      0xFFFFFFFFu,0,1,0,-16.0f,-5.5f,march_z-55.0f};
        lava_v[1]=(FsLitVtx){0.0f, flow+8.0f, 0xFFFFFFFFu,0,1,0,-16.0f,-5.5f,march_z+15.0f};
        lava_v[2]=(FsLitVtx){4.0f, flow+8.0f, 0xFFFFFFFFu,0,1,0, 16.0f,-5.5f,march_z+15.0f};
        lava_v[3]=(FsLitVtx){0.0f, flow,      0xFFFFFFFFu,0,1,0,-16.0f,-5.5f,march_z-55.0f};
        lava_v[4]=(FsLitVtx){4.0f, flow+8.0f, 0xFFFFFFFFu,0,1,0, 16.0f,-5.5f,march_z+15.0f};
        lava_v[5]=(FsLitVtx){4.0f, flow,      0xFFFFFFFFu,0,1,0, 16.0f,-5.5f,march_z-55.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, lava_v);
    }
    sceGuDisable(GU_TEXTURE_2D);

    /* Ebene 1 (Y = -9,00 m Felsvorspruenge), Felswaende (X = +-15,00 m) & Ebene 3 (Obere Tempelboegen Y = +14..+22 m) */
    float seg = floorf((-march_z) * 0.0754f) * 13.25f;
    for (int k = 0; k != 4; ++k) {
        float az = -6.0f - seg - (float)k * 13.25f;
        /* Felswaende links & rechts (Abstand zur Mitte 15,00 m -> 30,0 m Schluchtbreite) */
        draw_limb16(-15.0f, -1.0f, az, 0,0,0, 3.2f, 4.5f, 2.8f, 4.0f, 19.0f, 0xFF342A3Cu, 0xFF564664u);
        draw_limb16( 15.0f, -1.0f, az, 0,0,0, 3.2f, 4.5f, 2.8f, 4.0f, 19.0f, 0xFF2C364Cu, 0xFF4C5E80u);
        /* Ebene 1: Untere Felsvorspruenge bei Y = -9,00 m */
        draw_limb16(-8.5f, -9.0f, az - 3.0f, 0,0,0, 4.5f, 3.5f, 3.8f, 3.0f, 2.5f, 0xFF3A3044u, 0xFF2E2638u);
        draw_limb16( 8.5f, -9.0f, az - 3.0f, 0,0,0, 4.5f, 3.5f, 3.8f, 3.0f, 2.5f, 0xFF181E2Au, 0xFF2E3A4Eu);
        /* Ebene 3: Obere Tempelboegen & Decken-Stalaktiten (Y = +14,00 m bis +24,00 m) */
        draw_limb16(-6.5f, 15.5f, az, 0,0,-0.85f, 0.85f, 0.85f, 0.65f, 0.65f, 6.5f, 0xFF1A1422u, 0xFF322840u);
        draw_limb16( 6.5f, 15.5f, az, 0,0, 0.85f, 0.85f, 0.85f, 0.65f, 0.65f, 6.5f, 0xFF1A1E2Cu, 0xFF323E54u);
        draw_spike(-3.5f, 16.5f, az - 2.0f, 3.14f,0,0, 0.55f, 2.4f, 0xFF1A1422u, 0xFF1866FFu);
        draw_spike( 3.5f, 16.5f, az - 2.0f, 3.14f,0,0, 0.55f, 2.4f, 0xFF1A1E2Cu, 0xFF66CCFFu);
    }
}

static void setup_3d_camera(float cam_x, float cam_y, float cam_z, float look_x, float look_y, float look_z) {
    sceGuClearColor(0xFF0E0B14u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(8.0f, 42.0f, 0xFF1A0E18u);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    /* Exakte PSP-Optik: FOV = 62.0 deg, Near = 0.50 m, Far = 120.00 m (maximale 16-Bit Z-Buffer-Praezision!) */
    sceGumPerspective(62.0f, 16.0f / 9.0f, 0.50f, 120.00f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    FsKeyframe shk; sample_fight_kf(g_time * 0.42f, &shk);
    float imp = (shk.clash > 0.70f) ? (sinf(g_time * 90.0f) * 0.06f * shk.clash) : 0.0f;
    g_cam_x = cam_x; g_cam_y = cam_y; g_cam_z = cam_z;
    ScePspFVector3 eye = { cam_x + g_fs_ox + imp, cam_y + g_fs_oy + imp * 0.6f, cam_z }, center = { look_x, look_y, look_z }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &center, &up);
}

/* Sektor A (Graphics Test 1): 26,50 m freitragende Steinbruecke, 3,80 m Laufflaeche, 2,40x2,40 m Pfeiler (13,25 m Abstand) */
static void draw_sector_a_bridge(float march_z) {
    draw_underworld_planes(march_z);
    assets_bind_scifi_tile();
    float z_near = march_z + 13.25f, z_far = march_z - 13.25f; /* 26,50 m Brueckenlaenge */
    FsLitVtx *bv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (bv) {
        /* 3,80 m Laufflaeche (-1.90..+1.90 m), 1,20 x 0,95 m Steinplatten-Raster */
        bv[0]=(FsLitVtx){0.0f,  0.0f, 0xFFEEDDCCu,0,1,0,-1.90f,0.00f,z_far};
        bv[1]=(FsLitVtx){0.0f, 28.0f, 0xFFFFEEDDu,0,1,0,-1.90f,0.00f,z_near};
        bv[2]=(FsLitVtx){3.2f, 28.0f, 0xFFEEDDCCu,0,1,0, 1.90f,0.00f,z_near};
        bv[3]=(FsLitVtx){0.0f,  0.0f, 0xFFEEDDCCu,0,1,0,-1.90f,0.00f,z_far};
        bv[4]=(FsLitVtx){3.2f, 28.0f, 0xFFEEDDCCu,0,1,0, 1.90f,0.00f,z_near};
        bv[5]=(FsLitVtx){3.2f,  0.0f, 0xFFFFEEDDu,0,1,0, 1.90f,0.00f,z_far};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, bv);
    }
    sceGuDisable(GU_TEXTURE_2D);

    /* 1,40 m dicker Brueckenbogen-Unterzug + 2 Hauptpfeiler (2,40 x 2,40 m) im 13,25 m Abstand bis Ebene 0 (Y = -20 m) */
    draw_limb16(0.0f, -0.78f, march_z, 1.57f, 0, 0, 2.05f, 0.70f, 2.05f, 0.70f, 13.25f, 0xFF1A1620u, 0xFF2E2838u);
    for (int p = 0; p != 2; ++p) {
        float pz = march_z + 6.625f - (float)p * 13.25f;
        draw_limb16(0.0f, -10.0f, pz, 0, 0.785f, 0, 1.70f, 1.70f, 1.70f, 1.70f, 10.0f, 0xFF3A3044u, 0xFF66587Cu);
    }
    /* Bruestung & zerstoerte Steinbloecke (0,45 m bis 0,85 m hoch) */
    for (int b = 0; b != 7; ++b) {
        float bz = z_near - 2.0f - (float)b * 3.8f;
        float bh = (b & 1) ? 0.42f : 0.24f;
        draw_limb16(-1.95f, bh, bz, 0, 0.15f * (float)b, 0, 0.16f, 0.45f, 0.14f, 0.40f, bh, 0xFF26202Eu, 0xFF423A4Eu);
        draw_limb16( 1.95f, bh, bz, 0,-0.15f * (float)b, 0, 0.16f, 0.45f, 0.14f, 0.40f, bh, 0xFF26202Eu, 0xFF423A4Eu);
    }
}

/* Sektor B (Graphics Test 2): Rauch- & Saeulenhalle (18,00 m breit, 24,00 m lang, 13,50 m Deckenhoche, 2x3 Saeulen D=1,65 m) */
static void draw_sector_b_hall(float march_z) {
    draw_underworld_planes(march_z);
    assets_bind_scifi_tile();
    /* Hallenboden 18,00 m breit (-9..+9 m) x 24,00 m lang bei Y = 0,00 m + Decke bei Y = +13,50 m */
    FsLitVtx *hv = (FsLitVtx *)sceGuGetMemory(12 * sizeof(FsLitVtx));
    if (hv) {
        hv[0]=(FsLitVtx){0,0,0xFFD8C8B8u,0,1,0,-9.0f,0.00f,march_z-12.0f}; hv[1]=(FsLitVtx){0,12,0xFFB8A898u,0,1,0,-9.0f,0.00f,march_z+12.0f}; hv[2]=(FsLitVtx){9,12,0xFFD8C8B8u,0,1,0,9.0f,0.00f,march_z+12.0f};
        hv[3]=(FsLitVtx){0,0,0xFFD8C8B8u,0,1,0,-9.0f,0.00f,march_z-12.0f}; hv[4]=(FsLitVtx){9,12,0xFFD8C8B8u,0,1,0,9.0f,0.00f,march_z+12.0f}; hv[5]=(FsLitVtx){9, 0,0xFFEEDDCCu,0,1,0,9.0f,0.00f,march_z-12.0f};
        hv[6]=(FsLitVtx){0,0,0xFF241E2Cu,0,-1,0,-9.0f,13.50f,march_z-12.0f}; hv[7]=(FsLitVtx){0,8,0xFF1A1620u,0,-1,0,-9.0f,13.50f,march_z+12.0f}; hv[8]=(FsLitVtx){6,8,0xFF241E2Cu,0,-1,0,9.0f,13.50f,march_z+12.0f};
        hv[9]=(FsLitVtx){0,0,0xFF241E2Cu,0,-1,0,-9.0f,13.50f,march_z-12.0f}; hv[10]=(FsLitVtx){6,8,0xFF241E2Cu,0,-1,0,9.0f,13.50f,march_z+12.0f}; hv[11]=(FsLitVtx){6,0,0xFF2E2638u,0,-1,0,9.0f,13.50f,march_z-12.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, hv);
    }
    sceGuDisable(GU_TEXTURE_2D);

    /* 2 Reihen a 3 Tragsaeulen: Durchmesser 1,65 m (r=0,825 m), Reihenabstand 11,00 m (X = +-5,50 m), Laengsabstand 7,50 m */
    for (int c = 0; c != 3; ++c) {
        float cz = march_z + 7.50f - (float)c * 7.50f;
        draw_limb16(-5.50f, 6.75f, cz, 0,0,0, 0.825f, 0.825f, 0.825f, 0.825f, 6.75f, 0xFF4C4060u, 0xFF786690u);
        draw_limb16( 5.50f, 6.75f, cz, 0,0,0, 0.825f, 0.825f, 0.825f, 0.825f, 6.75f, 0xFF4C4060u, 0xFF786690u);
    }
}

/* Sektor C (Physics Test: 22,00 x 16,00 m Hauptplattform bei Y=0 + gestaffelte Hintergrund-Inseln bei -15..-45 m) */
static void draw_sector_c_gallery(float march_z) {
    draw_underworld_planes(march_z);
    assets_bind_scifi_tile();
    FsLitVtx *pv = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (pv) {
        pv[0]=(FsLitVtx){0,0,0xFFD8C8B8u,0,1,0,-11.0f,0.00f,march_z-8.0f};
        pv[1]=(FsLitVtx){0,8,0xFFB8A898u,0,1,0,-11.0f,0.00f,march_z+8.0f};
        pv[2]=(FsLitVtx){11,8,0xFFD8C8B8u,0,1,0, 11.0f,0.00f,march_z+8.0f};
        pv[3]=(FsLitVtx){0,0,0xFFD8C8B8u,0,1,0,-11.0f,0.00f,march_z-8.0f};
        pv[4]=(FsLitVtx){11,8,0xFFD8C8B8u,0,1,0, 11.0f,0.00f,march_z+8.0f};
        pv[5]=(FsLitVtx){11,0,0xFFEEDDCCu,0,1,0, 11.0f,0.00f,march_z-8.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, pv);
    }
    sceGuDisable(GU_TEXTURE_2D);
    draw_limb16(0.0f, -10.0f, march_z, 0,0,0, 11.0f, 8.0f, 11.0f, 8.0f, 10.0f, 0xFF16121Cu, 0xFF282234u);
    /* Gestaffelte Hintergrund-Plattforminseln im Abstand 15 m, 30 m & 45 m */
    for (int bg = 1; bg != 4; ++bg) {
        float bz = march_z - (float)bg * 15.0f;
        float bx = (bg & 1) ? -5.5f : 5.5f;
        draw_limb16(bx, -9.5f, bz, 0, 0.3f * (float)bg, 0, 5.5f, 4.5f, 5.5f, 4.5f, 10.0f, 0xFF342A3Cu, 0xFF241E2Eu);
    }
}

/* Sektor D (Combined Test: Ovale Steininsel 16,00 m breit x 19,00 m tief bei Y=0 + erhoehter Statuen-Ring Y=+1,50 m bei 10,5 m) */
static void draw_sector_d_arena(float march_z) {
    draw_underworld_planes(march_z);
    assets_bind_scifi_tile();
    draw_limb16(0.0f, -10.0f, march_z, 0,0,0, 8.0f, 9.5f, 8.0f, 9.5f, 10.0f, 0xFF3A3044u, 0xFFD8C8B8u);
    sceGuDisable(GU_TEXTURE_2D);
    /* Erhoehter Ring (Y = +1,50 m) 10,50 m hinter dem Kampfzentrum mit 5 Hintergrund-Statuen (4,50 m hoch) */
    draw_limb16(0.0f, 0.75f, march_z - 10.50f, 0,0,0, 9.5f, 2.2f, 9.5f, 2.2f, 0.75f, 0xFF221C2Cu, 0xFF3A3248u);
    for (int rs = -2; rs != 3; ++rs) {
        float rx = (float)rs * 3.4f, rz = march_z - 10.50f;
        draw_limb16(rx, 1.95f, rz, 0,0,0, 0.80f, 0.80f, 0.76f, 0.76f, 0.45f, 0xFF282834u, 0xFF48485Au);
        draw_limb16(rx, 3.60f, rz, 0, 0.2f * (float)rs, 0, 0.45f, 0.36f, 0.72f, 0.42f, 1.20f, 0xFF556075u, 0xFF99AACCu);
        draw_spike(rx, 5.40f, rz, 0,0,0, 0.38f, 0.60f, 0xFF8899BBu, 0xFFFFFFFFu);
    }
}

static const FsKeyframe g_fs_kf[8] = {
    {  0.00f, -1.18f, 0.00f,  0.65f,  0.00f,  1.18f, 0.00f, -0.65f,  0.00f, 0.0f },
    {  2.20f, -0.78f, 0.04f,  0.55f, -0.35f,  0.82f, 0.02f, -0.55f,  0.20f, 0.0f },
    {  4.10f, -0.36f, 0.14f,  0.35f,  0.80f,  0.38f, 0.04f, -0.35f,  0.45f, 1.0f },
    {  5.80f, -0.55f, 0.02f,  0.45f,  0.15f,  0.48f, 0.28f,  2.60f, -0.45f, 0.2f },
    {  7.60f, -0.38f, 0.08f,  0.25f, -0.70f,  0.35f, 0.05f,  5.95f,  0.55f, 1.0f },
    {  9.40f, -0.72f, 0.18f,  0.35f,  0.35f,  0.72f, 0.16f,  6.28f, -0.25f, 0.2f },
    { 10.60f, -1.12f, 0.00f,  0.65f,  0.00f,  1.12f, 0.00f,  6.28f,  0.00f, 0.0f },
    { 11.50f, -1.18f, 0.00f,  0.65f,  0.00f,  1.18f, 0.00f,  6.28f,  0.00f, 0.0f }
};

static void sample_fight_kf(float tm, FsKeyframe *out) {
    float cyc = fmodf(tm, 11.50f);
    int idx = (int)(cyc * 0.608f);
    if (idx != 0 && idx != 1 && idx != 2 && idx != 3 && idx != 4 && idx != 5) idx = 6;
    const FsKeyframe *a = &g_fs_kf[idx];
    const FsKeyframe *b = &g_fs_kf[idx + 1];
    float span = b->t - a->t;
    float f = (span != 0.0f) ? (cyc - a->t) / span : 0.0f;
    f = f - floorf(f);
    float s = f * f * (3.0f - 2.0f * f);
    out->dx     = a->dx     + (b->dx     - a->dx)     * s;
    out->dy     = a->dy     + (b->dy     - a->dy)     * s;
    out->dry    = a->dry    + (b->dry    - a->dry)    * s;
    out->dslash = a->dslash + (b->dslash - a->dslash) * s;
    out->ax     = a->ax     + (b->ax     - a->ax)     * s;
    out->ay     = a->ay     + (b->ay     - a->ay)     * s;
    out->ary    = a->ary    + (b->ary    - a->ary)    * s;
    out->aguide = a->aguide + (b->aguide - a->aguide) * s;
    out->clash  = a->clash  + (b->clash  - a->clash)  * s;
}

static void render_showdown(float dist_scale, float march_z) {
    FsKeyframe kf;
    sample_fight_kf(g_time * 0.42f, &kf);
    float sc = dist_scale * 0.82f;
    float dz = march_z + sinf(g_time * 0.55f) * 0.22f;
    float az = march_z - sinf(g_time * 0.55f) * 0.22f;

    assets_bind_lava_veins();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_l = { kf.dx * sc, kf.dy, dz };
    sceGumTranslate(&p_l); sceGumRotateY(kf.dry);
    draw_fire_demon(kf.dslash);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d1 = { kf.dx * sc - 0.95f, 2.15f + sinf(g_time * 2.2f) * 0.08f, dz - 0.9f };
    sceGumTranslate(&p_d1); draw_magma_drone(g_time, 0.0f);

    sceGuDisable(GU_TEXTURE_2D);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_r = { kf.ax * sc, kf.ay, az };
    sceGumTranslate(&p_r); sceGumRotateY(kf.ary);
    draw_ice_assassin(g_time * 0.65f, kf.aguide);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d2 = { kf.ax * sc + 0.95f, 2.15f + cosf(g_time * 2.0f) * 0.08f, az - 1.0f };
    sceGumTranslate(&p_d2); draw_magma_drone(g_time, 2.1f);

    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_disc(kf.dx * sc, 0.01f, dz, 0.58f, 0xFF060508u, 0xFF141218u);
    draw_disc(kf.ax * sc, 0.01f, az, 0.54f, 0xFF060508u, 0xFF141218u);
    sceGuEnable(GU_LIGHTING);

    if ((int)(kf.clash * 10.0f) != 0) {
        if ((int)(kf.clash * 10.0f) == 9) audio_synth_trigger_clash();
        sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
        sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xBBBBBBu, 0xBBBBBBu);
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        float cx = (kf.dx + kf.ax) * 0.5f * sc, cy = 1.35f + (kf.dy + kf.ay) * 0.5f;
        draw_katana(cx - 0.35f * kf.clash, cy - 0.35f * kf.clash, march_z + 0.25f, 0, 0, -0.78f, 0.98f * kf.clash, 0.0f, 0x001866FFu, 0xFFFFFFFFu, 0x001866FFu);
        draw_katana(cx + 0.35f * kf.clash, cy - 0.35f * kf.clash, march_z + 0.25f, 0, 0,  0.78f, 0.98f * kf.clash, 0.0f, 0x00FFDD66u, 0xFFFFFFFFu, 0x00FFDD66u);
        for (int spk = 0; spk != 8; ++spk) {
            float ang = -1.2f + (float)spk * 0.34f;
            float dist = 0.25f + fmodf(g_time * 3.5f + (float)spk * 0.17f, 0.75f);
            draw_spike(cx + sinf(ang) * dist, cy + cosf(ang) * dist * 0.8f, march_z + 0.28f, 0, 0, -ang, 0.015f, 0.09f, 0xFF1866FFu, 0xFFFFFFFFu);
        }
        sceGuDisable(GU_BLEND); sceGuEnable(GU_LIGHTING);
    }
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    sceGuEnable(GU_TEXTURE_2D);
}

static void render_particles(int count) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x444444u, 0x888888u);
    if (g_particles) {
        FsSprite2D *sp = (FsSprite2D *)sceGuGetMemory(count * 2 * sizeof(FsSprite2D));
        if (sp) {
            int n = 0;
            for (int i = 0; i != count; ++i) {
                float dz = fmodf(g_particles[i].z - g_cam_z, 36.0f);
                if (dz > 0.0f) dz -= 36.0f;
                float z = -dz;
                if (z < 1.0f || z > 35.0f) continue;
                int sx = 240 + (int)(((g_particles[i].x - g_cam_x) * 240.0f) / z);
                int sy = 136 - (int)(((g_particles[i].y - g_cam_y) * 240.0f) / z);
                if ((sx & ~511) != 0 || (sy & ~255) != 0) continue;
                sp[n++] = (FsSprite2D){ 0, 0, g_particles[i].color, (short)sx, (short)sy, 0 };
                sp[n++] = (FsSprite2D){ 0, 0, g_particles[i].color, (short)(sx + 2), (short)(sy + 2), 0 };
            }
            if (n != 0) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, sp);
        }
    }
    sceGuDisable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void fs_demo_update(float dt) { g_time += dt; step_particles(dt); }
void fs_demo_render(void) {
    /* Demo: Sektor A Bruecke + Nahkampf-Kamera (4,20 m Abstand, Y = 1,25 m Froschperspektive auf Y = 1,05 m Torso) */
    float march_z = -4.3f - g_time * 0.42f;
    float drift_x = sinf(g_time * 0.14f) * 0.65f;
    setup_3d_camera(drift_x, 1.25f, march_z + 4.95f, drift_x * 0.2f, 1.05f, march_z);
    setup_4_hardware_lights(g_time * 0.6f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_sector_a_bridge(march_z); render_showdown(1.00f, march_z); render_particles(450);
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_FOG);
}

void fs_gt1_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt1_render(void) {
    /* Sektor A (GT1): 26,50 m Steinbruecke, Kamera 4,50 m Abstand, Y = 1,15 m (untersichtige Froschperspektive) */
    float march_z = -4.3f - g_time * 0.55f;
    float drift_x = sinf(g_time * 0.18f) * 0.85f;
    setup_3d_camera(drift_x, 1.15f, march_z + 5.10f, drift_x * 0.2f, 1.00f, march_z);
    setup_4_hardware_lights(g_time * 0.8f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_sector_a_bridge(march_z); render_showdown(1.00f, march_z); render_particles(450);
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_FOG);
}

void fs_gt2_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt2_render(void) {
    /* Sektor B (GT2): 18x24x13,5 m Saeulenhalle, Nahkampf 3,60 m Abstand, Y = 1,20 m + 2 Rauchzonen (D=5,50 m, Y=0,20..3,40 m) */
    float march_z = -4.3f - g_time * 0.35f;
    float drift_x = sinf(g_time * 0.22f) * 0.70f;
    setup_3d_camera(drift_x, 1.20f, march_z + 4.40f, 0.0f, 1.05f, march_z);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_sector_b_hall(march_z); render_showdown(0.85f, march_z);
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x555555u, 0x888888u);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    for (int sm = 0; sm != 6; ++sm) {
        float ox = ((sm & 1) ? 2.15f : -2.15f) + sinf(g_time * 0.8f + (float)sm) * 0.35f;
        float oy = 0.75f + (float)(sm / 2) * 0.65f;
        float oz = march_z - 0.65f - (float)(sm % 3) * 0.45f;
        unsigned int sc = (sm & 1) ? 0x26FFDD77u : 0x261866FFu;
        draw_disc(ox, oy, oz, 1.35f, sc, 0x00000000u);
    }
    sceGuDisable(GU_BLEND); sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_TEXTURE_2D);
    render_particles(500);
    gu_core_apply_bloom();
}

void fs_phys_update(float dt) { g_time += dt; step_bodies(64, dt); }
void fs_phys_render(void) {
    /* Sektor C (Physics): 8 Waechter-Statuen (Sockel 1,60x1,60x0,90 m, Figur 3,60 m -> 4,50 m Gesamthoehe, Schulter 1,45 m) */
    float march_z = -4.3f - g_time * 0.30f;
    setup_3d_camera(sinf(g_time * 0.16f) * 1.10f, 2.40f, march_z + 7.50f, 0.0f, 1.80f, march_z - 1.0f);
    setup_4_hardware_lights(g_time * 0.7f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_sector_c_gallery(march_z); sceGuDisable(GU_TEXTURE_2D);
    float phase = fmodf(g_time * 0.28f, 10.0f);
    for (int st = 0; st != 8; ++st) {
        float sx = -5.25f + (float)st * 1.50f, sz = march_z - 1.0f - (float)(st & 1) * 2.80f;
        /* Sockel: 1,60 m x 1,60 m (rx=0,80 m), 0,90 m Hoehe (Y = 0,00..0,90 m) */
        draw_limb16(sx, 0.45f, sz, 0,0,0, 0.80f, 0.80f, 0.78f, 0.78f, 0.45f, 0xFF282834u, 0xFF48485Au);
        if ((int)phase == st || (int)phase == st + 1) {
            if (g_bodies) {
                for (int k = 0; k != 8; ++k) {
                    int bi = st * 8 + k;
                    float fall = fmodf(g_time * 1.4f + (float)k * 0.21f, 1.6f);
                    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
                    ScePspFVector3 bp = { sx + g_bodies[bi].vel[0] * fall * 0.65f, 2.8f - fall * 2.65f, sz + g_bodies[bi].vel[2] * fall * 0.65f };
                    sceGumTranslate(&bp); sceGumRotateXYZ((ScePspFVector3 *)&g_bodies[bi].rot[0]);
                    draw_spike(0, 0, 0, 0,0,0, 0.22f, 0.45f, (k & 1) ? 0xFF2266FFu : 0xFFFFCC55u, 0xFFFFFFFFu); /* 0,25..0,65 m Fragmente */
                }
            }
        } else {
            /* Figur darauf: 3,60 m Hoehe (Y = 0,90..4,50 m -> Gesamthoehe 4,50 m), Schulterbreite 1,45 m (rx=0,725 m) */
            draw_limb16(sx, 2.35f, sz, 0, g_time * 0.2f + (float)st, 0, 0.45f, 0.36f, 0.725f, 0.42f, 1.45f, 0xFF556075u, 0xFF99AACCu);
            draw_spike(sx, 4.15f, sz, 0, 0, 0, 0.38f, 0.70f, 0xFF8899BBu, 0xFFFFFFFFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_FOG);
}

void fs_comb_update(float dt) { g_time += dt; step_particles(dt); step_bodies(48, dt); }
void fs_comb_render(void) {
    /* Sektor D (Combined): Uebersichts-Schwenk 11,00 m Abstand, Kamerahoehe 3,40 m ueber der 16x19 m Steininsel */
    float march_z = -4.3f - g_time * 0.45f;
    float drift_x = sinf(g_time * 0.16f) * 2.20f;
    setup_3d_camera(drift_x, 3.40f, march_z + 11.00f, 0.0f, 1.20f, march_z - 1.5f);
    setup_4_hardware_lights(g_time * 0.9f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_sector_d_arena(march_z); render_showdown(1.00f, march_z); render_particles(500);
    gu_core_apply_bloom();
}
