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
    float x0 = cx - hx, x1 = cx + hx;
    float y0 = cy - hy, y1 = cy + hy;
    float z0 = cz - hz, z1 = cz + hz;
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

static void draw_warrior_statue(unsigned int armor_col, unsigned int glow_col, int is_knight) {
    draw_lit_box(0.0f, -1.48f, 0.0f, 0.85f, 0.16f, 0.85f, 0xFF666677u);
    draw_lit_box(0.0f, -1.24f, 0.0f, 0.65f, 0.12f, 0.65f, 0xFF888899u);
    draw_lit_box(-0.22f, -0.72f, 0.02f, 0.14f, 0.42f, 0.16f, armor_col);
    draw_lit_box( 0.22f, -0.72f, -0.02f, 0.14f, 0.42f, 0.16f, armor_col);
    draw_lit_box(0.0f, -0.22f, 0.0f, 0.34f, 0.12f, 0.22f, 0xFF444455u);
    draw_lit_box(0.0f,  0.18f, 0.0f, 0.42f, 0.32f, 0.26f, armor_col);
    draw_lit_box(0.0f,  0.22f, 0.24f, 0.12f, 0.12f, 0.06f, glow_col);
    draw_lit_box(-0.56f, 0.38f, 0.0f, 0.18f, 0.16f, 0.24f, armor_col);
    draw_lit_box( 0.56f, 0.38f, 0.0f, 0.18f, 0.16f, 0.24f, armor_col);
    draw_lit_box(-0.58f, 0.02f, 0.08f, 0.11f, 0.26f, 0.12f, armor_col);
    draw_lit_box( 0.58f, 0.06f, 0.14f, 0.11f, 0.26f, 0.12f, armor_col);
    draw_lit_box(0.0f, 0.72f, 0.0f, 0.20f, 0.22f, 0.22f, armor_col);
    draw_lit_box(0.0f, 0.74f, 0.20f, 0.14f, 0.05f, 0.04f, glow_col);
    if (is_knight) {
        draw_lit_box( 0.62f, 0.35f, 0.35f, 0.04f, 0.75f, 0.08f, glow_col);
        draw_lit_box(-0.68f, 0.05f, 0.22f, 0.06f, 0.45f, 0.28f, 0xFFCC9933u);
    } else {
        draw_lit_box( 0.62f, 0.25f, 0.32f, 0.04f, 0.72f, 0.04f, 0xFF554433u);
        draw_lit_box( 0.62f, 0.85f, 0.32f, 0.22f, 0.16f, 0.16f, glow_col);
    }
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
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFCC22u); sceGuLightColor(1, GU_SPECULAR, 0xFFFFEE99u);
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
    for (int s = 0; s  FS_MAX_PARTICLES) count = FS_MAX_PARTICLES;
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

void fs_demo_update(float dt) { g_time += dt; if (g_particles) vfpu_particles_update(g_particles, FS_MAX_PARTICLES, dt); }
void fs_demo_render(void) {
    setup_3d_camera(sinf(g_time * 0.45f) * 1.1f, 0.25f + sinf(g_time * 0.3f) * 0.2f, -0.4f, -4.4f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); render_statues(sinf(g_time * 0.6f) * 0.35f); render_particles(900);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt1_update(float dt) { g_time += dt; if (g_particles) vfpu_particles_update(g_particles, FS_MAX_PARTICLES, dt); }
void fs_gt1_render(void) {
    setup_3d_camera(sinf(g_time * 0.8f) * 0.7f, 0.15f, -0.5f, -4.4f);
    setup_4_hardware_lights(g_time * 1.4f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); render_statues(g_time * 0.5f); render_particles(FS_MAX_PARTICLES);
    sceGuDisable(GU_LIGHTING);
}

void fs_gt2_update(float dt) { g_time += dt; if (g_particles) vfpu_particles_update(g_particles, FS_MAX_PARTICLES, dt); }
void fs_gt2_render(void) {
    setup_3d_camera(cosf(g_time * 0.9f) * 0.9f, 0.35f, -0.6f, -4.4f);
    setup_4_hardware_lights(g_time * 1.8f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall(); render_statues(-g_time * 0.7f); render_particles(1200);
    gu_core_apply_bloom();
}

void fs_phys_update(float dt) { g_time += dt; if (g_bodies) vfpu_rigid_bodies_step(g_bodies, FS_MAX_BODIES, dt, 0.78f); }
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
    if (g_particles) vfpu_particles_update(g_particles, FS_MAX_PARTICLES, dt);
    if (g_bodies)    vfpu_rigid_bodies_step(g_bodies, 96, dt, 0.80f);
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
