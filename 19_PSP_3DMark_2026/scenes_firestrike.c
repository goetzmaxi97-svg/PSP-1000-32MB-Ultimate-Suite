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
#define LIMB_SEGS        10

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

static void draw_limb(float tx, float ty, float tz, float rx, float ry, float rz,
                      float rxb, float rzb, float rxt, float rzt, float h,
                      unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    int vc = (LIMB_SEGS + 1) * 2;
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(vc * sizeof(FsLitVtx));
    if (v) {
        for (int i = 0; i != LIMB_SEGS + 1; ++i) {
            float a = (float)i * (6.2831853f / (float)LIMB_SEGS);
            float ca = cosf(a), sa = sinf(a);
            float u = (float)i * (2.0f / (float)LIMB_SEGS); v[i * 2 + 0] = (FsLitVtx){ u, 0.0f, ctop, ca, 0.2f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (FsLitVtx){ u, 1.0f, cbot, ca, 0.2f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, vc, 0, v);
    }
    sceGumPopMatrix();
}

static void sceGuDisable(GU_TEXTURE_2D); draw_katana(float tx, float ty, float tz, float rx, float ry, float rz,
                        float len, float curve, unsigned int c_hilt, unsigned int c_mid, unsigned int c_tip) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(10 * sizeof(FsLitVtx));
    if (v) {
        for (int s = 0; s != 5; ++s) {
            float f = (float)s * 0.25f;
            float y = -len * 0.45f + f * len;
            float xo = f * f * curve;
            float w = 0.036f * (1.0f - f * 0.92f);
            unsigned int c = (s == 0) ? c_hilt : ((s == 4) ? c_tip : c_mid);
            v[s * 2 + 0] = (FsLitVtx){ 0, f, c, 0, 0, 1, xo - w, y, 0.0f };
            v[s * 2 + 1] = (FsLitVtx){ 1, f, c, 0, 0, 1, xo + w, y, 0.0f };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 10, 0, v);
    }
    sceGumPopMatrix();
}

/* Weisse geschwungene Sanduhr-/Monolith-Statue aus Bild 1 (image_KtODHB) */
static void draw_temple_monolith(float tx, float ty, float tz) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    draw_limb(0, -0.36f, 0, 0,0,0, 0.26f, 0.22f, 0.09f, 0.08f, 0.22f, 0xFFBBBBCCu, 0xFFFFFFFFu);
    draw_limb(0,  0.04f, 0, 0,0,0, 0.09f, 0.08f, 0.20f, 0.16f, 0.22f, 0xFFFFFFFFu, 0xFFDDDDEEu);
    draw_limb(0,  0.32f, 0, 0,0,0, 0.20f, 0.16f, 0.03f, 0.03f, 0.10f, 0xFFDDDDEEu, 0xFFFFFFFFu);
    sceGumPopMatrix();
}

/* 1. Feuer-Daemon (Bild 3, 7, 8: dunkles gezacktes Obsidian + gluehend gelb-orange Lava-Adern + 2 Katanas) */
static void assets_bind_lava_veins(); draw_fire_demon(float slash) {
    unsigned int obs  = 0xFF1A1822u;
    unsigned int rock = 0xFF2E2634u;
    unsigned int lava = 0xFF1866FFu;
    unsigned int core = 0xFF88F4FFu;

    /* Ange winkelte Kriegerbeine + gezackte Obsidian-Stacheln */
    draw_limb(-0.28f, -1.08f,  0.10f,  0.22f, 0,  0.18f, 0.06f, 0.07f, 0.10f, 0.11f, 0.34f, obs, rock);
    draw_limb(-0.36f, -0.78f,  0.14f,  0.0f,  0,  0.25f, 0.10f, 0.10f, 0.02f, 0.02f, 0.16f, rock, lava);
    draw_limb(-0.40f, -0.48f,  0.10f, -0.24f, 0,  0.12f, 0.10f, 0.11f, 0.13f, 0.14f, 0.32f, rock, obs);

    draw_limb( 0.30f, -1.08f, -0.08f, -0.18f, 0, -0.20f, 0.06f, 0.07f, 0.10f, 0.11f, 0.34f, obs, rock);
    draw_limb( 0.37f, -0.78f, -0.06f,  0.0f,  0, -0.25f, 0.10f, 0.10f, 0.02f, 0.02f, 0.16f, rock, lava);
    draw_limb( 0.41f, -0.48f, -0.02f,  0.18f, 0, -0.14f, 0.10f, 0.11f, 0.13f, 0.14f, 0.32f, rock, obs);

    /* Schlanker Torso mit gluehender Lava-Ader & gezackten Ruecken-/Schulterstacheln */
    draw_limb(0.0f, -0.24f, 0.01f, 0.10f, 0.18f, 0, 0.18f, 0.13f, 0.15f, 0.11f, 0.22f, obs, rock);
    draw_limb(0.0f,  0.18f, 0.04f, 0.18f, 0.18f, 0, 0.16f, 0.12f, 0.30f, 0.20f, 0.26f, rock, obs);
    draw_limb(0.0f,  0.16f, 0.19f, 0.18f, 0.18f, 0, 0.03f, 0.02f, 0.09f, 0.03f, 0.32f, lava, core);

    /* Gezackte Obsidian- & Lava-Stacheln an Schultern & Ruecken (wie Bild 7 & 8) */
    draw_limb(-0.38f, 0.44f, -0.02f, 0, 0,  0.72f, 0.11f, 0.11f, 0.01f, 0.01f, 0.28f, obs, lava);
    draw_limb( 0.38f, 0.44f, -0.02f, 0, 0, -0.72f, 0.11f, 0.11f, 0.01f, 0.01f, 0.28f, obs, lava);
    draw_limb(-0.24f, 0.56f, -0.06f, 0, 0,  0.42f, 0.08f, 0.08f, 0.01f, 0.01f, 0.24f, rock, core);
    draw_limb( 0.24f, 0.56f, -0.06f, 0, 0, -0.42f, 0.08f, 0.08f, 0.01f, 0.01f, 0.24f, rock, core);

    /* Hoher, gezackter Fackel-Kopf (Bild 7: loderndes Gesicht + Obsidian-Krone) */
    draw_limb(0.0f, 0.68f, 0.08f, 0.12f, 0.18f, 0, 0.10f, 0.12f, 0.14f, 0.15f, 0.20f, lava, core);
    draw_limb(0.0f, 0.92f, 0.04f,-0.15f, 0.18f, 0, 0.13f, 0.14f, 0.01f, 0.01f, 0.22f, obs, core);

    /* Zwei gebogene Feuer-Katanas (Verlauf: Tiefrot -> Orange -> Weissgluehend) */
    draw_limb(-0.46f,  0.12f, 0.10f,  0.30f + slash, 0,  0.38f, 0.05f, 0.05f, 0.08f, 0.08f, 0.24f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D); draw_katana(-0.68f, -0.36f, 0.34f,  0.45f + slash, 0,  0.28f, 0.88f, 0.16f, 0xFF0011AAu, lava, 0xFFFFFFFFu);
    draw_limb( 0.44f,  0.10f, 0.16f, -0.50f - slash, 0, -0.32f, 0.05f, 0.05f, 0.08f, 0.08f, 0.24f, rock, lava);
    sceGuDisable(GU_TEXTURE_2D); draw_katana( 0.84f,  0.04f, 0.44f, -0.15f - slash, 0.20f, -1.22f, 0.90f, -0.16f, 0xFF0011AAu, lava, 0xFFFFFFFFu);
}

/* 2. Fluessig-Chrom Eis-Assassinin (Bild 5 & 6: hochglaenzendes Silber/Chrom + gebogener Zopf + 2 Eis-Klingen) */
static void assets_bind_chrome(); draw_ice_assassin(float t, float guard) {
    unsigned int chr_dark = 0xFF787068u;
    unsigned int chr_hi   = 0xFFFFFFFFu;
    unsigned int ice_cyan = 0xFFFFEE88u;

    draw_limb(-0.30f, -0.92f,  0.14f,  0.28f, 0,  0.34f, 0.055f, 0.055f, 0.085f, 0.095f, 0.46f, chr_dark, chr_hi);
    draw_limb( 0.32f, -0.92f, -0.12f, -0.28f, 0, -0.38f, 0.055f, 0.055f, 0.085f, 0.095f, 0.46f, chr_hi, chr_dark);

    draw_limb(0.0f, -0.32f, 0.01f, 0.08f, -0.22f, 0, 0.18f, 0.12f, 0.13f, 0.10f, 0.22f, chr_dark, chr_hi);
    draw_limb(0.0f,  0.14f, 0.02f, 0.14f, -0.22f, 0, 0.13f, 0.10f, 0.23f, 0.15f, 0.24f, chr_hi, chr_dark);
    draw_limb(0.0f,  0.14f, 0.16f, 0.14f, -0.22f, 0, 0.02f, 0.01f, 0.07f, 0.02f, 0.22f, ice_cyan, chr_hi);

    /* Runder Chrom-Kopf + geschwungener Chrom-Zopf (Bild 6 unten rechts) */
    draw_limb(0.0f, 0.58f, 0.06f, 0.05f, -0.25f, 0, 0.09f, 0.10f, 0.11f, 0.12f, 0.15f, chr_dark, chr_hi);
    draw_limb(-0.12f, 0.46f, -0.14f, 0.45f + sinf(t * 3.0f) * 0.12f, 0, 0.28f, 0.015f, 0.015f, 0.045f, 0.045f, 0.28f, ice_cyan, chr_hi);

    /* Zwei gekreuzte eisblaue Energie-Klingen an den Unterarmen (Bild 5) */
    float pulse = 0.03f * sinf(t * 5.0f);
    draw_limb(-0.30f, 0.24f, 0.18f, -0.75f,  0.30f,  0.45f, 0.04f, 0.04f, 0.06f, 0.06f, 0.22f, chr_dark, chr_hi);
    draw_limb( 0.30f, 0.22f, 0.20f, -0.75f, -0.30f, -0.45f, 0.04f, 0.04f, 0.06f, 0.06f, 0.22f, chr_dark, chr_hi);
    sceGuDisable(GU_TEXTURE_2D); draw_katana(0.04f, 0.30f + pulse, 0.35f,  0.10f, -0.15f,  1.32f + guard, 0.78f, 0.08f, ice_cyan, chr_hi, chr_hi);
    sceGuDisable(GU_TEXTURE_2D); draw_katana(0.01f, 0.20f - pulse, 0.31f, -0.10f,  0.15f, -1.38f - guard, 0.74f, -0.08f, ice_cyan, chr_hi, chr_hi);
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
    sceGuAmbient(0xFF4A4858u);

    ScePspFVector3 p0 = { -1.5f + sinf(t * 3.0f) * 0.25f, 0.5f, -3.5f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFF1866FFu); sceGuLightColor(0, GU_SPECULAR, 0xFF88DDFFu);
    sceGuLightAtt(0, 0.45f, 0.10f, 0.02f);

    ScePspFVector3 p1 = { 1.5f - sinf(t * 2.7f) * 0.25f, 0.6f, -3.5f };
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFEE99u); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu);
    sceGuLightAtt(1, 0.45f, 0.10f, 0.02f);

    ScePspFVector3 p2 = { 1.8f, 3.2f, -6.0f }, d2 = { -0.2f, -1.0f, 0.3f };
    sceGuLight(2, GU_SPOTLIGHT, GU_DIFFUSE, &p2); sceGuLightSpot(2, &d2, 5.0f, 0.7f);
    sceGuLightColor(2, GU_DIFFUSE, 0xFFCCDDEEu); sceGuLightAtt(2, 0.4f, 0.08f, 0.02f);

    ScePspFVector3 p3 = { 0.0f, -1.4f, -4.5f };
    sceGuLight(3, GU_POINTLIGHT, GU_DIFFUSE, &p3);
    sceGuLightColor(3, GU_DIFFUSE, 0xFF1166FFu); sceGuLightAtt(3, 0.5f, 0.12f, 0.03f);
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

/* Gezackte Obsidian-Bogenbruecke ueber dem Lava-Abgrund (wie Bild 2, 4, 5) */
static void draw_spiked_arch_bridge(void) {
    for (int s = -5; s != 6; ++s) {
        float x = (float)s * 0.48f;
        float arch_y = -1.42f - (float)(s * s) * 0.018f;
        draw_limb(x, arch_y, -4.3f, 0, 0, 1.57f, 0.14f, 0.72f, 0.14f, 0.72f, 0.26f, 0xFF1A1822u, 0xFF322A38u);
        /* Nach unten haengende Stalaktiten & nach oben ragende Obsidian-Dornen (wie Bild 2 & 5) */
        draw_limb(x, arch_y - 0.32f, -4.3f, 0, 0, 3.14f, 0.09f, 0.09f, 0.01f, 0.01f, 0.24f, 0xFF18161Eu, 0xFF1866FFu);
        if ((s & 1) != 0) {
            draw_limb(x, arch_y + 0.24f, -3.62f, 0, 0, 0.0f, 0.05f, 0.05f, 0.008f, 0.008f, 0.22f, 0xFF1A1822u, 0xFF555566u);
            draw_limb(x, arch_y + 0.24f, -4.98f, 0, 0, 0.0f, 0.05f, 0.05f, 0.008f, 0.008f, 0.22f, 0xFF1A1822u, 0xFF555566u);
        }
    }
}

static void draw_cave_hall(int bridge_mode) {
    sceGuDisable(GU_TEXTURE_2D);
    const int SEG = 8;
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(SEG * 12 * sizeof(FsLitVtx));
    if (!v) return;
    int idx = 0;
    for (int s = 0; s != SEG; ++s) {
        float z0 = -11.2f + (float)s * 1.3f, z1 = z0 + 1.3f;
        unsigned int fc = bridge_mode ? 0xFF1844CCu : 0xFF282228u; /* Gluehende Lava unter der Bruecke! */
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0, -4.8f, -1.85f, z0 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0, -4.8f, -1.85f, z1 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0,  4.8f, -1.85f, z1 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0, -4.8f, -1.85f, z0 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0,  4.8f, -1.85f, z1 };
        v[idx++] = (FsLitVtx){ 0, 0, fc, 0,1,0,  4.8f, -1.85f, z0 };
        if (!bridge_mode) {
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF201E26u, 1,0,0, -4.6f,  2.4f, z0 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF201E26u, 1,0,0, -4.6f, -1.85f, z0 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF201E26u, 1,0,0, -4.6f, -1.85f, z1 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF201E26u, 1,0,0, -4.6f,  2.4f, z0 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF201E26u, 1,0,0, -4.6f, -1.85f, z1 };
            v[idx++] = (FsLitVtx){ 0, 0, 0xFF201E26u, 1,0,0, -4.6f,  2.4f, z1 };
        }
    }
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, idx, 0, v);

    /* Gotische Saeulen links + Weisse Sci-Fi-Fassade & Cyan/Pink Neon-Schilder rechts (Bild 1 & 3) */
    draw_limb(-3.6f, 0.2f, -6.5f, 0,0,0, 0.26f, 0.26f, 0.22f, 0.22f, 1.8f, 0xFF24222Au, 0xFF3A3644u);
    draw_limb(-3.6f, 0.2f, -8.5f, 0,0,0, 0.26f, 0.26f, 0.22f, 0.22f, 1.8f, 0xFF24222Au, 0xFF3A3644u);
    draw_limb(-3.3f, 0.8f, -5.8f, 0,0,0, 0.06f, 0.06f, 0.06f, 0.06f, 0.45f, 0xFF1844FFu, 0xFF66BBFFu); /* Rotes Neon-Schild links */

    draw_limb( 3.6f, 0.1f, -6.8f, 0,0,0, 0.45f, 0.85f, 0.45f, 0.85f, 1.7f, 0xFF8899AAu, 0xFFDDEEFFu); /* Weisse Sci-Fi-Fassade rechts */
    draw_limb( 3.1f, 0.6f, -6.2f, 0,0,0, 0.05f, 0.18f, 0.05f, 0.18f, 0.55f, 0xFFFFDD44u, 0xFFFFFFFFu); /* Cyan Neon-Schild */
    draw_limb( 3.1f, 1.3f, -7.2f, 0,0,0, 0.05f, 0.35f, 0.05f, 0.35f, 0.16f, 0xFFAA44FFu, 0xFFFF88FFu); /* Pink Neon-Banner */

    if (bridge_mode) {
        draw_spiked_arch_bridge();
    } else {
        draw_temple_monolith(0.0f, -1.15f, -6.8f); /* Weisse Sanduhr-Statue aus Bild 1 */
    }
    draw_round_moon(2.2f, 1.65f, -10.5f, 0.58f);
    sceGuEnable(GU_TEXTURE_2D);
}
static void setup_3d_camera(float cam_x, float cam_y, float cam_z, float look_z) {
    sceGuClearColor(0xFF1C181Au);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 480.0f / 272.0f, 0.5f, 35.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { cam_x, cam_y, cam_z }, center = { 0.0f, -0.05f, look_z }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &center, &up);
}

static void draw_magma_drone(float t, float phase) {
    float bob = sinf(t * 2.8f + phase) * 0.09f;
    draw_limb(0, bob + 0.05f, 0, 0.12f, t * 0.8f + phase, 0, 0.28f, 0.22f, 0.14f, 0.12f, 0.07f, 0xFF222A3Cu, 0xFF445577u);
    draw_limb(0, bob - 0.04f, 0.03f, 0, 0, 0, 0.10f, 0.08f, 0.18f, 0.14f, 0.05f, 0xFF1866FFu, 0xFF88EEFFu);
    for (int a = 0; a != 6; ++a) {
        float side = (a < 3) ? -1.0f : 1.0f;
        float zoff = (float)((a % 3) - 1) * 0.15f;
        draw_limb(side * 0.34f, bob - 0.06f, zoff, 0, 0, side * 0.72f, 0.024f, 0.024f, 0.006f, 0.006f, 0.24f, 0xFF28303Eu, 0xFF1866FFu);
    }
}

static void render_showdown(float dist, float rot_offset) {
    sceGuDisable(GU_TEXTURE_2D);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_l = { -dist, 0.0f, -4.3f };
    sceGumTranslate(&p_l); sceGumRotateY(0.45f + rot_offset * 0.35f);
    assets_bind_lava_veins(); draw_fire_demon(sinf(g_time * 2.4f) * 0.25f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d1 = { -dist - 0.55f, 1.15f, -5.1f };
    sceGumTranslate(&p_d1); draw_magma_drone(g_time, 0.0f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_r = { dist, 0.0f, -4.3f };
    sceGumTranslate(&p_r); sceGumRotateY(-0.45f - rot_offset * 0.35f);
    assets_bind_chrome(); draw_ice_assassin(g_time, cosf(g_time * 3.0f) * 0.15f);

    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_d2 = { dist + 0.65f, 1.05f, -5.4f };
    sceGumTranslate(&p_d2); draw_magma_drone(g_time, 2.1f);

    sceGuEnable(GU_TEXTURE_2D);
}

/* Schraege volumetrische Lichtstrahlen (God-Rays aus Bild 1 & 4) + Funken-Partikel */
static void render_particles(int count) {
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x333333u, 0x888888u);

    FsLitVtx *rays = (FsLitVtx *)sceGuGetMemory(18 * sizeof(FsLitVtx));
    if (rays) {
        for (int r = 0; r != 3; ++r) {
            float x0 = -1.6f + (float)r * 1.4f;
            rays[r * 6 + 0] = (FsLitVtx){ 0,0, 0x4488BBDDu, 0,0,1, x0,        2.8f, -6.5f };
            rays[r * 6 + 1] = (FsLitVtx){ 0,0, 0x00112233u, 0,0,1, x0 - 0.9f,-1.6f, -4.5f };
            rays[r * 6 + 2] = (FsLitVtx){ 0,0, 0x00112233u, 0,0,1, x0 - 0.1f,-1.6f, -4.5f };
            rays[r * 6 + 3] = (FsLitVtx){ 0,0, 0x4488BBDDu, 0,0,1, x0,        2.8f, -6.5f };
            rays[r * 6 + 4] = (FsLitVtx){ 0,0, 0x00112233u, 0,0,1, x0 - 0.1f,-1.6f, -4.5f };
            rays[r * 6 + 5] = (FsLitVtx){ 0,0, 0x4488BBDDu, 0,0,1, x0 + 0.5f, 2.8f, -6.5f };
        }
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, rays);
    }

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
    draw_cave_hall(0); render_showdown(1.35f, sinf(g_time * 0.5f) * 0.4f); render_particles(1100);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt1_update(float dt) { g_time += dt; step_particles(dt); }
void fs_gt1_render(void) {
    setup_3d_camera(sinf(g_time * 0.7f) * 0.85f, 0.15f, -0.5f, -4.3f);
    setup_4_hardware_lights(g_time * 1.4f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(1); render_showdown(1.25f, g_time * 0.45f); render_particles(FS_MAX_PARTICLES);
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
            draw_limb(0, 0, 0, 0,0,0, 0.10f, 0.10f, 0.03f, 0.03f, 0.10f,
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
            draw_limb(0, 0, 0, 0,0,0, 0.08f, 0.08f, 0.02f, 0.02f, 0.08f,
                      (i & 1) ? 0xFF2266FFu : 0xFFFFDD66u, 0xFFFFFFFFu);
        }
    }
    sceGuEnable(GU_TEXTURE_2D); render_particles(1300);
    gu_core_apply_bloom();
}
