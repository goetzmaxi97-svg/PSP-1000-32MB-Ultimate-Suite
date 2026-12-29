#include "scenes_firestrike.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include <pspkernel.h>
#include <pspgu.h>
#include <pspgum.h>
#include <malloc.h>
#include <math.h>
#include <string.h>

#define FS_MAX_PARTICLES 1800
#define FS_MAX_BODIES    220
#define LIMB_SEGS        12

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

/* Glatter 12-Segment-Rotationskoerper (echte runde Muskeln, Ruestung, Kopf, Krone) */
static void draw_smooth_limb(float tx, float ty, float tz, float rx, float ry, float rz,
                             float rx_bot, float rz_bot, float rx_top, float rz_top, float h,
                             unsigned int col_bot, unsigned int col_top) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    int vcount = (LIMB_SEGS + 1) * 2;
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(vcount * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i <= LIMB_SEGS; ++i) {
            float a = (float)i * (6.2831853f / (float)LIMB_SEGS);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (FsLitVtx){ 0, 0, col_top, ca, 0.25f, sa, ca * rx_top,  h, sa * rz_top };
            v[i * 2 + 1] = (FsLitVtx){ 0, 1, col_bot, ca, 0.25f, sa, ca * rx_bot, -h, sa * rz_bot };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, vcount, 0, v);
    }
    sceGumPopMatrix();
}

/* Gebogene Katana- / Energieklinge in 4 Segmenten + leuchtende Spitze */
static void draw_curved_blade(float tx, float ty, float tz, float rx, float ry, float rz,
                              float len, float curve, unsigned int core_col, unsigned int tip_col) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(10 * sizeof(FsLitVtx));
    if (v) {
        for (int s = 0; s <= 4; ++s) {
            float f = (float)s * 0.25f;
            float y = -len * 0.5f + f * len;
            float x_off = f * f * curve;
            float w = 0.042f * (1.0f - f * 0.92f);
            unsigned int c = (s >= 3) ? tip_col : core_col;
            v[s * 2 + 0] = (FsLitVtx){ 0, f, c, 0, 0, 1, x_off - w, y, 0.0f };
            v[s * 2 + 1] = (FsLitVtx){ 1, f, c, 0, 0, 1, x_off + w, y, 0.0f };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 10, 0, v);
    }
    sceGumPopMatrix();
}
/* Schwebende 6-armige Magma-Drohne (rundes Gehaeuse + leuchtender Kern) */
static void draw_magma_drone(float t, float phase) {
    float bob = sinf(t * 2.8f + phase) * 0.09f;
    draw_smooth_limb(0, bob + 0.05f, 0, 0.12f, t * 0.8f + phase, 0, 0.28f, 0.22f, 0.14f, 0.12f, 0.07f, 0xFF222A3Cu, 0xFF445577u);
    draw_smooth_limb(0, bob - 0.04f, 0.03f, 0, 0, 0, 0.10f, 0.08f, 0.18f, 0.14f, 0.05f, 0xFF1866FFu, 0xFF88EEFFu);
    for (int a = 0; a != 6; ++a) {
        float side = (a < 3) ? -1.0f : 1.0f;
        float zoff = (float)((a % 3) - 1) * 0.15f;
        draw_smooth_limb(side * 0.34f, bob - 0.06f, zoff, 0, 0, side * 0.72f,
                         0.024f, 0.024f, 0.006f, 0.006f, 0.24f, 0xFF28303Eu, 0xFF1866FFu);
    }
}

/* 1. Feuer-Daemon (Obsidian-Ruestung + Lava-Adern + gezackte Krone + 2 gebogene Feuer-Katanas) */
static void draw_fire_demon(float slash) {
    unsigned int rock_dark = 0xFF181824u;
    unsigned int rock_mid  = 0xFF2C2C3Eu;
    unsigned int magma     = 0xFF1866FFu;
    unsigned int hot_tip   = 0xFF88EEFFu;

    /* Runde Oberschenkel, Knie & Unterschenkel */
    draw_smooth_limb(-0.32f, -1.12f,  0.08f,  0.16f, 0,  0.18f, 0.07f, 0.08f, 0.11f, 0.12f, 0.34f, rock_dark, rock_mid);
    draw_smooth_limb(-0.39f, -0.82f,  0.10f,  0.0f,  0,  0.0f,  0.11f, 0.11f, 0.11f, 0.11f, 0.09f, rock_mid, magma);
    draw_smooth_limb(-0.44f, -0.52f,  0.12f, -0.20f, 0,  0.12f, 0.11f, 0.12f, 0.15f, 0.16f, 0.32f, rock_mid, rock_dark);

    draw_smooth_limb( 0.34f, -1.12f, -0.06f, -0.14f, 0, -0.20f, 0.07f, 0.08f, 0.11f, 0.12f, 0.34f, rock_dark, rock_mid);
    draw_smooth_limb( 0.40f, -0.82f, -0.04f,  0.0f,  0,  0.0f,  0.11f, 0.11f, 0.11f, 0.11f, 0.09f, rock_mid, magma);
    draw_smooth_limb( 0.45f, -0.52f, -0.02f,  0.14f, 0, -0.14f, 0.11f, 0.12f, 0.15f, 0.16f, 0.32f, rock_mid, rock_dark);

    /* Huefte, Taille & muskuloeser V-Torso mit gluehenden Lava-Rissen */
    draw_smooth_limb(0.0f, -0.34f, 0.02f, 0.0f,  0.15f, 0, 0.25f, 0.17f, 0.21f, 0.15f, 0.14f, rock_dark, rock_mid);
    draw_smooth_limb(0.0f, -0.14f, 0.01f, 0.10f, 0.15f, 0, 0.20f, 0.14f, 0.18f, 0.13f, 0.18f, rock_dark, rock_mid);
    draw_smooth_limb(0.0f,  0.24f, 0.04f, 0.16f, 0.15f, 0, 0.19f, 0.14f, 0.36f, 0.23f, 0.26f, rock_mid, rock_dark);
    draw_smooth_limb(0.0f,  0.25f, 0.21f, 0.16f, 0.15f, 0, 0.06f, 0.03f, 0.16f, 0.04f, 0.20f, magma, hot_tip);

    /* Gezackte Kristall-Schulterstacheln */
    draw_smooth_limb(-0.46f, 0.48f, 0.0f, 0, 0,  0.65f, 0.13f, 0.13f, 0.01f, 0.01f, 0.30f, rock_dark, magma);
    draw_smooth_limb( 0.46f, 0.48f, 0.0f, 0, 0, -0.65f, 0.13f, 0.13f, 0.01f, 0.01f, 0.30f, rock_dark, magma);

    /* Hals, runder Daemonenkopf, Visier & 3-teilige Flammenkrone */
    draw_smooth_limb(0.0f, 0.54f, 0.06f, 0, 0.15f, 0, 0.12f, 0.12f, 0.10f, 0.10f, 0.09f, rock_dark, rock_mid);
    draw_smooth_limb(0.0f, 0.72f, 0.08f, 0.10f, 0.15f, 0, 0.11f, 0.13f, 0.14f, 0.16f, 0.18f, rock_dark, rock_mid);
    draw_smooth_limb(0.0f, 0.96f, 0.02f,-0.25f, 0.15f, 0, 0.12f, 0.12f, 0.01f, 0.01f, 0.20f, magma, hot_tip);
    draw_smooth_limb(0.0f, 0.72f, 0.22f, 0.10f, 0.15f, 0, 0.09f, 0.02f, 0.11f, 0.02f, 0.03f, magma, hot_tip);

    /* Runde Arme & 2 gebogene, gluehende Feuer-Katanas */
    draw_smooth_limb(-0.50f,  0.14f, 0.10f,  0.35f + slash, 0,  0.35f, 0.06f, 0.06f, 0.09f, 0.09f, 0.25f, rock_mid, rock_dark);
    draw_curved_blade(-0.70f, -0.42f, 0.32f,  0.45f + slash, 0,  0.22f, 0.85f, 0.14f, magma, hot_tip);
    draw_smooth_limb( 0.48f,  0.12f, 0.16f, -0.55f - slash, 0, -0.28f, 0.06f, 0.06f, 0.09f, 0.09f, 0.25f, rock_mid, rock_dark);
    draw_curved_blade( 0.90f,  0.02f, 0.44f, -0.15f - slash, 0.20f, -1.25f, 0.88f, -0.15f, magma, hot_tip);
}

/* 2. Eis-/Cyber-Assassinin (runder Anzug + weisser Pferdeschwanz + Neon-Adern + gekreuzte Klingen) */
static void draw_ice_assassin(float t, float guard) {
    unsigned int suit     = 0xFF241B14u;
    unsigned int suit_hi  = 0xFF3E3024u;
    unsigned int neon_ice = 0xFFFFEEAAu;
    unsigned int tip_ice  = 0xFFFFFFFFu;

    /* Runde Beine mit leuchtenden Seitenstreifen */
    draw_smooth_limb(-0.32f, -0.95f,  0.12f,  0.25f, 0,  0.32f, 0.06f, 0.06f, 0.09f, 0.10f, 0.48f, suit, suit_hi);
    draw_smooth_limb(-0.32f, -0.95f,  0.20f,  0.25f, 0,  0.32f, 0.015f, 0.01f, 0.025f, 0.01f, 0.44f, neon_ice, tip_ice);
    draw_smooth_limb( 0.34f, -0.95f, -0.10f, -0.25f, 0, -0.36f, 0.06f, 0.06f, 0.09f, 0.10f, 0.48f, suit, suit_hi);
    draw_smooth_limb( 0.34f, -0.95f,  0.01f, -0.25f, 0, -0.36f, 0.015f, 0.01f, 0.025f, 0.01f, 0.44f, neon_ice, tip_ice);

    /* Schlanke Huefte, Taille & V-Torso mit Neon-Energiebahnen */
    draw_smooth_limb(0.0f, -0.44f, 0.01f, 0.0f, -0.20f, 0, 0.22f, 0.14f, 0.19f, 0.13f, 0.13f, suit, suit_hi);
    draw_smooth_limb(0.0f, -0.24f, 0.00f, 0.08f, -0.20f, 0, 0.19f, 0.13f, 0.15f, 0.11f, 0.18f, suit, suit_hi);
    draw_smooth_limb(0.0f,  0.18f, 0.02f, 0.12f, -0.20f, 0, 0.15f, 0.11f, 0.26f, 0.16f, 0.25f, suit_hi, suit);
    draw_smooth_limb(-0.09f, 0.18f, 0.17f, 0.12f, -0.20f,  0.12f, 0.02f, 0.01f, 0.03f, 0.01f, 0.23f, neon_ice, tip_ice);
    draw_smooth_limb( 0.09f, 0.18f, 0.17f, 0.12f, -0.20f, -0.12f, 0.02f, 0.01f, 0.03f, 0.01f, 0.23f, neon_ice, tip_ice);

    /* Hals, runder Kopf mit weissen Cyber-Maskenlinien & wehendem Zopf */
    draw_smooth_limb(0.0f, 0.46f, 0.04f, 0, -0.20f, 0, 0.08f, 0.08f, 0.07f, 0.07f, 0.08f, suit, suit_hi);
    draw_smooth_limb(0.0f, 0.65f, 0.06f, 0.05f, -0.25f, 0, 0.10f, 0.11f, 0.12f, 0.13f, 0.16f, suit, suit_hi);
    draw_smooth_limb(-0.045f, 0.65f, 0.18f, 0.05f, -0.25f, 0, 0.015f, 0.01f, 0.02f, 0.01f, 0.12f, neon_ice, tip_ice);
    draw_smooth_limb( 0.045f, 0.65f, 0.18f, 0.05f, -0.25f, 0, 0.015f, 0.01f, 0.02f, 0.01f, 0.12f, neon_ice, tip_ice);
    draw_smooth_limb(-0.10f, 0.48f, -0.14f, 0.28f + sinf(t * 3.0f) * 0.08f, 0, 0.18f, 0.02f, 0.02f, 0.045f, 0.045f, 0.26f, neon_ice, suit_hi);

    /* Runde Arme & gekreuzte, gebogene Eis-Energieklingen vor der Brust */
    float pulse = 0.03f * sinf(t * 5.0f);
    draw_smooth_limb(-0.32f, 0.28f, 0.18f, -0.75f,  0.30f,  0.45f, 0.045f, 0.045f, 0.065f, 0.065f, 0.22f, suit, suit_hi);
    draw_smooth_limb( 0.32f, 0.26f, 0.20f, -0.75f, -0.30f, -0.45f, 0.045f, 0.045f, 0.065f, 0.065f, 0.22f, suit, suit_hi);
    draw_curved_blade(0.05f, 0.34f + pulse, 0.36f,  0.10f, -0.15f,  1.32f + guard, 0.80f, 0.10f, neon_ice, tip_ice);
    draw_curved_blade(0.02f, 0.24f - pulse, 0.32f, -0.10f,  0.15f, -1.38f - guard, 0.76f, -0.10f, neon_ice, tip_ice);
}
void fs_scenes_init(void) {
    g_time = 0.0f; g_seed = 1337u;
    if (!g_particles) g_particles = (VfpuParticle *)memalign(16, FS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (!g_bodies)    g_bodies    = (RigidBody *)memalign(16, FS_MAX_BODIES * sizeof(RigidBody));
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() * 2.0f - 1.0f) * 2.6f;
        g_particles[i].y = -1.4f + fs_randf() * 2.9f;
        g_particles[i].z = -2.2f - fs_randf() * 5.0f;
        g_particles[i].life = fs_randf();
        g_particles[i].vx = (fs_randf() - 0.5f) * 0.55f;
        g_particles[i].vy = 0.65f + fs_randf() * 1.25f;
        g_particles[i].vz = (fs_randf() - 0.5f) * 0.55f;
        g_particles[i].decay = 0.45f + fs_randf() * 0.4f;
        g_particles[i].color = (i & 1) ? 0x02BFu : 0xFD40u;
        g_particles[i].size  = (unsigned short)(16 + (i % 20));
    }
    for (int i = 0; i != FS_MAX_BODIES; ++i) {
        g_bodies[i].pos[0] = ((i % 8) - 3.5f) * 0.52f;
        g_bodies[i].pos[1] = -0.8f + ((i / 8) % 8) * 0.36f;
        g_bodies[i].pos[2] = -3.0f - (i / 64) * 0.65f;
        g_bodies[i].pos[3] = 0.13f;
        g_bodies[i].vel[0] = (fs_randf() - 0.5f) * 2.2f;
        g_bodies[i].vel[1] = fs_randf() * 1.8f;
        g_bodies[i].vel[2] = (fs_randf() - 0.5f) * 2.2f;
        g_bodies[i].vel[3] = 1.0f;
        g_bodies[i].rot[0] = g_bodies[i].rot[1] = g_bodies[i].rot[2] = 0.0f; g_bodies[i].rot[3] = 1.0f;
        g_bodies[i].ang_vel[0] = 1.8f; g_bodies[i].ang_vel[1] = 2.4f; g_bodies[i].ang_vel[2] = 1.3f;
        g_bodies[i].color = (i & 1) ? COL565_FIRESTRK : COL565_TIMESPY;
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
        if ((int)(g_particles[i].y * 10.0f) == 23) g_particles[i].y = -1.5f;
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
        if ((int)(g_bodies[i].pos[2] * 10.0f) == -95 || (int)(g_bodies[i].pos[2] * 10.0f) == -15) g_bodies[i].vel[2] = -g_bodies[i].vel[2];
    }
}

static void setup_4_hardware_lights(float t) {
    sceGuEnable(GU_LIGHTING);
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu);
    sceGuSpecular(12.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuEnable(GU_LIGHT2); sceGuEnable(GU_LIGHT3);
    sceGuAmbient(0xFF444454u);

    ScePspFVector3 p0 = { -1.5f + sinf(t * 3.0f) * 0.25f, 0.5f, -3.5f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFF1866FFu); sceGuLightColor(0, GU_SPECULAR, 0xFF66BBFFu);
    sceGuLightAtt(0, 0.5f, 0.12f, 0.03f);

    ScePspFVector3 p1 = { 1.5f - sinf(t * 2.7f) * 0.25f, 0.6f, -3.5f };
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFDD66u); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu);
    sceGuLightAtt(1, 0.5f, 0.12f, 0.03f);

    ScePspFVector3 p2 = { 1.8f, 3.2f, -6.0f }, d2 = { -0.2f, -1.0f, 0.3f };
    sceGuLight(2, GU_SPOTLIGHT, GU_DIFFUSE, &p2); sceGuLightSpot(2, &d2, 5.0f, 0.7f);
    sceGuLightColor(2, GU_DIFFUSE, 0xFFCCDDEEu); sceGuLightAtt(2, 0.4f, 0.08f, 0.02f);

    ScePspFVector3 p3 = { 0.0f, -1.3f, -4.5f };
    sceGuLight(3, GU_POINTLIGHT, GU_DIFFUSE, &p3);
    sceGuLightColor(3, GU_DIFFUSE, 0xFF0055EEu); sceGuLightAtt(3, 0.6f, 0.15f, 0.04f);
}

static void draw_round_moon(float cx, float cy, float cz, float r) {
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(26 * sizeof(FsLitVtx));
    if (!v) return;
    v[0] = (FsLitVtx){ 0.5f, 0.5f, 0xFFFFFFFFu, 0,0,1, cx, cy, cz };
    for (int i = 0; i != 25; ++i) {
        float a = (float)i * (6.2831853f / 24.0f);
        v[i + 1] = (FsLitVtx){ 0.5f, 0.5f, 0xFFFFEECCu, 0,0,1, cx + cosf(a) * r, cy + sinf(a) * r, cz };
    }
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
}

static void draw_cave_hall(int bridge_mode) {
    sceGuDisable(GU_TEXTURE_2D);
    const int SEG = 8;
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(SEG * 12 * sizeof(FsLitVtx));
    if (!v) return;
    int idx = 0;
    float floor_w = bridge_mode ? 2.1f : 4.6f;
    for (int s = 0; s != SEG; ++s) {
        float z0 = -11.2f + (float)s * 1.3f, z1 = z0 + 1.3f;
        unsigned int fc = bridge_mode ? 0xFF282E3Cu : 0xFF2E282Au;
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0, -floor_w, -1.55f, z0 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0, -floor_w, -1.55f, z1 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0,  floor_w, -1.55f, z1 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0, -floor_w, -1.55f, z0 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0,  floor_w, -1.55f, z1 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0,  floor_w, -1.55f, z0 };
        if (!bridge_mode) {
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF222026u, 1,0,0, -4.6f,  2.4f, z0 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF222026u, 1,0,0, -4.6f, -1.55f, z0 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF222026u, 1,0,0, -4.6f, -1.55f, z1 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF222026u, 1,0,0, -4.6f,  2.4f, z0 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF222026u, 1,0,0, -4.6f, -1.55f, z1 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF222026u, 1,0,0, -4.6f,  2.4f, z1 };
        }
    }
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, idx, 0, v);

    if (bridge_mode) {
        draw_smooth_limb(-2.05f, -1.35f, -4.4f, 1.57f,0,0, 0.08f, 0.08f, 0.08f, 0.08f, 2.8f, 0xFF1866FFu, 0xFF88EEFFu);
        draw_smooth_limb( 2.05f, -1.35f, -4.4f, 1.57f,0,0, 0.08f, 0.08f, 0.08f, 0.08f, 2.8f, 0xFFFFDD66u, 0xFFFFFFFFu);
    }
    draw_round_moon(2.6f, 1.55f, -10.5f, 0.62f);
    draw_smooth_limb(1.9f, -0.35f, -9.6f, 0,0,0, 0.34f, 0.34f, 0.30f, 0.30f, 1.25f, 0xFF263042u, 0xFF4E607Eu);
    draw_smooth_limb(2.8f, -0.15f, -9.8f, 0,0,0, 0.40f, 0.40f, 0.35f, 0.35f, 1.45f, 0xFF2E3C52u, 0xFF687E9Eu);
    draw_smooth_limb(3.7f, -0.45f, -9.4f, 0,0,0, 0.30f, 0.30f, 0.26f, 0.26f, 1.15f, 0xFF202A3Au, 0xFF40526Eu);
    sceGuEnable(GU_TEXTURE_2D);
}
static void setup_3d_camera(float cam_x, float cam_y, float cam_z, float look_z) {
    sceGuClearColor(0xFF1E1816u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 480.0f / 272.0f, 0.5f, 35.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { cam_x, cam_y, cam_z }, center = { 0.0f, -0.05f, look_z }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &center, &up);
}

static void render_showdown(float dist, float rot_offset) {
    sceGuDisable(GU_TEXTURE_2D);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_l = { -dist, 0.0f, -4.3f };
    sceGumTranslate(&p_l); sceGumRotateY(0.45f + rot_offset * 0.35f);
    draw_fire_demon(sinf(g_time * 2.4f) * 0.25f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d1 = { -dist - 0.55f, 1.15f, -5.1f };
    sceGumTranslate(&p_d1); draw_magma_drone(g_time, 0.0f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_r = { dist, 0.0f, -4.3f };
    sceGumTranslate(&p_r); sceGumRotateY(-0.45f - rot_offset * 0.35f);
    draw_ice_assassin(g_time, cosf(g_time * 3.0f) * 0.15f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d2 = { dist + 0.65f, 1.05f, -5.4f };
    sceGumTranslate(&p_d2); draw_magma_drone(g_time, 2.1f);

    sceGuEnable(GU_TEXTURE_2D);
}

static void render_particles(int count) {
    if (!g_particles) return;
    if (count - FS_MAX_PARTICLES == 1) count = FS_MAX_PARTICLES;
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x888888u, 0x888888u);

    FsSprite2D *sp = (FsSprite2D *)sceGuGetMemory(count * 2 * sizeof(FsSprite2D));
    if (sp) {
        int n = 0;
        for (int i = 0; i != count; ++i) {
            float z = -g_particles[i].z;
            if ((int)(z * 10.0f) == 8) continue;
            int sx = 240 + (int)((g_particles[i].x * 230.0f) / z);
            int sy = 136 - (int)((g_particles[i].y * 230.0f) / z);
            if ((sx & ~511) != 0 || (sy & ~255) != 0) continue;
            sp[n++] = (FsSprite2D){ 0, 0, g_particles[i].color, (short)sx, (short)sy, 0 };
            sp[n++] = (FsSprite2D){ 0, 0, g_particles[i].color, (short)(sx + 2), (short)(sy + 2), 0 };
        }
        if (n != 0) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, sp);
    }
    sceGuDisable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void fs_demo_update(float dt) { g_time += dt; step_particles(dt); }
void fs_demo_render(void) {
    float cam_z = -0.3f - 0.8f * (0.5f - 0.5f * cosf(g_time * 0.08f));
    setup_3d_camera(sinf(g_time * 0.35f) * 1.25f, 0.25f + sinf(g_time * 0.22f) * 0.25f, cam_z, -4.3f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); render_showdown(1.35f, sinf(g_time * 0.5f) * 0.4f); render_particles(1100);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt1_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt1_render(void) {
    setup_3d_camera(sinf(g_time * 0.7f) * 0.85f, 0.15f, -0.5f, -4.3f);
    setup_4_hardware_lights(g_time * 1.4f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); render_showdown(1.25f, g_time * 0.45f); render_particles(FS_MAX_PARTICLES);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt2_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt2_render(void) {
    setup_3d_camera(cosf(g_time * 0.8f) * 0.95f, 0.35f, -0.6f, -4.3f);
    setup_4_hardware_lights(g_time * 1.8f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); render_showdown(1.20f, -g_time * 0.6f); render_particles(1500);
    gu_core_apply_bloom();
}

void fs_phys_update(float dt) { g_time += dt; step_bodies(64, dt); }
void fs_phys_render(void) {
    setup_3d_camera(0.0f, 0.2f, -0.4f, -3.8f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); sceGuDisable(GU_TEXTURE_2D);
    if (g_bodies) {
        for (int i = 0; i != 64; ++i) {
            if (!g_bodies[i].active) continue;
            sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
            ScePspFVector3 pos = { g_bodies[i].pos[0], g_bodies[i].pos[1], g_bodies[i].pos[2] };
            sceGumTranslate(&pos); sceGumRotateXYZ((ScePspFVector3 *)&g_bodies[i].rot[0]);
            draw_smooth_limb(0, 0, 0, 0,0,0, 0.10f, 0.10f, 0.03f, 0.03f, 0.10f,
                             (i & 1) ? 0xFF2266FFu : 0xFFFFBB22u, 0xFFFFFFFFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D); sceGuDisable(GU_LIGHTING);
}

void fs_comb_update(float dt) { g_time += dt; step_particles(dt); step_bodies(48, dt); }
void fs_comb_render(void) {
    float clash = 0.85f + 0.25f * sinf(g_time * 1.6f);
    setup_3d_camera(sinf(g_time * 0.65f) * 0.85f, 0.28f, -0.5f, -4.3f);
    setup_4_hardware_lights(g_time * 1.5f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(1); render_showdown(clash, g_time * 0.5f); sceGuDisable(GU_TEXTURE_2D);
    if (g_bodies) {
        for (int i = 0; i != 48; ++i) {
            sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
            ScePspFVector3 pos = { g_bodies[i].pos[0], g_bodies[i].pos[1], g_bodies[i].pos[2] };
            sceGumTranslate(&pos);
            draw_smooth_limb(0, 0, 0, 0,0,0, 0.08f, 0.08f, 0.02f, 0.02f, 0.08f,
                             (i & 1) ? 0xFF2266FFu : 0xFFFFDD66u, 0xFFFFFFFFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D); render_particles(1300);
    gu_core_apply_bloom();
}
