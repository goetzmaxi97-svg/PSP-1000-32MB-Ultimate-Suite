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

#define FS_MAX_PARTICLES 1400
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

/* Facettiertes 3D-Segment (6-seitig -> scharfe Ruestungskanten & Fels-Facetten statt runder Roehren) */
static void draw_poly(float tx, float ty, float tz, float rx, float ry, float rz,
                      float rxb, float rzb, float rxt, float rzt, float h,
                      unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(14 * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != 7; ++i) {
            float a = (float)i * (6.2831853f / 6.0f);
            float ca = cosf(a), sa = sinf(a);
            float u = (float)i * 0.35f;
            v[i * 2 + 0] = (FsLitVtx){ u, 0.0f, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (FsLitVtx){ u, 1.0f, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 14, 0, v);
    }
    sceGumPopMatrix();
}

/* Spitz zulaufender Ruestungs-Stachel */
static void draw_spike(float tx, float ty, float tz, float rx, float ry, float rz,
                       float base, float len, unsigned int c_base, unsigned int c_tip) {
    draw_poly(tx, ty, tz, rx, ry, rz, base, base, 0.003f, 0.003f, len, c_base, c_tip);
}

/* Duenne, gebogene Energieklinge (exakt wie in image_3-abUE & image_-sjARC) */
static void draw_katana(float tx, float ty, float tz, float rx, float ry, float rz,
                        float len, float curve, unsigned int c_hilt, unsigned int c_mid, unsigned int c_tip) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(12 * sizeof(FsLitVtx));
    if (v) {
        for (int s = 0; s != 6; ++s) {
            float f = (float)s * 0.2f;
            float y = f * len;
            float xo = f * f * curve;
            float w = 0.024f * (1.0f - f * 0.90f);
            unsigned int c = (s == 0) ? c_hilt : ((s >= 4) ? c_tip : c_mid);
            v[s * 2 + 0] = (FsLitVtx){ 0, f, c, 0, 0, 1, xo - w, y, 0.0f };
            v[s * 2 + 1] = (FsLitVtx){ 1, f, c, 0, 0, 1, xo + w, y, 0.0f };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, v);
    }
    sceGumPopMatrix();
}

/* 1. Feuer-Daemon (1:1 Silhouette & Pose aus image_3-abUE: sehnig, spitz gezackt, Krallenbeine, 2 Katanas) */
static void draw_fire_demon(float slash) {
    unsigned int obs  = 0xFF201E28u;
    unsigned int rock = 0xFF3A2C38u;
    unsigned int lava = 0xFF1866FFu;
    unsigned int core = 0xFF99F6FFu;

    /* Sehnige Krallenbeine in Kampfhaltung (Oberschenkel vor -> Knie -> Unterschenkel zurueck) */
    draw_poly(0.0f, -0.34f, 0.0f, 0.0f, 0.25f, 0, 0.13f, 0.10f, 0.11f, 0.09f, 0.10f, obs, rock);
    /* Linkes Bein (vorne) */
    draw_poly(-0.16f, -0.56f,  0.14f, -0.45f, 0.15f,  0.12f, 0.055f, 0.065f, 0.085f, 0.095f, 0.24f, rock, obs);
    draw_spike(-0.22f, -0.74f, 0.28f, -0.30f, 0, 0.35f, 0.05f, 0.14f, obs, lava); /* Kniestachel */
    draw_poly(-0.18f, -1.02f,  0.12f,  0.38f, 0.15f,  0.06f, 0.045f, 0.055f, 0.065f, 0.075f, 0.26f, obs, rock);
    /* Rechtes Bein (hinten) */
    draw_poly( 0.18f, -0.56f, -0.10f,  0.25f, 0.15f, -0.18f, 0.055f, 0.065f, 0.085f, 0.095f, 0.24f, rock, obs);
    draw_spike( 0.24f, -0.76f, -0.16f, 0.20f, 0, -0.35f, 0.05f, 0.14f, obs, lava);
    draw_poly( 0.28f, -1.04f, -0.22f, -0.25f, 0.15f, -0.12f, 0.045f, 0.055f, 0.065f, 0.075f, 0.26f, obs, rock);

    /* Schlanker, sehniger Torso + glühender Lava-Brustkern */
    draw_poly(0.0f, -0.14f, 0.02f, 0.12f, 0.25f, 0, 0.11f, 0.08f, 0.10f, 0.08f, 0.16f, obs, rock);
    draw_poly(0.0f,  0.16f, 0.06f, 0.18f, 0.25f, 0, 0.10f, 0.08f, 0.19f, 0.13f, 0.22f, rock, obs);
    draw_poly(0.0f,  0.15f, 0.16f, 0.18f, 0.25f, 0, 0.025f, 0.02f, 0.07f, 0.02f, 0.20f, lava, core);

    /* Dichte Obsidian- & Lava-Stacheln an Schultern, Ruecken & Ellbogen (wie image_3-abUE) */
    draw_spike(-0.24f, 0.36f, 0.02f, 0, 0,  0.85f, 0.055f, 0.20f, obs, lava);
    draw_spike(-0.20f, 0.44f,-0.04f, 0, 0,  0.55f, 0.050f, 0.22f, rock, core);
    draw_spike( 0.24f, 0.36f, 0.02f, 0, 0, -0.85f, 0.055f, 0.20f, obs, lava);
    draw_spike( 0.20f, 0.44f,-0.04f, 0, 0, -0.55f, 0.050f, 0.22f, rock, core);
    draw_spike( 0.00f, 0.28f,-0.12f,-0.65f,0, 0.0f,  0.050f, 0.20f, obs, lava);

    /* Charakteristischer hoher Fackel-Kopf mit gezackter Lava-Krone (image_3-abUE) */
    draw_poly(0.0f, 0.42f, 0.08f, 0.15f, 0.25f, 0, 0.07f, 0.07f, 0.065f, 0.065f, 0.08f, obs, rock);
    draw_poly(0.0f, 0.60f, 0.11f, 0.12f, 0.25f, 0, 0.075f, 0.095f, 0.10f, 0.12f, 0.16f, lava, core);
    draw_spike(0.0f, 0.80f, 0.08f,-0.15f, 0.25f, 0.0f,  0.08f, 0.18f, obs, core);
    draw_spike(0.0f, 0.74f, 0.02f,-0.45f, 0.25f, 0.18f, 0.05f, 0.16f, obs, lava);
    draw_spike(0.0f, 0.74f, 0.02f,-0.45f, 0.25f,-0.18f, 0.05f, 0.16f, obs, lava);

    /* Linker Arm hoch + Katana schraeg nach unten; Rechter Arm vor + Katana waagerecht (image_3-abUE) */
    draw_poly(-0.32f,  0.22f, 0.06f,  0.15f + slash, 0,  0.65f, 0.04f, 0.04f, 0.055f, 0.055f, 0.22f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D);
    draw_katana(-0.48f, 0.10f, 0.12f, 0.10f + slash, 0.15f, 2.85f, 0.86f, 0.12f, 0xFF181822u, lava, core);
    assets_bind_lava_veins();

    draw_poly( 0.28f,  0.10f, 0.18f, -0.55f - slash, 0.25f, -0.35f, 0.04f, 0.04f, 0.055f, 0.055f, 0.22f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D);
    draw_katana( 0.36f, -0.06f, 0.34f, 0.05f, 0.20f, -1.48f - slash * 0.4f, 0.92f, 0.11f, 0xFF181822u, lava, core);
    assets_bind_lava_veins();
}
/* 6-armige Magma-Drohne mit 4 leuchtenden Schubduesen (wie rechts im Hintergrund von image_3-abUE) */
static void draw_magma_drone(float t, float phase) {
    float bob = sinf(t * 2.8f + phase) * 0.08f;
    sceGuDisable(GU_TEXTURE_2D);
    draw_poly(0, bob + 0.04f, 0, 0.12f, t * 0.7f + phase, 0, 0.28f, 0.20f, 0.14f, 0.10f, 0.055f, 0xFF334455u, 0xFF88AAEEu);
    draw_poly(-0.10f, bob - 0.04f, 0.08f, 0,0,0, 0.045f, 0.045f, 0.045f, 0.045f, 0.03f, 0xFFFFEEAAu, 0xFFFFFFFFu);
    draw_poly( 0.10f, bob - 0.04f, 0.08f, 0,0,0, 0.045f, 0.045f, 0.045f, 0.045f, 0.03f, 0xFFFFEEAAu, 0xFFFFFFFFu);
    for (int a = 0; a != 6; ++a) {
        float side = (a < 3) ? -1.0f : 1.0f;
        float zoff = (float)((a % 3) - 1) * 0.14f;
        draw_poly(side * 0.34f, bob - 0.05f, zoff, 0, 0, side * 0.85f, 0.018f, 0.018f, 0.005f, 0.005f, 0.24f, 0xFF556677u, 0xFFFFEEAAu);
    }
}

/* 2. Eis-/Chrom-Assassinin (1:1 Silhouette, tief gespreizte Kampfhaltung, weisse Energie-Baender & Tonfas wie image_-sjARC) */
static void draw_ice_assassin(float t, float guard) {
    unsigned int suit_blk = 0xFF282018u;
    unsigned int chr_mid  = 0xFF706458u;
    unsigned int band_wht = 0xFFFFF6CCu;
    unsigned int blade_bl = 0xFFFFEE66u;

    /* Tief gespreizte Ninja-Beine mit leuchtend weissen Außenbaendern (wie image_-sjARC) */
    draw_poly(0.0f, -0.44f, 0.01f, 0.0f, -0.25f, 0, 0.15f, 0.10f, 0.12f, 0.09f, 0.11f, suit_blk, chr_mid);
    /* Linkes Bein weit gespreizt nach links */
    draw_poly(-0.28f, -0.66f,  0.08f, -0.18f, 0,  0.58f, 0.065f, 0.07f, 0.085f, 0.09f, 0.26f, chr_mid, suit_blk);
    draw_poly(-0.31f, -0.66f,  0.14f, -0.18f, 0,  0.58f, 0.018f, 0.01f, 0.024f, 0.01f, 0.25f, band_wht, 0xFFFFFFFFu);
    draw_poly(-0.44f, -1.02f,  0.06f,  0.16f, 0,  0.14f, 0.048f, 0.05f, 0.065f, 0.07f, 0.26f, suit_blk, chr_mid);
    /* Rechtes Bein weit gespreizt nach rechts */
    draw_poly( 0.28f, -0.66f, -0.06f,  0.18f, 0, -0.58f, 0.065f, 0.07f, 0.085f, 0.09f, 0.26f, chr_mid, suit_blk);
    draw_poly( 0.31f, -0.66f,  0.01f,  0.18f, 0, -0.58f, 0.018f, 0.01f, 0.024f, 0.01f, 0.25f, band_wht, 0xFFFFFFFFu);
    draw_poly( 0.44f, -1.02f, -0.04f, -0.16f, 0, -0.14f, 0.048f, 0.05f, 0.065f, 0.07f, 0.26f, suit_blk, chr_mid);

    /* Schlanke Taille & V-Torso mit breiten weissen V-Energiebaendern (wie image_-sjARC) */
    draw_poly(0.0f, -0.24f, 0.01f, 0.06f, -0.25f, 0, 0.13f, 0.09f, 0.10f, 0.08f, 0.16f, suit_blk, chr_mid);
    draw_poly(0.0f,  0.08f, 0.02f, 0.12f, -0.25f, 0, 0.11f, 0.08f, 0.20f, 0.13f, 0.21f, chr_mid, suit_blk);
    draw_poly(-0.07f, 0.08f, 0.14f, 0.12f, -0.25f,  0.18f, 0.022f, 0.01f, 0.035f, 0.01f, 0.20f, band_wht, 0xFFFFFFFFu);
    draw_poly( 0.07f, 0.08f, 0.14f, 0.12f, -0.25f, -0.18f, 0.022f, 0.01f, 0.035f, 0.01f, 0.20f, band_wht, 0xFFFFFFFFu);

    /* Hals, glatter Chrom-Kopf mit weissem Stirn-/Wangenband & Zopf hinten (image_-sjARC) */
    draw_poly(0.0f, 0.34f, 0.04f, 0, -0.25f, 0, 0.055f, 0.055f, 0.05f, 0.05f, 0.07f, suit_blk, chr_mid);
    draw_poly(0.0f, 0.48f, 0.05f, 0.04f, -0.25f, 0, 0.085f, 0.095f, 0.10f, 0.11f, 0.13f, suit_blk, chr_mid);
    draw_poly(0.0f, 0.54f, 0.15f, 0.04f, -0.25f, 0, 0.085f, 0.02f, 0.095f, 0.02f, 0.035f, band_wht, 0xFFFFFFFFu);
    draw_poly(-0.045f, 0.46f, 0.15f, 0.04f, -0.25f, 0, 0.016f, 0.01f, 0.022f, 0.01f, 0.09f, band_wht, 0xFFFFFFFFu);
    draw_poly( 0.045f, 0.46f, 0.15f, 0.04f, -0.25f, 0, 0.016f, 0.01f, 0.022f, 0.01f, 0.09f, band_wht, 0xFFFFFFFFu);
    draw_poly(-0.10f, 0.34f, -0.12f, 0.35f + sinf(t * 3.0f) * 0.08f, 0, 0.22f, 0.015f, 0.015f, 0.032f, 0.032f, 0.24f, suit_blk, band_wht);

    /* Zwei waagerecht vor der Brust gekreuzte eisblaue Licht-Tonfas (exakt wie image_-sjARC) */
    float pulse = 0.02f * sinf(t * 5.0f);
    draw_poly(-0.24f, 0.16f, 0.14f, -0.85f,  0.35f,  0.55f, 0.035f, 0.035f, 0.05f, 0.05f, 0.20f, suit_blk, chr_mid);
    draw_poly( 0.24f, 0.14f, 0.16f, -0.85f, -0.35f, -0.55f, 0.035f, 0.035f, 0.05f, 0.05f, 0.20f, suit_blk, chr_mid);
    sceGuDisable(GU_TEXTURE_2D);
    draw_katana(-0.34f, 0.22f + pulse, 0.28f,  0.04f, -0.12f, -1.42f - guard * 0.4f, 0.78f, 0.02f, blade_bl, 0xFFFFFFFFu, 0xFFFFFFFFu);
    draw_katana( 0.34f, 0.14f - pulse, 0.25f, -0.04f,  0.12f,  1.45f + guard * 0.4f, 0.74f, -0.02f, blade_bl, 0xFFFFFFFFu, 0xFFFFFFFFu);
    assets_bind_chrome();
}
void fs_scenes_init(void) {
    g_time = 0.0f; g_seed = 1337u;
    if (!g_particles) g_particles = (VfpuParticle *)memalign(16, FS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (!g_bodies)    g_bodies    = (RigidBody *)memalign(16, FS_MAX_BODIES * sizeof(RigidBody));
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() * 2.0f - 1.0f) * 2.8f;
        g_particles[i].y = -1.5f + fs_randf() * 3.1f;
        g_particles[i].z = -2.2f - fs_randf() * 5.2f;
        g_particles[i].life = fs_randf();
        g_particles[i].vx = (fs_randf() - 0.5f) * 0.55f;
        g_particles[i].vy = 0.65f + fs_randf() * 1.25f;
        g_particles[i].vz = (fs_randf() - 0.5f) * 0.55f;
        g_particles[i].decay = 0.45f + fs_randf() * 0.4f;
        g_particles[i].color = (i & 1) ? 0x02BFu : 0xFD40u;
        g_particles[i].size  = 2;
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
        if ((int)(g_bodies[i].pos[2] * 10.0f) == -95 || (int)(g_bodies[i].pos[2] * 10.0f) == -15) g_bodies[i].vel[2] = -g_bodies[i].vel[2];
    }
}
static void setup_4_hardware_lights(float t) {
    sceGuEnable(GU_LIGHTING);
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu);
    sceGuSpecular(16.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuEnable(GU_LIGHT2); sceGuEnable(GU_LIGHT3);
    sceGuAmbient(0xFF555568u);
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
static void draw_cave_hall(int bridge_mode) {
    sceGuDisable(GU_TEXTURE_2D);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(18 * sizeof(FsLitVtx));
    if (v) {
        unsigned int fc = bridge_mode ? 0xFF1855DDu : 0xFF28242Cu;
        v[0]=(FsLitVtx){0,0,0xFF224499u,0,0,1,-6.5f,3.2f,-11.0f}; v[1]=(FsLitVtx){0,0,0xFF2266CCu,0,0,1,-6.5f,-1.8f,-11.0f}; v[2]=(FsLitVtx){0,0,0xFF886644u,0,0,1,0.0f,-1.8f,-11.0f};
        v[3]=(FsLitVtx){0,0,0xFF224499u,0,0,1,-6.5f,3.2f,-11.0f}; v[4]=(FsLitVtx){0,0,0xFF886644u,0,0,1,0.0f,-1.8f,-11.0f}; v[5]=(FsLitVtx){0,0,0xFF553322u,0,0,1,0.0f,3.2f,-11.0f};
        v[6]=(FsLitVtx){0,0,0xFF553322u,0,0,1,0.0f,3.2f,-11.0f}; v[7]=(FsLitVtx){0,0,0xFF886644u,0,0,1,0.0f,-1.8f,-11.0f}; v[8]=(FsLitVtx){0,0,0xFFAA8866u,0,0,1,6.5f,-1.8f,-11.0f};
        v[9]=(FsLitVtx){0,0,0xFF553322u,0,0,1,0.0f,3.2f,-11.0f}; v[10]=(FsLitVtx){0,0,0xFFAA8866u,0,0,1,6.5f,-1.8f,-11.0f}; v[11]=(FsLitVtx){0,0,0xFF664433u,0,0,1,6.5f,3.2f,-11.0f};
        v[12]=(FsLitVtx){0,0,fc,0,1,0,-5.5f,-1.65f,-11.0f}; v[13]=(FsLitVtx){0,0,fc,0,1,0,-5.5f,-1.65f,-1.5f}; v[14]=(FsLitVtx){0,0,fc,0,1,0,5.5f,-1.65f,-1.5f};
        v[15]=(FsLitVtx){0,0,fc,0,1,0,-5.5f,-1.65f,-11.0f}; v[16]=(FsLitVtx){0,0,fc,0,1,0,5.5f,-1.65f,-1.5f}; v[17]=(FsLitVtx){0,0,fc,0,1,0,5.5f,-1.65f,-11.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);
    }
    draw_disc(-1.55f, -0.25f, -10.4f, 1.35f, 0xFFFFFFFFu, 0xFF2277FFu);
    draw_disc( 2.35f,  1.55f, -10.4f, 0.62f, 0xFFFFFFFFu, 0xFFFFEECCu);
    draw_spike(-3.4f,  1.8f, -6.2f, 0,0, 2.2f, 0.85f, 1.4f, 0xFF18161Cu, 0xFF2A242Cu);
    draw_spike(-3.6f, -1.3f, -5.8f, 0,0,-0.4f, 0.75f, 0.9f, 0xFF18161Cu, 0xFF322830u);
    draw_spike( 3.5f, -1.2f, -7.2f, 0,0, 0.3f, 0.65f, 1.1f, 0xFF1A202Cu, 0xFF3A485Eu);
    draw_spike( 2.8f, -1.3f, -8.5f, 0,0,-0.2f, 0.55f, 1.3f, 0xFF1A202Cu, 0xFF4A5C78u);
    if (bridge_mode) {
        for (int s = -5; s != 6; ++s) {
            float x = (float)s * 0.48f, ay = -1.38f - (float)(s * s) * 0.018f;
            draw_poly(x, ay, -4.3f, 0,0,1.57f, 0.14f, 0.72f, 0.14f, 0.72f, 0.26f, 0xFF1A1822u, 0xFF322A38u);
            draw_spike(x, ay - 0.32f, -4.3f, 0,0,3.14f, 0.09f, 0.24f, 0xFF18161Eu, 0xFF1866FFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D);
}
static void setup_3d_camera(float cam_x, float cam_y, float cam_z, float look_z) {
    sceGuClearColor(0xFF1E1A22u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 480.0f / 272.0f, 0.5f, 35.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { cam_x, cam_y, cam_z }, center = { 0.0f, -0.05f, look_z }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &center, &up);
}
static void render_showdown(float dist, float rot_offset) {
    assets_bind_lava_veins();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_l = { -dist, 0.0f, -4.3f };
    sceGumTranslate(&p_l); sceGumRotateY(0.45f + rot_offset * 0.35f);
    draw_fire_demon(sinf(g_time * 2.4f) * 0.25f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d1 = { -dist - 0.85f, 1.38f, -5.2f };
    sceGumTranslate(&p_d1); draw_magma_drone(g_time, 0.0f);
    assets_bind_chrome();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_r = { dist, 0.0f, -4.3f };
    sceGumTranslate(&p_r); sceGumRotateY(-0.45f - rot_offset * 0.35f);
    draw_ice_assassin(g_time, cosf(g_time * 3.0f) * 0.15f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d2 = { dist + 0.85f, 1.38f, -5.4f };
    sceGumTranslate(&p_d2); draw_magma_drone(g_time, 2.1f);
    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    sceGuEnable(GU_TEXTURE_2D);
}
void fs_scenes_init(void) {
    g_time = 0.0f; g_seed = 1337u;
    if (!g_particles) g_particles = (VfpuParticle *)memalign(16, FS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (!g_bodies)    g_bodies    = (RigidBody *)memalign(16, FS_MAX_BODIES * sizeof(RigidBody));
    for (int i = 0; i != FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() * 2.0f - 1.0f) * 2.8f;
        g_particles[i].y = -1.5f + fs_randf() * 3.1f;
        g_particles[i].z = -2.2f - fs_randf() * 5.2f;
        g_particles[i].life = fs_randf();
        g_particles[i].vx = (fs_randf() - 0.5f) * 0.55f;
        g_particles[i].vy = 0.65f + fs_randf() * 1.25f;
        g_particles[i].vz = (fs_randf() - 0.5f) * 0.55f;
        g_particles[i].decay = 0.45f + fs_randf() * 0.4f;
        g_particles[i].color = (i & 1) ? 0x02BFu : 0xFD40u;
        g_particles[i].size  = 2;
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
        if ((int)(g_bodies[i].pos[2] * 10.0f) == -95 || (int)(g_bodies[i].pos[2] * 10.0f) == -15) g_bodies[i].vel[2] = -g_bodies[i].vel[2];
    }
}

static void setup_4_hardware_lights(float t) {
    sceGuEnable(GU_LIGHTING);
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu);
    sceGuSpecular(16.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuEnable(GU_LIGHT2); sceGuEnable(GU_LIGHT3);
    sceGuAmbient(0xFF555568u);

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

static void draw_cave_hall(int bridge_mode) {
    sceGuDisable(GU_TEXTURE_2D);
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(18 * sizeof(FsLitVtx));
    if (v) {
        unsigned int fc = bridge_mode ? 0xFF1855DDu : 0xFF28242Cu;
        v[0]=(FsLitVtx){0,0,0xFF224499u,0,0,1,-6.5f,3.2f,-11.0f}; v[1]=(FsLitVtx){0,0,0xFF2266CCu,0,0,1,-6.5f,-1.8f,-11.0f}; v[2]=(FsLitVtx){0,0,0xFF886644u,0,0,1,0.0f,-1.8f,-11.0f};
        v[3]=(FsLitVtx){0,0,0xFF224499u,0,0,1,-6.5f,3.2f,-11.0f}; v[4]=(FsLitVtx){0,0,0xFF886644u,0,0,1,0.0f,-1.8f,-11.0f}; v[5]=(FsLitVtx){0,0,0xFF553322u,0,0,1,0.0f,3.2f,-11.0f};
        v[6]=(FsLitVtx){0,0,0xFF553322u,0,0,1,0.0f,3.2f,-11.0f}; v[7]=(FsLitVtx){0,0,0xFF886644u,0,0,1,0.0f,-1.8f,-11.0f}; v[8]=(FsLitVtx){0,0,0xFFAA8866u,0,0,1,6.5f,-1.8f,-11.0f};
        v[9]=(FsLitVtx){0,0,0xFF553322u,0,0,1,0.0f,3.2f,-11.0f}; v[10]=(FsLitVtx){0,0,0xFFAA8866u,0,0,1,6.5f,-1.8f,-11.0f}; v[11]=(FsLitVtx){0,0,0xFF664433u,0,0,1,6.5f,3.2f,-11.0f};
        v[12]=(FsLitVtx){0,0,fc,0,1,0,-5.5f,-1.65f,-11.0f}; v[13]=(FsLitVtx){0,0,fc,0,1,0,-5.5f,-1.65f,-1.5f}; v[14]=(FsLitVtx){0,0,fc,0,1,0,5.5f,-1.65f,-1.5f};
        v[15]=(FsLitVtx){0,0,fc,0,1,0,-5.5f,-1.65f,-11.0f}; v[16]=(FsLitVtx){0,0,fc,0,1,0,5.5f,-1.65f,-1.5f}; v[17]=(FsLitVtx){0,0,fc,0,1,0,5.5f,-1.65f,-11.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);
    }
    draw_disc(-1.55f, -0.25f, -10.4f, 1.35f, 0xFFFFFFFFu, 0xFF2277FFu);
    draw_disc( 2.35f,  1.55f, -10.4f, 0.62f, 0xFFFFFFFFu, 0xFFFFEECCu);
    draw_spike(-3.4f,  1.8f, -6.2f, 0,0, 2.2f, 0.85f, 1.4f, 0xFF18161Cu, 0xFF2A242Cu);
    draw_spike(-3.6f, -1.3f, -5.8f, 0,0,-0.4f, 0.75f, 0.9f, 0xFF18161Cu, 0xFF322830u);
    draw_spike( 3.5f, -1.2f, -7.2f, 0,0, 0.3f, 0.65f, 1.1f, 0xFF1A202Cu, 0xFF3A485Eu);
    draw_spike( 2.8f, -1.3f, -8.5f, 0,0,-0.2f, 0.55f, 1.3f, 0xFF1A202Cu, 0xFF4A5C78u);
    if (bridge_mode) {
        for (int s = -5; s != 6; ++s) {
            float x = (float)s * 0.48f, ay = -1.38f - (float)(s * s) * 0.018f;
            draw_poly(x, ay, -4.3f, 0,0,1.57f, 0.14f, 0.72f, 0.14f, 0.72f, 0.26f, 0xFF1A1822u, 0xFF322A38u);
            draw_spike(x, ay - 0.32f, -4.3f, 0,0,3.14f, 0.09f, 0.24f, 0xFF18161Eu, 0xFF1866FFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D);
}

static void setup_3d_camera(float cam_x, float cam_y, float cam_z, float look_z) {
    sceGuClearColor(0xFF1E1A22u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 480.0f / 272.0f, 0.5f, 35.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { cam_x, cam_y, cam_z }, center = { 0.0f, -0.05f, look_z }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &center, &up);
}

static void render_showdown(float dist, float rot_offset) {
    assets_bind_lava_veins();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_l = { -dist, 0.0f, -4.3f };
    sceGumTranslate(&p_l); sceGumRotateY(0.45f + rot_offset * 0.35f);
    draw_fire_demon(sinf(g_time * 2.4f) * 0.25f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d1 = { -dist - 0.85f, 1.38f, -5.2f };
    sceGumTranslate(&p_d1); draw_magma_drone(g_time, 0.0f);

    assets_bind_chrome();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_r = { dist, 0.0f, -4.3f };
    sceGumTranslate(&p_r); sceGumRotateY(-0.45f - rot_offset * 0.35f);
    draw_ice_assassin(g_time, cosf(g_time * 3.0f) * 0.15f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d2 = { dist + 0.85f, 1.38f, -5.4f };
    sceGumTranslate(&p_d2); draw_magma_drone(g_time, 2.1f);

    sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0);
    sceGuEnable(GU_TEXTURE_2D);
}
static void render_particles(int count) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x444444u, 0x888888u);
    if (g_particles) {
        if (count - FS_MAX_PARTICLES == 1) count = FS_MAX_PARTICLES;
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
    }
    sceGuDisable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void fs_demo_update(float dt) { g_time += dt; step_particles(dt); }
void fs_demo_render(void) {
    float cam_z = -0.3f - 0.8f * (0.5f - 0.5f * cosf(g_time * 0.08f));
    setup_3d_camera(sinf(g_time * 0.35f) * 1.25f, 0.25f + sinf(g_time * 0.22f) * 0.25f, cam_z, -4.3f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); render_showdown(1.35f, sinf(g_time * 0.5f) * 0.4f); render_particles(1000);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt1_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt1_render(void) {
    setup_3d_camera(sinf(g_time * 0.7f) * 0.85f, 0.15f, -0.5f, -4.3f);
    setup_4_hardware_lights(g_time * 1.4f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(1); render_showdown(1.25f, g_time * 0.45f); render_particles(1100);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt2_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt2_render(void) {
    setup_3d_camera(cosf(g_time * 0.8f) * 0.95f, 0.35f, -0.6f, -4.3f);
    setup_4_hardware_lights(g_time * 1.8f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(0); render_showdown(1.20f, -g_time * 0.6f); render_particles(1200);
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
            draw_spike(0, 0, 0, 0,0,0, 0.08f, 0.14f, (i & 1) ? 0xFF2266FFu : 0xFFFFBB22u, 0xFFFFFFFFu);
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
            draw_spike(0, 0, 0, 0,0,0, 0.07f, 0.12f, (i & 1) ? 0xFF2266FFu : 0xFFFFDD66u, 0xFFFFFFFFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D); render_particles(1100);
    gu_core_apply_bloom();
}
