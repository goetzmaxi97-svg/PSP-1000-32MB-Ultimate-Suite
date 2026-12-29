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
static void draw_fire_demon(float slash) {
    unsigned int obs = 0xFF1A1722u, rock = 0xFF342636u, lava = 0xFF1866FFu, core = 0xFF99F6FFu;
    draw_joint_ball(0.0f, -0.34f, 0.0f, 0.17f, 0.13f, 0.13f, obs, rock);
    draw_joint_ball(-0.14f, -0.38f, 0.04f, 0.09f, 0.09f, 0.09f, obs, rock);
    draw_limb16(-0.17f, -0.58f,  0.11f, -0.35f, 0.10f,  0.10f, 0.075f, 0.085f, 0.105f, 0.115f, 0.24f, rock, obs);
    draw_joint_ball(-0.20f, -0.78f, 0.19f, 0.08f, 0.08f, 0.08f, obs, lava);
    draw_spike(-0.22f, -0.76f, 0.26f, -0.25f, 0, 0.25f, 0.045f, 0.13f, obs, lava);
    draw_limb16(-0.19f, -1.04f,  0.11f,  0.30f, 0.10f,  0.05f, 0.055f, 0.065f, 0.080f, 0.090f, 0.27f, obs, rock);

    draw_joint_ball( 0.14f, -0.38f,-0.03f, 0.09f, 0.09f, 0.09f, obs, rock);
    draw_limb16( 0.18f, -0.58f, -0.09f,  0.22f, 0.10f, -0.14f, 0.075f, 0.085f, 0.105f, 0.115f, 0.24f, rock, obs);
    draw_joint_ball( 0.22f, -0.78f,-0.14f, 0.08f, 0.08f, 0.08f, obs, lava);
    draw_limb16( 0.26f, -1.04f, -0.19f, -0.22f, 0.10f, -0.10f, 0.055f, 0.065f, 0.080f, 0.090f, 0.27f, obs, rock);

    draw_limb16(0.0f, -0.15f, 0.01f, 0.10f, 0.20f, 0, 0.15f, 0.11f, 0.14f, 0.10f, 0.19f, obs, rock);
    draw_limb16(0.0f,  0.16f, 0.04f, 0.15f, 0.20f, 0, 0.14f, 0.10f, 0.24f, 0.16f, 0.24f, rock, obs);
    draw_limb16(0.0f,  0.15f, 0.18f, 0.15f, 0.20f, 0, 0.03f, 0.02f, 0.08f, 0.025f, 0.22f, lava, core);

    draw_joint_ball(-0.25f, 0.34f, 0.03f, 0.10f, 0.10f, 0.10f, obs, rock);
    draw_joint_ball( 0.25f, 0.34f, 0.03f, 0.10f, 0.10f, 0.10f, obs, rock);
    draw_spike(-0.30f, 0.44f, 0.01f, 0, 0,  0.75f, 0.06f, 0.21f, obs, lava);
    draw_spike(-0.22f, 0.50f,-0.04f, 0, 0,  0.42f, 0.055f, 0.22f, rock, core);
    draw_spike( 0.30f, 0.44f, 0.01f, 0, 0, -0.75f, 0.06f, 0.21f, obs, lava);
    draw_spike( 0.22f, 0.50f,-0.04f, 0, 0, -0.42f, 0.055f, 0.22f, rock, core);

    draw_limb16(0.0f, 0.42f, 0.06f, 0.12f, 0.20f, 0, 0.085f, 0.085f, 0.08f, 0.08f, 0.09f, obs, rock);
    draw_joint_ball(0.0f, 0.58f, 0.09f, 0.10f, 0.13f, 0.11f, lava, core);
    draw_spike(0.0f, 0.78f, 0.06f,-0.15f, 0.20f, 0.0f, 0.09f, 0.20f, obs, core);

    draw_limb16(-0.32f, 0.22f, 0.05f, 0.10f + slash * 0.5f, 0, 0.52f, 0.055f, 0.055f, 0.075f, 0.075f, 0.16f, rock, obs);
    draw_joint_ball(-0.40f, 0.10f, 0.08f, 0.06f, 0.06f, 0.06f, obs, lava);
    draw_limb16(-0.46f, -0.02f, 0.14f, 0.35f + slash, 0, 0.25f, 0.045f, 0.045f, 0.055f, 0.055f, 0.16f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D);
    draw_katana(-0.50f, -0.14f, 0.20f, 0.25f + slash, 0.15f, 2.75f, 0.88f, 0.13f, 0xFF181822u, lava, core);
    assets_bind_lava_veins();

    draw_limb16( 0.32f, 0.22f, 0.06f,-0.25f - slash * 0.5f, 0,-0.48f, 0.055f, 0.055f, 0.075f, 0.075f, 0.16f, rock, obs);
    draw_joint_ball( 0.39f, 0.11f, 0.11f, 0.06f, 0.06f, 0.06f, obs, lava);
    draw_limb16( 0.42f, 0.04f, 0.22f,-0.65f - slash, 0.20f,-0.22f, 0.045f, 0.045f, 0.055f, 0.055f, 0.16f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D);
    draw_katana( 0.44f, -0.02f, 0.34f, 0.05f, 0.20f, -1.45f - slash * 0.4f, 0.92f, 0.12f, 0xFF181822u, lava, core);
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

static void draw_ice_assassin(float t, float guard) {
    unsigned int suit_blk = 0xFF221C16u, chr_mid = 0xFF5E544Cu, chr_hi = 0xFFD0C4B8u, band_wht = 0xFFFFF8DCu, blade_bl = 0xFFFFEE55u;
    /* Geschlossenes Hueftbecken + anatomische Beine ohne Knick-Luecke */
    draw_joint_ball(0.0f, -0.35f, 0.01f, 0.145f, 0.105f, 0.105f, suit_blk, chr_mid);

    draw_joint_ball(-0.11f, -0.39f, 0.02f, 0.082f, 0.082f, 0.082f, chr_mid, chr_hi);
    draw_limb16(-0.17f, -0.58f,  0.05f, -0.14f, 0,  0.26f, 0.068f, 0.072f, 0.086f, 0.090f, 0.23f, chr_mid, chr_hi);
    draw_limb16(-0.19f, -0.58f,  0.12f, -0.14f, 0,  0.26f, 0.015f, 0.01f, 0.020f, 0.01f, 0.22f, band_wht, 0xFFFFFFFFu);
    draw_joint_ball(-0.23f, -0.78f, 0.08f, 0.068f, 0.068f, 0.068f, chr_mid, chr_hi);
    draw_limb16(-0.26f, -1.03f,  0.04f,  0.14f, 0,  0.10f, 0.048f, 0.052f, 0.066f, 0.070f, 0.26f, suit_blk, chr_mid);

    draw_joint_ball( 0.11f, -0.39f,-0.02f, 0.082f, 0.082f, 0.082f, chr_mid, chr_hi);
    draw_limb16( 0.17f, -0.58f, -0.04f,  0.14f, 0, -0.26f, 0.068f, 0.072f, 0.086f, 0.090f, 0.23f, chr_mid, chr_hi);
    draw_limb16( 0.19f, -0.58f,  0.03f,  0.14f, 0, -0.26f, 0.015f, 0.01f, 0.020f, 0.01f, 0.22f, band_wht, 0xFFFFFFFFu);
    draw_joint_ball( 0.23f, -0.78f,-0.06f, 0.068f, 0.068f, 0.068f, chr_mid, chr_hi);
    draw_limb16( 0.26f, -1.03f, -0.03f, -0.14f, 0, -0.10f, 0.048f, 0.052f, 0.066f, 0.070f, 0.26f, suit_blk, chr_mid);

    /* Schlanke Taille, Chrom-Torso & V-Energiebaender */
    draw_limb16(0.0f, -0.18f, 0.01f, 0.06f, -0.20f, 0, 0.125f, 0.09f, 0.105f, 0.08f, 0.17f, suit_blk, chr_mid);
    draw_limb16(0.0f,  0.10f, 0.02f, 0.10f, -0.20f, 0, 0.105f, 0.08f, 0.185f, 0.125f, 0.21f, chr_mid, chr_hi);
    draw_limb16(-0.055f, 0.10f, 0.135f, 0.10f, -0.20f,  0.18f, 0.018f, 0.01f, 0.028f, 0.01f, 0.20f, band_wht, 0xFFFFFFFFu);
    draw_limb16( 0.055f, 0.10f, 0.135f, 0.10f, -0.20f, -0.18f, 0.018f, 0.01f, 0.028f, 0.01f, 0.20f, band_wht, 0xFFFFFFFFu);

    /* Schultern, Hals, Chrom-Kopf mit Stirnband & Zopf */
    draw_joint_ball(-0.19f, 0.26f, 0.03f, 0.072f, 0.072f, 0.072f, chr_mid, chr_hi);
    draw_joint_ball( 0.19f, 0.26f, 0.03f, 0.072f, 0.072f, 0.072f, chr_mid, chr_hi);
    draw_limb16(0.0f, 0.35f, 0.04f, 0, -0.20f, 0, 0.058f, 0.058f, 0.052f, 0.052f, 0.08f, suit_blk, chr_mid);
    draw_joint_ball(0.0f, 0.50f, 0.05f, 0.092f, 0.122f, 0.102f, chr_mid, chr_hi);
    draw_limb16(0.0f, 0.54f, 0.14f, 0.04f, -0.20f, 0, 0.082f, 0.02f, 0.088f, 0.02f, 0.026f, band_wht, 0xFFFFFFFFu);
    draw_limb16(-0.08f, 0.36f, -0.10f, 0.35f + sinf(t * 3.0f) * 0.08f, 0, 0.22f, 0.014f, 0.014f, 0.030f, 0.030f, 0.24f, suit_blk, band_wht);

    /* Arme & gekreuzte eisblaue Licht-Tonfas */
    float pulse = 0.02f * sinf(t * 5.0f);
    draw_limb16(-0.23f, 0.16f, 0.08f, -0.45f, 0.20f,  0.42f, 0.044f, 0.044f, 0.058f, 0.058f, 0.14f, chr_mid, chr_hi);
    draw_joint_ball(-0.27f, 0.06f, 0.15f, 0.046f, 0.046f, 0.046f, suit_blk, chr_hi);
    draw_limb16(-0.18f, 0.14f, 0.24f, -1.15f, 0.35f, -0.35f, 0.036f, 0.036f, 0.044f, 0.044f, 0.14f, suit_blk, chr_mid);

    draw_limb16( 0.23f, 0.16f, 0.09f, -0.45f,-0.20f, -0.42f, 0.044f, 0.044f, 0.058f, 0.058f, 0.14f, chr_mid, chr_hi);
    draw_joint_ball( 0.27f, 0.06f, 0.16f, 0.046f, 0.046f, 0.046f, suit_blk, chr_hi);
    draw_limb16( 0.18f, 0.14f, 0.25f, -1.15f,-0.35f,  0.35f, 0.036f, 0.036f, 0.044f, 0.044f, 0.14f, suit_blk, chr_mid);

    sceGuDisable(GU_TEXTURE_2D);
    draw_katana(-0.34f, 0.22f + pulse, 0.30f,  0.04f, -0.12f, -1.42f - guard * 0.4f, 0.78f, 0.02f, blade_bl, 0xFFFFFFFFu, 0xFFFFFFFFu);
    draw_katana( 0.34f, 0.14f - pulse, 0.27f, -0.04f,  0.12f,  1.45f + guard * 0.4f, 0.74f, -0.02f, blade_bl, 0xFFFFFFFFu, 0xFFFFFFFFu);
}

void fs_scenes_init(void) {
    g_time = 0.0f; g_seed = 1337u;
    if (!g_particles) g_particles = (VfpuParticle *)memalign(16, FS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (!g_bodies)    g_bodies    = (RigidBody *)memalign(16, FS_MAX_BODIES * sizeof(RigidBody));
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() * 2.0f - 1.0f) * 2.8f;
        g_particles[i].y = -1.5f + fs_randf() * 3.1f;
        g_particles[i].z = -2.2f - fs_randf() * 5.2f;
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
        if ((int)(g_particles[i].y * 10.0f) == 24) g_particles[i].y = -1.5f;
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
static void draw_cave_hall(int bridge_mode) {
    sceGuDisable(GU_TEXTURE_2D);
    /* 1. Runder 360-Grad-Horizont-Ring (Tiefschwarz oben -> Glut-Orange am Horizont) */
    draw_limb16(0.0f, 1.8f, -4.5f, 0,0,0, 14.5f, 14.5f, 14.5f, 14.5f, 3.6f, 0xFF142866u, 0xFF0A0810u);

    /* 2. Fliessender, texturierter Magma-Fluss unter der Bruecke + Basalt-Ufer */
    assets_bind_lava_veins();
    float flow = g_time * 0.14f;
    FsLitVtx *vl = (FsLitVtx *)sceGuGetMemory(6 * sizeof(FsLitVtx));
    if (vl) {
        unsigned int lc = bridge_mode ? 0xFFFFFFFFu : 0xFFCCDDEEu;
        vl[0]=(FsLitVtx){0.0f, flow,      lc, 0,1,0, -2.1f, -1.72f, -15.0f};
        vl[1]=(FsLitVtx){0.0f, flow+3.5f, lc, 0,1,0, -2.1f, -1.72f,   2.0f};
        vl[2]=(FsLitVtx){2.0f, flow+3.5f, lc, 0,1,0,  2.1f, -1.72f,   2.0f};
        vl[3]=(FsLitVtx){0.0f, flow,      lc, 0,1,0, -2.1f, -1.72f, -15.0f};
        vl[4]=(FsLitVtx){2.0f, flow+3.5f, lc, 0,1,0,  2.1f, -1.72f,   2.0f};
        vl[5]=(FsLitVtx){2.0f, flow,      lc, 0,1,0,  2.1f, -1.72f, -15.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, vl);
    }
    sceGuDisable(GU_TEXTURE_2D);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(12 * sizeof(FsLitVtx));
    if (v) {
        v[0]=(FsLitVtx){0,0,0xFF141218u,0,1,0,-12.0f,-1.65f,-15.0f}; v[1]=(FsLitVtx){0,0,0xFF141218u,0,1,0,-12.0f,-1.65f,2.0f}; v[2]=(FsLitVtx){0,0,0xFF281818u,0,1,0,-2.0f,-1.68f,2.0f};
        v[3]=(FsLitVtx){0,0,0xFF141218u,0,1,0,-12.0f,-1.65f,-15.0f}; v[4]=(FsLitVtx){0,0,0xFF281818u,0,1,0,-2.0f,-1.68f,2.0f}; v[5]=(FsLitVtx){0,0,0xFF281818u,0,1,0,-2.0f,-1.68f,-15.0f};
        v[6]=(FsLitVtx){0,0,0xFF201824u,0,1,0,  2.0f,-1.68f,-15.0f}; v[7]=(FsLitVtx){0,0,0xFF201824u,0,1,0, 2.0f,-1.68f,2.0f}; v[8]=(FsLitVtx){0,0,0xFF141822u,0,1,0,12.0f,-1.65f,2.0f};
        v[9]=(FsLitVtx){0,0,0xFF201824u,0,1,0,  2.0f,-1.68f,-15.0f}; v[10]=(FsLitVtx){0,0,0xFF141822u,0,1,0,12.0f,-1.65f,2.0f}; v[11]=(FsLitVtx){0,0,0xFF141822u,0,1,0,12.0f,-1.65f,-15.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, v);
    }

    /* 3. Vollmond + steinerne Felsboegen & Basalt-Klippen */
    draw_disc(3.2f, 2.1f, -13.5f, 0.72f, 0xFFFFFFFFu, 0xFFFFEECCu);
    draw_limb16(-4.2f, 2.4f, -10.5f, 0, 0, -0.75f, 0.35f, 0.35f, 0.25f, 0.25f, 3.2f, 0xFF18141Eu, 0xFF2A202Cu);
    draw_limb16( 4.2f, 2.4f, -10.5f, 0, 0,  0.75f, 0.35f, 0.35f, 0.25f, 0.25f, 3.2f, 0xFF181C28u, 0xFF2C384Cu);
    draw_spike(-7.2f, -1.2f, -9.5f, 0.1f,0, -0.25f, 1.15f, 2.2f, 0xFF100E14u, 0xFF221A26u);
    draw_spike(-8.2f, -1.2f, -6.5f,-0.1f,0, -0.35f, 1.25f, 2.6f, 0xFF100E14u, 0xFF1E1822u);
    draw_spike( 7.2f, -1.2f, -9.8f, 0.1f,0,  0.25f, 1.15f, 2.3f, 0xFF121620u, 0xFF242E3Eu);
    draw_spike( 8.2f, -1.2f, -6.8f,-0.1f,0,  0.35f, 1.25f, 2.7f, 0xFF121620u, 0xFF202A38u);

    if (bridge_mode) {
        /* Massive Stein-Bogenbruecke mit Pfeilern bis in die Lava, Bruestung & gluehenden Rissen */
        FsLitVtx *bv1 = (FsLitVtx *)sceGuGetMemory(24 * sizeof(FsLitVtx));
        if (bv1) {
            int bi = 0;
            for (int s = -5; s != 6; ++s) {
                float x = (float)s * 0.52f, ay = -1.28f - (float)(s * s) * 0.015f;
                bv1[bi++] = (FsLitVtx){ 0,0, 0xFF342C3Cu, 0,1,0, x, ay, -3.45f };
                bv1[bi++] = (FsLitVtx){ 0,1, 0xFF221C28u, 0,1,0, x, ay, -5.15f };
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, bi, 0, bv1);
        }
        /* Steinpfeiler & Bruestungszacken */
        for (int p = -2; p != 3; ++p) {
            float px = (float)p * 1.15f, py = -1.32f - (float)(p * p) * 0.04f;
            draw_limb16(px, py - 0.35f, -3.50f, 0,0,0, 0.16f, 0.14f, 0.18f, 0.16f, 0.36f, 0xFF1A1620u, 0xFF3A3244u);
            draw_limb16(px, py - 0.35f, -5.10f, 0,0,0, 0.16f, 0.14f, 0.18f, 0.16f, 0.36f, 0xFF1A1620u, 0xFF3A3244u);
            draw_spike(px, py + 0.14f, -3.50f, 0,0,0, 0.10f, 0.18f, 0xFF282230u, 0xFF1866FFu);
            draw_spike(px, py + 0.14f, -5.10f, 0,0,0, 0.10f, 0.18f, 0xFF282230u, 0xFF1866FFu);
        }
        /* Gluehende Lava-Risse auf der Brueckenfahrbahn */
        FsLitVtx *bv2 = (FsLitVtx *)sceGuGetMemory(12 * sizeof(FsLitVtx));
        if (bv2) {
            bv2[0]=(FsLitVtx){0,0,0xFF1866FFu,0,1,0,-1.8f,-1.27f,-4.25f}; bv2[1]=(FsLitVtx){0,0,0xFFFFEE88u,0,1,0,0.0f,-1.26f,-4.32f}; bv2[2]=(FsLitVtx){0,0,0xFF1866FFu,0,1,0,1.8f,-1.27f,-4.25f};
            bv2[3]=(FsLitVtx){0,0,0xFF1866FFu,0,1,0,-1.8f,-1.27f,-4.25f}; bv2[4]=(FsLitVtx){0,0,0xFF1866FFu,0,1,0,1.8f,-1.27f,-4.25f}; bv2[5]=(FsLitVtx){0,0,0xFFFFEE88u,0,1,0,0.0f,-1.26f,-4.20f};
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, bv2);
        }
    }
    sceGuEnable(GU_TEXTURE_2D);
}

typedef struct { float t, dx, dy, dry, dslash, ax, ay, ary, aguide, clash; } FsKeyframe;
static void sample_fight_kf(float tm, FsKeyframe *out);
static void setup_3d_camera(float cam_x, float cam_y, float cam_z, float look_z) {
    sceGuClearColor(0xFF0A0810u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 480.0f / 272.0f, 0.5f, 40.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    FsKeyframe shk; sample_fight_kf(g_time * 1.15f, &shk); float imp = (shk.clash > 0.65f) ? (sinf(g_time * 95.0f) * 0.07f * shk.clash) : 0.0f;
    ScePspFVector3 eye = { cam_x + imp, cam_y + imp * 0.7f, cam_z }, center = { imp * 0.5f, -0.05f, look_z }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &center, &up);
}


static const FsKeyframe g_fs_kf[8] = {
    { 0.00f, -1.25f, 0.00f,  0.45f,  0.00f,  1.25f, 0.00f, -0.45f,  0.00f, 0.0f },
    { 0.85f, -0.55f, 0.28f,  0.30f, -0.65f,  0.95f, 0.05f, -0.35f,  0.25f, 0.0f },
    { 1.45f, -0.32f, 0.02f,  0.20f,  0.85f,  0.36f, 0.00f, -0.25f,  0.45f, 1.0f },
    { 2.10f, -0.65f, 0.00f,  0.40f,  0.20f,  0.55f, 0.42f,  2.80f, -0.55f, 0.2f },
    { 2.75f, -0.42f, 0.12f,  0.15f, -0.75f,  0.34f, 0.08f,  6.05f,  0.65f, 1.0f },
    { 3.35f, -0.85f, 0.35f, -0.20f,  0.55f,  0.80f, 0.30f,  6.28f, -0.30f, 0.3f },
    { 4.00f, -1.25f, 0.00f,  0.45f,  0.00f,  1.25f, 0.00f,  6.28f,  0.00f, 0.0f },
    { 4.50f, -1.25f, 0.00f,  0.45f,  0.00f,  1.25f, 0.00f,  6.28f,  0.00f, 0.0f }
};

static void sample_fight_kf(float tm, FsKeyframe *out) {
    float cyc = fmodf(tm, 4.50f);
    int idx = (int)(cyc * 1.55f);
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

static void render_showdown(float dist_scale, float rot_offset) {
    FsKeyframe kf;
    sample_fight_kf(g_time * 1.15f, &kf);
    float sc = dist_scale * 0.80f;

    assets_bind_lava_veins();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_l = { kf.dx * sc, kf.dy, -4.3f };
    sceGumTranslate(&p_l); sceGumRotateY(kf.dry + rot_offset * 0.20f);
    draw_fire_demon(kf.dslash);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d1 = { kf.dx * sc - 0.85f, 1.48f + sinf(g_time * 3.1f) * 0.10f, -5.2f };
    sceGumTranslate(&p_d1); draw_magma_drone(g_time, 0.0f);

    sceGuDisable(GU_TEXTURE_2D);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_r = { kf.ax * sc, kf.ay, -4.3f };
    sceGumTranslate(&p_r); sceGumRotateY(kf.ary - rot_offset * 0.20f);
    draw_ice_assassin(g_time, kf.aguide);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d2 = { kf.ax * sc + 0.85f, 1.48f + cosf(g_time * 2.8f) * 0.10f, -5.4f };
    sceGumTranslate(&p_d2); draw_magma_drone(g_time, 2.1f);

    /* Energie-Leuchtspuren (Sword Trails) beim Schlagabtausch */
    if ((int)(fabsf(kf.dslash) * 10.0f) != 0) {
        sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
        sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x888888u, 0x888888u);
        FsLitVtx *tr = (FsLitVtx *)sceGuGetMemory(12 * sizeof(FsLitVtx));
        if (tr) {
            float fx = kf.dx * sc + 0.35f, fy = kf.dy + 0.15f;
            tr[0]=(FsLitVtx){0,0,0xFF1866FFu,0,0,1,fx,fy+0.45f,-4.15f}; tr[1]=(FsLitVtx){0,0,0x001833AAu,0,0,1,fx-0.65f,fy+0.65f,-4.35f}; tr[2]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,fx+0.35f,fy-0.15f,-4.05f};
            tr[3]=(FsLitVtx){0,0,0xFF1866FFu,0,0,1,fx,fy+0.45f,-4.15f}; tr[4]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,fx+0.35f,fy-0.15f,-4.05f}; tr[5]=(FsLitVtx){0,0,0x001833AAu,0,0,1,fx-0.45f,fy-0.45f,-4.35f};
            float ax = kf.ax * sc - 0.35f, ay = kf.ay + 0.18f;
            tr[6]=(FsLitVtx){0,0,0xFFFFEE88u,0,0,1,ax,ay+0.40f,-4.15f}; tr[7]=(FsLitVtx){0,0,0x00886622u,0,0,1,ax+0.65f,ay+0.60f,-4.35f}; tr[8]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,ax-0.35f,ay-0.15f,-4.05f};
            tr[9]=(FsLitVtx){0,0,0xFFFFEE88u,0,0,1,ax,ay+0.40f,-4.15f}; tr[10]=(FsLitVtx){0,0,0xFFFFFFFFu,0,0,1,ax-0.35f,ay-0.15f,-4.05f}; tr[11]=(FsLitVtx){0,0,0x00886622u,0,0,1,ax+0.45f,ay-0.40f,-4.35f};
            sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, tr);
        }
        sceGuDisable(GU_BLEND); sceGuEnable(GU_LIGHTING);
    }

    /* Dynamische Bodenschatten unter beiden Kaempfern */
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_disc(kf.dx * sc, -1.62f, -4.3f, 0.58f, 0xFF060508u, 0xFF141218u);
    draw_disc(kf.ax * sc, -1.62f, -4.3f, 0.54f, 0xFF060508u, 0xFF141218u);
    sceGuEnable(GU_LIGHTING);

    if ((int)(kf.clash * 10.0f) != 0) {
        if ((int)(kf.clash * 10.0f) == 9) audio_synth_trigger_clash();
        sceGuDisable(GU_LIGHTING); sceGuDisable(GU_TEXTURE_2D);
        sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0xBBBBBBu, 0xBBBBBBu);
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        float cx = (kf.dx + kf.ax) * 0.5f * sc, cy = 0.18f + (kf.dy + kf.ay) * 0.5f;
        draw_katana(cx - 0.35f * kf.clash, cy - 0.35f * kf.clash, -4.02f, 0, 0, -0.78f, 0.98f * kf.clash, 0.0f, 0x001866FFu, 0xFFFFFFFFu, 0x001866FFu);
        draw_katana(cx + 0.35f * kf.clash, cy - 0.35f * kf.clash, -4.02f, 0, 0,  0.78f, 0.98f * kf.clash, 0.0f, 0x00FFDD66u, 0xFFFFFFFFu, 0x00FFDD66u);
        for (int spk = 0; spk != 8; ++spk) {
            float ang = -1.2f + (float)spk * 0.34f;
            float dist = 0.25f + fmodf(g_time * 4.5f + (float)spk * 0.17f, 0.75f);
            draw_spike(cx + sinf(ang) * dist, cy + cosf(ang) * dist * 0.8f, -4.0f, 0, 0, -ang, 0.015f, 0.09f, 0xFF1866FFu, 0xFFFFFFFFu);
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
                float z = -g_particles[i].z;
                int sx = 240 + (int)((g_particles[i].x * 230.0f) / z);
                int sy = 136 - (int)((g_particles[i].y * 230.0f) / z);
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
    float fly = cosf(g_time * 0.14f);
    setup_3d_camera(sinf(g_time * 0.35f) * 1.95f, 0.45f + fly * 0.45f, -0.4f - fly * 1.35f, -4.3f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); render_showdown(1.30f, sinf(g_time * 0.4f) * 0.3f); render_particles(450);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt1_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt1_render(void) {
    setup_3d_camera(cosf(g_time * 0.65f) * 2.15f, -0.35f + sinf(g_time * 0.45f) * 0.35f, -1.1f + sinf(g_time * 0.65f) * 1.15f, -4.3f);
    setup_4_hardware_lights(g_time * 1.4f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(1); render_showdown(1.20f, g_time * 0.45f); render_particles(450);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt2_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt2_render(void) {
    setup_3d_camera(sinf(g_time * 0.85f) * 1.35f, 0.25f + cosf(g_time * 0.55f) * 0.25f, -2.05f + sinf(g_time * 0.4f) * 0.45f, -4.3f);
    setup_4_hardware_lights(g_time * 1.8f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); render_showdown(1.05f, -g_time * 0.55f);
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x555555u, 0x888888u);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    for (int sm = 0; sm != 6; ++sm) {
        float ox = ((sm & 1) ? 0.65f : -0.65f) + sinf(g_time * 1.4f + (float)sm) * 0.35f;
        float oy = -0.35f + (float)(sm / 2) * 0.48f + cosf(g_time * 1.1f + (float)sm) * 0.18f;
        float oz = -4.15f - (float)(sm % 3) * 0.22f;
        unsigned int sc = (sm & 1) ? 0x55FFDD77u : 0x551866FFu;
        draw_disc(ox, oy, oz, 0.95f + (float)(sm & 1) * 0.25f, sc, 0x00000000u);
    }
    sceGuDisable(GU_BLEND); sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_TEXTURE_2D);
    render_particles(500);
    gu_core_apply_bloom();
}

void fs_phys_update(float dt) { g_time += dt; step_bodies(64, dt); }
void fs_phys_render(void) {
    setup_3d_camera(sinf(g_time * 0.32f) * 1.45f, 0.35f, -0.35f, -4.6f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); sceGuDisable(GU_TEXTURE_2D);
    float phase = fmodf(g_time * 0.35f, 7.0f);
    for (int st = 0; st != 6; ++st) {
        float sx = -2.25f + (float)st * 0.90f, sz = -4.6f - (float)(st & 1) * 0.85f;
        draw_limb16(sx, -1.35f, sz, 0,0,0, 0.26f, 0.26f, 0.22f, 0.22f, 0.30f, 0xFF282834u, 0xFF48485Au);
        if ((int)phase != 0 && (int)phase - st != -1 && (int)phase - st != -2 && (int)phase - st != -3 && (int)phase - st != -4 && (int)phase - st != -5) {
            if (g_bodies) {
                for (int k = 0; k != 10; ++k) {
                    int bi = st * 10 + k;
                    float fall = fmodf(g_time * 1.8f + (float)k * 0.21f, 1.4f);
                    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
                    ScePspFVector3 bp = { sx + g_bodies[bi].vel[0] * fall * 0.45f, 0.4f - fall * 1.35f, sz + g_bodies[bi].vel[2] * fall * 0.45f };
                    sceGumTranslate(&bp); sceGumRotateXYZ((ScePspFVector3 *)&g_bodies[bi].rot[0]);
                    draw_spike(0, 0, 0, 0,0,0, 0.06f, 0.13f, (k & 1) ? 0xFF2266FFu : 0xFFFFCC55u, 0xFFFFFFFFu);
                }
            }
        } else {
            draw_limb16(sx, -0.55f, sz, 0, g_time * 0.2f + (float)st, 0, 0.18f, 0.14f, 0.22f, 0.16f, 0.50f, 0xFF556075u, 0xFF99AACCu);
            draw_spike(sx, 0.15f, sz, 0, 0, 0, 0.16f, 0.38f, 0xFF8899BBu, 0xFFFFFFFFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D); sceGuDisable(GU_LIGHTING);
}

void fs_comb_update(float dt) { g_time += dt; step_particles(dt); step_bodies(48, dt); }
void fs_comb_render(void) {
    setup_3d_camera(sinf(g_time * 0.48f) * 2.35f, 0.42f + sinf(g_time * 0.3f) * 0.35f, -0.65f + cosf(g_time * 0.48f) * 1.15f, -4.3f);
    setup_4_hardware_lights(g_time * 1.5f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(1); render_showdown(1.10f, g_time * 0.5f); render_particles(500);
    gu_core_apply_bloom();
}
