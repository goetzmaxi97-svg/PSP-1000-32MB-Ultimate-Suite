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

#define FS_MAX_PARTICLES 1600
#define FS_MAX_BODIES    192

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

static void draw_lit_box(float cx, float cy, float cz, float hx, float hy, float hz, unsigned int col) {
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(36 * sizeof(FsLitVtx));
    if (!v) return;
    float x0 = cx - hx, x1 = cx + hx, y0 = cy - hy, y1 = cy + hy, z0 = cz - hz, z1 = cz + hz;
    FsLitVtx q[36] = {
        {0,0,col, 0,0,1, x0,y1,z1}, {0,1,col, 0,0,1, x0,y0,z1}, {1,1,col, 0,0,1, x1,y0,z1},
        {0,0,col, 0,0,1, x0,y1,z1}, {1,1,col, 0,0,1, x1,y0,z1}, {1,0,col, 0,0,1, x1,y1,z1},
        {0,0,col, 0,0,-1, x1,y1,z0}, {0,1,col, 0,0,-1, x1,y0,z0}, {1,1,col, 0,0,-1, x0,y0,z0},
        {0,0,col, 0,0,-1, x1,y1,z0}, {1,1,col, 0,0,-1, x0,y0,z0}, {1,0,col, 0,0,-1, x0,y1,z0},
        {0,0,col, -1,0,0, x0,y1,z0}, {0,1,col, -1,0,0, x0,y0,z0}, {1,1,col, -1,0,0, x0,y0,z1},
        {0,0,col, -1,0,0, x0,y1,z0}, {1,1,col, -1,0,0, x0,y0,z1}, {1,0,col, -1,0,0, x0,y1,z1},
        {0,0,col, 1,0,0, x1,y1,z1}, {0,1,col, 1,0,0, x1,y0,z1}, {1,1,col, 1,0,0, x1,y0,z0},
        {0,0,col, 1,0,0, x1,y1,z1}, {1,1,col, 1,0,0, x1,y0,z0}, {1,0,col, 1,0,0, x1,y1,z0},
        {0,0,col, 0,1,0, x0,y1,z0}, {0,1,col, 0,1,0, x0,y1,z1}, {1,1,col, 0,1,0, x1,y1,z1},
        {0,0,col, 0,1,0, x0,y1,z0}, {1,1,col, 0,1,0, x1,y1,z1}, {1,0,col, 0,1,0, x1,y1,z0},
        {0,0,col, 0,-1,0, x0,y0,z1}, {0,1,col, 0,-1,0, x0,y0,z0}, {1,1,col, 0,-1,0, x1,y0,z0},
        {0,0,col, 0,-1,0, x0,y0,z1}, {1,1,col, 0,-1,0, x1,y0,z0}, {1,0,col, 0,-1,0, x1,y0,z1}
    };
    memcpy(v, q, sizeof(q));
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 36, 0, v);
}

static void draw_rotated_part(float tx, float ty, float tz, float rx, float ry, float rz,
                              float hx, float hy, float hz, unsigned int col) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    draw_lit_box(0, 0, 0, hx, hy, hz, col);
    sceGumPopMatrix();
}

/* 1. Feuer-Daemonenkrieger (Bild 2: gezackte Magma-Ruestung + 2 Feuerschwerter + Drohne) */
static void draw_fire_demon(float t) {
    unsigned int dark_rock = 0xFF222238u;
    unsigned int magma_glow = 0xFF1866FFu; /* ABGR: leuchtendes Feuer-Orange */
    unsigned int blade_hot  = 0xFF44CCFFu;

    /* Breiter Kampfstand (angewinkelte Beine & Klauenfuesse) */
    draw_rotated_part(-0.32f, -1.15f,  0.08f,  0.18f, 0.0f,  0.22f, 0.11f, 0.34f, 0.13f, dark_rock);
    draw_rotated_part(-0.44f, -0.55f,  0.14f, -0.22f, 0.0f,  0.15f, 0.13f, 0.32f, 0.14f, dark_rock);
    draw_rotated_part( 0.34f, -1.15f, -0.06f, -0.15f, 0.0f, -0.24f, 0.11f, 0.34f, 0.13f, dark_rock);
    draw_rotated_part( 0.45f, -0.55f, -0.02f,  0.15f, 0.0f, -0.16f, 0.13f, 0.32f, 0.14f, dark_rock);

    /* Gezackter Torso & glühende Magma-Rippen */
    draw_rotated_part(0.0f, -0.18f, 0.0f, 0.12f, 0.15f, 0.0f, 0.24f, 0.22f, 0.18f, dark_rock);
    draw_rotated_part(0.0f,  0.24f, 0.04f, 0.18f, 0.15f, 0.0f, 0.34f, 0.30f, 0.22f, dark_rock);
    draw_rotated_part(0.0f,  0.24f, 0.22f, 0.18f, 0.15f, 0.0f, 0.18f, 0.22f, 0.05f, magma_glow);

    /* Gezackte Kristall-Stacheln an Schultern & Ruecken */
    draw_rotated_part(-0.46f, 0.48f, 0.0f,  0.0f, 0.0f,  0.55f, 0.12f, 0.26f, 0.14f, dark_rock);
    draw_rotated_part(-0.56f, 0.62f, 0.0f,  0.0f, 0.0f,  0.75f, 0.05f, 0.22f, 0.06f, magma_glow);
    draw_rotated_part( 0.46f, 0.48f, 0.0f,  0.0f, 0.0f, -0.55f, 0.12f, 0.26f, 0.14f, dark_rock);
    draw_rotated_part( 0.56f, 0.62f, 0.0f,  0.0f, 0.0f, -0.75f, 0.05f, 0.22f, 0.06f, magma_glow);

    /* Kopf mit hoher gezackter Krone & gluehendem Visier */
    draw_rotated_part(0.0f, 0.74f, 0.08f, 0.10f, 0.15f, 0.0f, 0.16f, 0.24f, 0.18f, dark_rock);
    draw_rotated_part(0.0f, 0.96f, 0.02f, -0.25f, 0.15f, 0.0f, 0.11f, 0.18f, 0.14f, magma_glow);
    draw_rotated_part(0.0f, 0.72f, 0.24f, 0.10f, 0.15f, 0.0f, 0.11f, 0.05f, 0.04f, blade_hot);

    /* Linker & Rechter Arm + Zwei geschwungene gluehende Feuer-Katanas */
    draw_rotated_part(-0.54f, 0.12f, 0.10f, 0.35f, 0.0f,  0.35f, 0.09f, 0.28f, 0.10f, dark_rock);
    draw_rotated_part(-0.68f, -0.38f, 0.28f, 0.45f, 0.0f, 0.22f, 0.025f, 0.78f, 0.055f, blade_hot);

    draw_rotated_part( 0.52f, 0.10f, 0.16f, -0.55f, 0.0f, -0.28f, 0.09f, 0.28f, 0.10f, dark_rock);
    draw_rotated_part( 0.88f, 0.02f, 0.42f, -0.15f, 0.20f, -1.25f, 0.025f, 0.82f, 0.055f, blade_hot);

    /* Schwebende 6-armige Magma-Drohne rechts oben (wie im 2. Screenshot) */
    float dy = 0.78f + sinf(t * 2.8f) * 0.10f;
    draw_rotated_part(1.45f, dy, -0.4f, 0.15f, t * 0.8f, 0.0f, 0.28f, 0.10f, 0.22f, 0xFF3355AAu);
    draw_rotated_part(1.45f, dy - 0.06f, -0.35f, 0.0f, 0.0f, 0.0f, 0.14f, 0.06f, 0.12f, blade_hot);
    for (int a = 0; a < 6; ++a) {
        float side = (a < 3) ? -1.0f : 1.0f;
        float off  = (float)((a % 3) - 1) * 0.14f;
        draw_rotated_part(1.45f + side * 0.36f, dy - 0.08f, -0.4f + off,
                          0.0f, 0.0f, side * 0.65f, 0.22f, 0.02f, 0.02f, magma_glow);
    }
}

/* 2. Eis-/Cyber-Assassinin (Bild 1: dunkler Anzug mit weissen Neon-Bahnen + gekreuzte Eisklingen) */
static void draw_ice_assassin(float t) {
    unsigned int suit_dark = 0xFF28201Cu;
    unsigned int neon_ice  = 0xFFFFEEAAu; /* ABGR: leuchtendes Eis-Weiss/Cyan */
    unsigned int blade_ice = 0xFFFFDD66u;

    /* Dynamischer Ausfallschritt */
    draw_rotated_part(-0.34f, -0.95f,  0.12f,  0.25f, 0.0f,  0.32f, 0.10f, 0.48f, 0.11f, suit_dark);
    draw_rotated_part(-0.34f, -0.95f,  0.22f,  0.25f, 0.0f,  0.32f, 0.03f, 0.44f, 0.02f, neon_ice);
    draw_rotated_part( 0.36f, -0.95f, -0.10f, -0.25f, 0.0f, -0.36f, 0.10f, 0.48f, 0.11f, suit_dark);
    draw_rotated_part( 0.36f, -0.95f,  0.01f, -0.25f, 0.0f, -0.36f, 0.03f, 0.44f, 0.02f, neon_ice);

    /* Schlanker Torso & leuchtende Neon-Linien auf Brust & Huefte */
    draw_rotated_part(0.0f, -0.24f, 0.0f,  0.08f, -0.20f, 0.0f, 0.22f, 0.22f, 0.15f, suit_dark);
    draw_rotated_part(0.0f,  0.18f, 0.02f, 0.12f, -0.20f, 0.0f, 0.28f, 0.28f, 0.18f, suit_dark);
    draw_rotated_part(-0.11f, 0.18f, 0.19f, 0.12f, -0.20f,  0.12f, 0.035f, 0.25f, 0.02f, neon_ice);
    draw_rotated_part( 0.11f, 0.18f, 0.19f, 0.12f, -0.20f, -0.12f, 0.035f, 0.25f, 0.02f, neon_ice);

    /* Kopf mit Cyber-Maske & weissen Gesichtsstreifen + Zopf */
    draw_rotated_part(0.0f, 0.68f, 0.06f, 0.05f, -0.25f, 0.0f, 0.15f, 0.19f, 0.16f, suit_dark);
    draw_rotated_part(-0.06f, 0.68f, 0.21f, 0.05f, -0.25f, 0.0f, 0.025f, 0.14f, 0.02f, neon_ice);
    draw_rotated_part( 0.06f, 0.68f, 0.21f, 0.05f, -0.25f, 0.0f, 0.025f, 0.14f, 0.02f, neon_ice);
    draw_rotated_part(-0.12f, 0.45f, -0.14f, 0.20f, 0.0f, 0.15f, 0.04f, 0.26f, 0.04f, suit_dark);

    /* Angehobene Arme & zwei gekreuzte leuchtende Eis-Klingen vor der Brust (wie Bild 1) */
    float pulse = 0.03f * sinf(t * 5.0f);
    draw_rotated_part(-0.36f, 0.28f, 0.18f, -0.75f, 0.30f,  0.45f, 0.07f, 0.24f, 0.08f, suit_dark);
    draw_rotated_part( 0.36f, 0.26f, 0.20f, -0.75f, -0.30f, -0.45f, 0.07f, 0.24f, 0.08f, suit_dark);

    draw_rotated_part(0.05f, 0.34f + pulse, 0.36f, 0.10f, -0.15f,  1.32f, 0.022f, 0.76f, 0.045f, blade_ice);
    draw_rotated_part(0.02f, 0.24f - pulse, 0.32f, -0.10f, 0.15f, -1.38f, 0.022f, 0.72f, 0.045f, neon_ice);
}
void fs_scenes_init(void) {
    g_time = 0.0f; g_seed = 1337u;
    if (!g_particles) g_particles = (VfpuParticle *)memalign(16, FS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (!g_bodies)    g_bodies    = (RigidBody *)memalign(16, FS_MAX_BODIES * sizeof(RigidBody));
    for (int i = 0; i < FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() * 2.0f - 1.0f) * 2.4f;
        g_particles[i].y = -1.4f + fs_randf() * 2.8f;
        g_particles[i].z = -2.2f - fs_randf() * 4.5f;
        g_particles[i].life = fs_randf();
        g_particles[i].vx = (fs_randf() - 0.5f) * 0.5f;
        g_particles[i].vy = 0.6f + fs_randf() * 1.2f;
        g_particles[i].vz = (fs_randf() - 0.5f) * 0.5f;
        g_particles[i].decay = 0.45f + fs_randf() * 0.4f;
        g_particles[i].color = (i & 1) ? 0x02BFu : 0x1EEFu;
        g_particles[i].size  = (unsigned short)(16 + (i % 20));
    }
    for (int i = 0; i < FS_MAX_BODIES; ++i) {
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

static void setup_4_hardware_lights(float t) {
    sceGuEnable(GU_LIGHTING);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuEnable(GU_LIGHT2); sceGuEnable(GU_LIGHT3);
    sceGuAmbient(0xFF282430u);

    ScePspFVector3 p0 = { -1.6f + sinf(t * 3.0f) * 0.25f, 0.5f, -3.6f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFF1166FFu); sceGuLightColor(0, GU_SPECULAR, 0xFF55AAFFu);
    sceGuLightAtt(0, 0.5f, 0.12f, 0.03f);

    ScePspFVector3 p1 = { 1.6f - sinf(t * 2.7f) * 0.25f, 0.6f, -3.6f };
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFEEAAu); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu);
    sceGuLightAtt(1, 0.5f, 0.12f, 0.03f);

    ScePspFVector3 p2 = { 0.0f, 3.0f, -3.8f }, d2 = { 0.0f, -1.0f, -0.1f };
    sceGuLight(2, GU_SPOTLIGHT, GU_DIFFUSE, &p2); sceGuLightSpot(2, &d2, 5.0f, 0.7f);
    sceGuLightColor(2, GU_DIFFUSE, 0xFFCCDDEEu); sceGuLightAtt(2, 0.4f, 0.08f, 0.02f);

    ScePspFVector3 p3 = { 0.0f, -1.2f, -4.5f };
    sceGuLight(3, GU_POINTLIGHT, GU_DIFFUSE, &p3);
    sceGuLightColor(3, GU_DIFFUSE, 0xFF0044CCu); sceGuLightAtt(3, 0.6f, 0.15f, 0.04f);
}
static void draw_cave_hall(void) {
    assets_bind_magma();
    const int SEG = 8;
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(SEG * 18 * sizeof(FsLitVtx));
    if (!v) return;
    int idx = 0;
    for (int s = 0; s < SEG; ++s) {
        float z0 = -11.2f + (float)s * 1.3f, z1 = z0 + 1.3f;
        float v0 = (float)s * 0.75f, v1 = v0 + 0.75f;
        /* Basalt-Boden */
        v[idx++] = (FsLitVtx){ 0, v0, 0xFFBBBBCCu, 0,1,0, -4.4f, -1.65f, z0 };
        v[idx++] = (FsLitVtx){ 0, v1, 0xFFBBBBCCu, 0,1,0, -4.4f, -1.65f, z1 };
        v[idx++] = (FsLitVtx){ 4, v1, 0xFFBBBBCCu, 0,1,0,  4.4f, -1.65f, z1 };
        v[idx++] = (FsLitVtx){ 0, v0, 0xFFBBBBCCu, 0,1,0, -4.4f, -1.65f, z0 };
        v[idx++] = (FsLitVtx){ 4, v1, 0xFFBBBBCCu, 0,1,0,  4.4f, -1.65f, z1 };
        v[idx++] = (FsLitVtx){ 4, v0, 0xFFBBBBCCu, 0,1,0,  4.4f, -1.65f, z0 };
        /* Linke Felswand */
        v[idx++] = (FsLitVtx){ 0, v0, 0xFF667788u, 1,0,0, -4.4f,  2.4f, z0 };
        v[idx++] = (FsLitVtx){ 0, v1, 0xFF667788u, 1,0,0, -4.4f, -1.65f, z0 };
        v[idx++] = (FsLitVtx){ 2, v1, 0xFF667788u, 1,0,0, -4.4f, -1.65f, z1 };
        v[idx++] = (FsLitVtx){ 0, v0, 0xFF667788u, 1,0,0, -4.4f,  2.4f, z0 };
        v[idx++] = (FsLitVtx){ 2, v1, 0xFF667788u, 1,0,0, -4.4f, -1.65f, z1 };
        v[idx++] = (FsLitVtx){ 2, v0, 0xFF667788u, 1,0,0, -4.4f,  2.4f, z1 };
        /* Rechte Felswand */
        v[idx++] = (FsLitVtx){ 0, v0, 0xFF667788u, -1,0,0, 4.4f,  2.4f, z1 };
        v[idx++] = (FsLitVtx){ 0, v1, 0xFF667788u, -1,0,0, 4.4f, -1.65f, z1 };
        v[idx++] = (FsLitVtx){ 2, v1, 0xFF667788u, -1,0,0, 4.4f, -1.65f, z0 };
        v[idx++] = (FsLitVtx){ 0, v0, 0xFF667788u, -1,0,0, 4.4f,  2.4f, z1 };
        v[idx++] = (FsLitVtx){ 2, v1, 0xFF667788u, -1,0,0, 4.4f, -1.65f, z0 };
        v[idx++] = (FsLitVtx){ 2, v0, 0xFF667788u, -1,0,0, 4.4f,  2.4f, z0 };
    }
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, idx, 0, v);

    /* Futuristische Skyline & leuchtender Vollmond im Hintergrund (wie Bild 1) */
    assets_bind_scifi();
    draw_lit_box( 2.8f,  1.45f, -10.5f, 0.55f, 0.55f, 0.05f, 0xFFFFEECCu);
    draw_lit_box( 1.9f, -0.35f, -9.8f,  0.32f, 1.30f, 0.32f, 0xFF556688u);
    draw_lit_box( 2.7f, -0.15f, -9.5f,  0.36f, 1.50f, 0.36f, 0xFF667799u);
    draw_lit_box( 3.5f, -0.45f, -9.8f,  0.30f, 1.20f, 0.30f, 0xFF445577u);
    draw_lit_box(-2.8f, -0.25f, -9.6f,  0.40f, 1.40f, 0.40f, 0xFF443333u);
}

static void setup_3d_camera(float cam_x, float cam_y, float cam_z, float look_z) {
    sceGuClearColor(0xFF1E1614u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 480.0f / 272.0f, 0.5f, 35.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { cam_x, cam_y, cam_z }, center = { 0.0f, -0.05f, look_z }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &center, &up);
}

static void render_statues(float rot_offset) {
    /* Links: Feuer-Daemonenkrieger mit Doppel-Feuerschwertern & Drohne */
    assets_bind_magma();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_l = { -1.35f, 0.0f, -4.3f };
    sceGumTranslate(&p_l); sceGumRotateY(0.35f + rot_offset);
    draw_fire_demon(g_time);

    /* Rechts: Eis-/Cyber-Assassinin mit gekreuzten Neon-Eisklingen */
    assets_bind_scifi();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    ScePspFVector3 p_r = { 1.35f, 0.0f, -4.3f };
    sceGumTranslate(&p_r); sceGumRotateY(-0.35f - rot_offset);
    draw_ice_assassin(g_time);
}
static void render_particles(int count) {
    if (!g_particles) return;
    if (count > FS_MAX_PARTICLES) count = FS_MAX_PARTICLES;
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x888888u, 0x888888u);

    FsSprite2D *sp = (FsSprite2D *)sceGuGetMemory(count * 2 * sizeof(FsSprite2D));
    if (sp) {
        int n = 0;
        for (int i = 0; i < count; ++i) {
            float z = -g_particles[i].z;
            if (z < 0.8f) continue;
            int sx = 240 + (int)((g_particles[i].x * 230.0f) / z);
            int sy = 136 - (int)((g_particles[i].y * 230.0f) / z);
            int sz = (int)(10.0f / z); if (sz < 1) sz = 1; if (sz > 5) sz = 5;
            if (sx < 0 || sx >= 480 || sy < 0 || sy >= 272) continue;
            sp[n++] = (FsSprite2D){ 0, 0, g_particles[i].color, (short)sx, (short)sy, 0 };
            sp[n++] = (FsSprite2D){ 0, 0, g_particles[i].color, (short)(sx + sz), (short)(sy + sz), 0 };
        }
        if (n > 0) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, sp);
    }
    sceGuDisable(GU_BLEND); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

static void step_particles(float dt) {
    if (!g_particles) return;
    for (int i = 0; i < FS_MAX_PARTICLES; ++i) {
        g_particles[i].x += g_particles[i].vx * dt;
        g_particles[i].y += g_particles[i].vy * dt;
        g_particles[i].z += g_particles[i].vz * dt;
        if (g_particles[i].y > 2.2f) g_particles[i].y = -1.5f;
    }
}
static void step_bodies(int count, float dt) {
    if (!g_bodies) return;
    for (int i = 0; i < count; ++i) {
        g_bodies[i].vel[1] -= 4.5f * dt;
        g_bodies[i].pos[0] += g_bodies[i].vel[0] * dt;
        g_bodies[i].pos[1] += g_bodies[i].vel[1] * dt;
        g_bodies[i].pos[2] += g_bodies[i].vel[2] * dt;
        g_bodies[i].rot[0] += g_bodies[i].ang_vel[0] * dt;
        g_bodies[i].rot[1] += g_bodies[i].ang_vel[1] * dt;
        if (g_bodies[i].pos[1] < -1.45f) {
            g_bodies[i].pos[1] = -1.45f;
            g_bodies[i].vel[1] = -g_bodies[i].vel[1] * 0.78f;
        }
    }
}

void fs_demo_update(float dt) { g_time += dt; if (g_particles) step_particles(dt); }
void fs_demo_render(void) {
    setup_3d_camera(sinf(g_time * 0.45f) * 1.1f, 0.25f + sinf(g_time * 0.3f) * 0.2f, -0.4f, -4.3f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); render_statues(sinf(g_time * 0.6f) * 0.35f); render_particles(900);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt1_update(float dt) { g_time += dt; if (g_particles) step_particles(dt); }
void fs_gt1_render(void) {
    setup_3d_camera(sinf(g_time * 0.8f) * 0.7f, 0.15f, -0.5f, -4.3f);
    setup_4_hardware_lights(g_time * 1.4f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); render_statues(g_time * 0.5f); render_particles(FS_MAX_PARTICLES);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt2_update(float dt) { g_time += dt; if (g_particles) step_particles(dt); }
void fs_gt2_render(void) {
    setup_3d_camera(cosf(g_time * 0.9f) * 0.9f, 0.35f, -0.6f, -4.3f);
    setup_4_hardware_lights(g_time * 1.8f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); render_statues(-g_time * 0.7f); render_particles(1200);
    gu_core_apply_bloom();
}

void fs_phys_update(float dt) { g_time += dt; if (g_bodies) step_bodies(FS_MAX_BODIES, dt); }
void fs_phys_render(void) {
    setup_3d_camera(0.0f, 0.2f, -0.4f, -3.8f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); assets_bind_scifi();
    if (g_bodies) {
        for (int i = 0; i < FS_MAX_BODIES; ++i) {
            if (!g_bodies[i].active) continue;
            sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
            ScePspFVector3 pos = { g_bodies[i].pos[0], g_bodies[i].pos[1], g_bodies[i].pos[2] };
            sceGumTranslate(&pos); sceGumRotateXYZ((ScePspFVector3 *)&g_bodies[i].rot);
            draw_lit_box(0, 0, 0, 0.11f, 0.11f, 0.11f, (i & 1) ? 0xFF2266FFu : 0xFFFFBB22u);
        }
    }
    sceGuDisable(GU_LIGHTING);
}

void fs_comb_update(float dt) {
    g_time += dt;
    if (g_particles) step_particles(dt);
    if (g_bodies)    step_bodies(96, dt);
}
void fs_comb_render(void) {
    setup_3d_camera(sinf(g_time * 0.7f) * 0.8f, 0.25f, -0.5f, -4.2f);
    setup_4_hardware_lights(g_time * 1.5f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); render_statues(g_time * 0.6f);
    if (g_bodies) {
        for (int i = 0; i < 96; ++i) {
            sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
            ScePspFVector3 pos = { g_bodies[i].pos[0], g_bodies[i].pos[1], g_bodies[i].pos[2] };
            sceGumTranslate(&pos);
            draw_lit_box(0, 0, 0, 0.09f, 0.09f, 0.09f, 0xFF44AAFFu);
        }
    }
    render_particles(1000);
    gu_core_apply_bloom();
}
