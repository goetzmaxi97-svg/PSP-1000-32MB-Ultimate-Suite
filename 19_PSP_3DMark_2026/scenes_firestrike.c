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

#define FS_MAX_PARTICLES 2500
#define FS_MAX_BODIES    256
#define SPLINE_DIM       16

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

typedef struct {
    unsigned short color;
    float x, y, z;
} FsLineVtx;

static FsLitVtx *g_golem_patch = NULL;  /* 16x16 Bezier-Kontrollgitter Feuer-Golem */
static FsLitVtx *g_knight_patch = NULL; /* 16x16 Bezier-Kontrollgitter Eis-Ritter */
static VfpuParticle *g_particles = NULL;
static RigidBody *g_bodies = NULL;
static float g_time = 0.0f;
static unsigned int g_seed = 1337u;

static inline float fs_randf(void) {
    g_seed = g_seed * 1664525u + 1013904223u;
    return (float)((g_seed >> 8) & 0xFFFFu) * (1.0f / 65535.0f);
}

static void build_statue_patches(void) {
    for (int j = 0; j < SPLINE_DIM; ++j) {
        float v = (float)j / (float)(SPLINE_DIM - 1);
        float ang = v * 6.2831853f;
        float ca = cosf(ang), sa = sinf(ang);
        for (int i = 0; i < SPLINE_DIM; ++i) {
            float u = (float)i / (float)(SPLINE_DIM - 1);
            float h = (u - 0.5f) * 2.8f;

            /* Organische Muskel-/Ruestungs-Silhouetten */
            float r_golem  = 0.55f + 0.35f * sinf(u * 3.14159f) + 0.12f * sinf(u * 12.0f + ang * 3.0f);
            float r_knight = 0.48f + 0.32f * sinf(u * 3.14159f) + 0.10f * cosf(u * 10.0f - ang * 4.0f);

            int idx = j * SPLINE_DIM + i;
            g_golem_patch[idx] = (FsLitVtx){
                u * 2.0f, v * 2.0f, 0xFF0055FFu,
                ca, 0.25f * cosf(u * 3.14159f), sa,
                ca * r_golem, h, sa * r_golem
            };
            g_knight_patch[idx] = (FsLitVtx){
                u * 2.0f, v * 2.0f, 0xFFFFBF00u,
                ca, 0.25f * cosf(u * 3.14159f), sa,
                ca * r_knight, h, sa * r_knight
            };
        }
    }
    sceKernelDcacheWritebackRange(g_golem_patch, SPLINE_DIM * SPLINE_DIM * sizeof(FsLitVtx));
    sceKernelDcacheWritebackRange(g_knight_patch, SPLINE_DIM * SPLINE_DIM * sizeof(FsLitVtx));
}

void fs_scenes_init(void) {
    g_time = 0.0f;
    g_seed = 1337u;
    if (!g_golem_patch)  g_golem_patch  = (FsLitVtx *)memalign(16, SPLINE_DIM * SPLINE_DIM * sizeof(FsLitVtx));
    if (!g_knight_patch) g_knight_patch = (FsLitVtx *)memalign(16, SPLINE_DIM * SPLINE_DIM * sizeof(FsLitVtx));
    if (!g_particles)    g_particles    = (VfpuParticle *)memalign(16, FS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (!g_bodies)       g_bodies       = (RigidBody *)memalign(16, FS_MAX_BODIES * sizeof(RigidBody));

    build_statue_patches();

    for (int i = 0; i < FS_MAX_PARTICLES; ++i) {
        g_particles[i].x = (fs_randf() * 2.0f - 1.0f) * 2.6f;
        g_particles[i].y = -1.5f + fs_randf() * 3.0f;
        g_particles[i].z = -2.5f - fs_randf() * 4.5f;
        g_particles[i].life = fs_randf();
        g_particles[i].vx = (fs_randf() - 0.5f) * 0.6f;
        g_particles[i].vy = 0.7f + fs_randf() * 1.4f;
        g_particles[i].vz = (fs_randf() - 0.5f) * 0.6f;
        g_particles[i].decay = 0.45f + fs_randf() * 0.4f;
        g_particles[i].color = (i & 1) ? 0x02BFu : 0x1EEFu; /* Fire Orange / Gold */
        g_particles[i].size  = (unsigned short)(24 + (i % 32));
    }

    for (int i = 0; i < FS_MAX_BODIES; ++i) {
        g_bodies[i].pos[0] = ((i % 8) - 3.5f) * 0.55f;
        g_bodies[i].pos[1] = -0.8f + ((i / 8) % 8) * 0.38f;
        g_bodies[i].pos[2] = -3.2f - (i / 64) * 0.65f;
        g_bodies[i].pos[3] = 0.14f;
        g_bodies[i].vel[0] = (fs_randf() - 0.5f) * 2.4f;
        g_bodies[i].vel[1] = fs_randf() * 2.0f;
        g_bodies[i].vel[2] = (fs_randf() - 0.5f) * 2.4f;
        g_bodies[i].vel[3] = 1.0f;
        g_bodies[i].rot[0] = 0.0f; g_bodies[i].rot[1] = 0.0f; g_bodies[i].rot[2] = 0.0f; g_bodies[i].rot[3] = 1.0f;
        g_bodies[i].ang_vel[0] = 1.8f; g_bodies[i].ang_vel[1] = 2.4f; g_bodies[i].ang_vel[2] = 1.3f;
        g_bodies[i].color = (i & 1) ? COL565_FIRESTRK : COL565_TIMESPY;
        g_bodies[i].active = 1;
    }
}

void fs_scenes_free(void) {
    if (g_golem_patch)  { free(g_golem_patch);  g_golem_patch = NULL; }
    if (g_knight_patch) { free(g_knight_patch); g_knight_patch = NULL; }
    if (g_particles)    { free(g_particles);    g_particles = NULL; }
    if (g_bodies)       { free(g_bodies);       g_bodies = NULL; }
}

static void setup_4_hardware_lights(float t) {
    sceGuEnable(GU_LIGHTING);
    sceGuEnable(GU_LIGHT0);
    sceGuEnable(GU_LIGHT1);
    sceGuEnable(GU_LIGHT2);
    sceGuEnable(GU_LIGHT3);
    sceGuAmbient(0xFF18141Cu);

    /* LIGHT0: Pulsierendes Feuer-Punktlicht links */
    ScePspFVector3 p0 = { -1.6f + sinf(t * 3.0f) * 0.25f, 0.4f + cosf(t * 2.5f) * 0.2f, -4.2f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFF0055FFu);
    sceGuLightColor(0, GU_SPECULAR, 0xFF4499FFu);
    sceGuLightAtt(0, 0.6f, 0.15f, 0.04f);

    /* LIGHT1: Pulsierendes Eis-Punktlicht rechts */
    ScePspFVector3 p1 = {  1.6f - sinf(t * 2.7f) * 0.25f, 0.5f + sinf(t * 2.2f) * 0.2f, -4.2f };
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFBF00u);
    sceGuLightColor(1, GU_SPECULAR, 0xFFFFE588u);
    sceGuLightAtt(1, 0.6f, 0.15f, 0.04f);

    /* LIGHT2 & LIGHT3: Decken-Spotlights mit quadratischer Attenuation */
    ScePspFVector3 p2 = { -1.2f, 2.8f, -3.8f }, d2 = { 0.1f, -1.0f, -0.1f };
    sceGuLight(2, GU_SPOTLIGHT, GU_DIFFUSE, &p2);
    sceGuLightSpot(2, &d2, 6.0f, 0.65f);
    sceGuLightColor(2, GU_DIFFUSE, 0xFF3377FFu);
    sceGuLightAtt(2, 0.5f, 0.1f, 0.05f);

    ScePspFVector3 p3 = {  1.2f, 2.8f, -3.8f }, d3 = { -0.1f, -1.0f, -0.1f };
    sceGuLight(3, GU_SPOTLIGHT, GU_DIFFUSE, &p3);
    sceGuLightSpot(3, &d3, 6.0f, 0.65f);
    sceGuLightColor(3, GU_DIFFUSE, 0xFFFFAA33u);
    sceGuLightAtt(3, 0.5f, 0.1f, 0.05f);
}

static void draw_cave_hall(void) {
    assets_bind_magma();
    FsLitVtx *v = (FsLitVtx *)sceGuGetMemory(18 * sizeof(FsLitVtx));
    if (!v) return;
    /* Basalt-Hoehlenboden */
    v[0] = (FsLitVtx){ 0.0f, 0.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f, -5.5f, -1.65f, -12.0f };
    v[1] = (FsLitVtx){ 0.0f, 6.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f, -5.5f, -1.65f,   2.0f };
    v[2] = (FsLitVtx){ 4.0f, 6.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f,  5.5f, -1.65f,   2.0f };
    v[3] = (FsLitVtx){ 0.0f, 0.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f, -5.5f, -1.65f, -12.0f };
    v[4] = (FsLitVtx){ 4.0f, 6.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f,  5.5f, -1.65f,   2.0f };
    v[5] = (FsLitVtx){ 4.0f, 0.0f, 0xFFFFFFFFu, 0.0f, 1.0f, 0.0f,  5.5f, -1.65f, -12.0f };
    /* Linke & Rechte Basalt-Felswand */
    v[6]  = (FsLitVtx){ 0.0f, 0.0f, 0xFF8899AAu, 1.0f, 0.0f, 0.0f, -4.8f,  2.6f, -12.0f };
    v[7]  = (FsLitVtx){ 0.0f, 4.0f, 0xFF8899AAu, 1.0f, 0.0f, 0.0f, -4.8f, -1.65f, -12.0f };
    v[8]  = (FsLitVtx){ 4.0f, 4.0f, 0xFF8899AAu, 1.0f, 0.0f, 0.0f, -4.8f, -1.65f,   2.0f };
    v[9]  = (FsLitVtx){ 0.0f, 0.0f, 0xFF8899AAu, 1.0f, 0.0f, 0.0f, -4.8f,  2.6f, -12.0f };
    v[10] = (FsLitVtx){ 4.0f, 4.0f, 0xFF8899AAu, 1.0f, 0.0f, 0.0f, -4.8f, -1.65f,   2.0f };
    v[11] = (FsLitVtx){ 4.0f, 0.0f, 0xFF8899AAu, 1.0f, 0.0f, 0.0f, -4.8f,  2.6f,   2.0f };

    v[12] = (FsLitVtx){ 0.0f, 0.0f, 0xFF8899AAu,-1.0f, 0.0f, 0.0f,  4.8f,  2.6f,   2.0f };
    v[13] = (FsLitVtx){ 0.0f, 4.0f, 0xFF8899AAu,-1.0f, 0.0f, 0.0f,  4.8f, -1.65f,   2.0f };
    v[14] = (FsLitVtx){ 4.0f, 4.0f, 0xFF8899AAu,-1.0f, 0.0f, 0.0f,  4.8f, -1.65f, -12.0f };
    v[15] = (FsLitVtx){ 0.0f, 0.0f, 0xFF8899AAu,-1.0f, 0.0f, 0.0f,  4.8f,  2.6f,   2.0f };
    v[16] = (FsLitVtx){ 4.0f, 4.0f, 0xFF8899AAu,-1.0f, 0.0f, 0.0f,  4.8f, -1.65f, -12.0f };
    v[17] = (FsLitVtx){ 4.0f, 0.0f, 0xFF8899AAu,-1.0f, 0.0f, 0.0f,  4.8f,  2.6f, -12.0f };

    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);
}

static void draw_bezier_statues(float t, float clash_dist) {
    sceGuPatchDivide(8, 8);
    sceGuPatchPrim(GU_TRIANGLES);

    sceGumPushMatrix();
    ScePspFVector3 gp = { -clash_dist, -0.2f + sinf(t * 2.0f) * 0.08f, -4.5f };
    sceGumTranslate(&gp);
    sceGumRotateY(0.45f + sinf(t * 0.8f) * 0.25f);
    sceGumDrawSpline(GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                     SPLINE_DIM, SPLINE_DIM, 3, 3, 0, g_golem_patch);
    sceGumPopMatrix();

    sceGumPushMatrix();
    ScePspFVector3 kp = { clash_dist, -0.2f + cosf(t * 2.0f) * 0.08f, -4.5f };
    sceGumTranslate(&kp);
    sceGumRotateY(-0.45f - sinf(t * 0.8f) * 0.25f);
    sceGumDrawSpline(GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                     SPLINE_DIM, SPLINE_DIM, 3, 3, 0, g_knight_patch);
    sceGumPopMatrix();
}

static void render_shadow_pass(float t) {
    sceGuDrawBufferList(GU_PSM_5650, (void *)SHADOW_BUF, 128);
    sceGuViewport(2048, 2048, 128, 128);
    sceGuScissor(0, 0, 128, 128);
    sceGuClearColor(0xFFFFFFFFu);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_TEXTURE_2D);

    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(50.0f, 1.0f, 1.0f, 30.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 lp = { 0.0f, -3.5f, -4.5f };
    sceGumTranslate(&lp); sceGumRotateX(1.35f);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_bezier_statues(t, 1.15f);

    sceGuDrawBufferList(GU_PSM_5650, g_current_fb_offset, FB_WIDTH);
    sceGuViewport(2048, 2048, SCR_WIDTH, SCR_HEIGHT);
    sceGuScissor(0, 0, SCR_WIDTH, SCR_HEIGHT);
    sceGuEnable(GU_TEXTURE_2D);
}

static void render_vfpu_sprites(int count, int additive) {
    if (count > FS_MAX_PARTICLES) count = FS_MAX_PARTICLES;
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);
    sceGuDepthMask(GU_TRUE);
    sceGuEnable(GU_BLEND);
    if (additive) sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0xFFFFFFFFu, 0xFFFFFFFFu);
    else          sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    FsSprite2D *sp = (FsSprite2D *)sceGuGetMemory(count * 2 * sizeof(FsSprite2D));
    if (sp) {
        FsSprite2D *unc = (FsSprite2D *)((unsigned int)sp | 0x40000000u);
        for (int i = 0; i < count; ++i) {
            VfpuParticle *p = &g_particles[i];
            float inv_z = 220.0f / (-p->z + 1.5f);
            int sx = 240 + (int)(p->x * inv_z);
            int sy = 136 - (int)(p->y * inv_z);
            int sz = (int)((float)p->size * (inv_z * 0.015f));
            if (sz < 2) sz = 2;
            if (sz > 48) sz = 48;
            unc[i * 2 + 0] = (FsSprite2D){ 0, 0, p->color, (short)(sx - sz), (short)(sy - sz), 0 };
            unc[i * 2 + 1] = (FsSprite2D){ 0, 0, p->color, (short)(sx + sz), (short)(sy + sz), 0 };
        }
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, count * 2, 0, sp);
    }
    sceGuDepthMask(GU_FALSE);
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_CULL_FACE);
    sceGuEnable(GU_TEXTURE_2D);
}

static void render_volumetric_rays(float t) {
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0xFFFFFFFFu, 0xFFFFFFFFu);

    FsLineVtx *rays = (FsLineVtx *)sceGuGetMemory(12 * 3 * sizeof(FsLineVtx));
    if (rays) {
        for (int r = 0; r < 12; ++r) {
            float rx = -2.2f + (float)r * 0.4f + sinf(t + (float)r) * 0.15f;
            unsigned short c_top = (r & 1) ? 0x02BFu : 0xFD40u;
            rays[r * 3 + 0] = (FsLineVtx){ c_top,   rx,         2.4f, -4.4f };
            rays[r * 3 + 1] = (FsLineVtx){ 0x0000u, rx - 0.35f, -1.6f, -4.1f };
            rays[r * 3 + 2] = (FsLineVtx){ 0x0000u, rx + 0.35f, -1.6f, -4.7f };
        }
        sceGuDrawArray(GU_TRIANGLES, GU_COLOR_5650 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 36, 0, rays);
    }
    sceGuDisable(GU_BLEND);
    sceGuEnable(GU_CULL_FACE);
    sceGuEnable(GU_TEXTURE_2D);
}

static void render_rigid_boxes(int count) {
    if (count > FS_MAX_BODIES) count = FS_MAX_BODIES;
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_TEXTURE_2D);
    FsLineVtx *lines = (FsLineVtx *)sceGuGetMemory(count * 6 * sizeof(FsLineVtx));
    if (lines) {
        int n = 0;
        for (int i = 0; i < count; ++i) {
            RigidBody *b = &g_bodies[i];
            float r = b->pos[3];
            lines[n++] = (FsLineVtx){ b->color, b->pos[0] - r, b->pos[1], b->pos[2] };
            lines[n++] = (FsLineVtx){ b->color, b->pos[0] + r, b->pos[1], b->pos[2] };
            lines[n++] = (FsLineVtx){ b->color, b->pos[0], b->pos[1] - r, b->pos[2] };
            lines[n++] = (FsLineVtx){ b->color, b->pos[0], b->pos[1] + r, b->pos[2] };
            lines[n++] = (FsLineVtx){ b->color, b->pos[0], b->pos[1], b->pos[2] - r };
            lines[n++] = (FsLineVtx){ b->color, b->pos[0], b->pos[1], b->pos[2] + r };
        }
        sceGuDrawArray(GU_LINES, GU_COLOR_5650 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n, 0, lines);
    }
    sceGuEnable(GU_TEXTURE_2D);
}

void fs_demo_update(float dt) { g_time += dt; vfpu_update_particles(g_particles, 600, dt, -0.25f, &g_seed); }
void fs_demo_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF140A06u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(58.0f, 480.0f / 272.0f, 0.4f, 40.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 cam = { sinf(g_time * 0.45f) * 1.1f, -0.15f, -0.8f + g_time * 0.22f };
    sceGumTranslate(&cam); sceGumRotateY(sinf(g_time * 0.4f) * 0.22f);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall();
    float clash = 1.45f - sinf(g_time * 0.6f) * 0.45f;
    draw_bezier_statues(g_time, clash);
    render_volumetric_rays(g_time);
    render_vfpu_sprites(600, 1);
}

void fs_gt1_update(float dt) { g_time += dt; }
void fs_gt1_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    render_shadow_pass(g_time);
    sceGuClearColor(0xFF120906u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(60.0f, 480.0f / 272.0f, 0.4f, 40.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 cam = { sinf(g_time * 0.55f) * 0.9f, -0.1f, sinf(g_time * 0.4f) * 0.8f };
    sceGumTranslate(&cam);
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall();
    draw_bezier_statues(g_time, 1.15f);
}

void fs_gt2_update(float dt) { g_time += dt; vfpu_update_particles(g_particles, FS_MAX_PARTICLES, dt, -0.35f, &g_seed); }
void fs_gt2_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF100705u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(60.0f, 480.0f / 272.0f, 0.4f, 40.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    sceGuDisable(GU_LIGHTING);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall();
    render_volumetric_rays(g_time);
    render_vfpu_sprites(1200, 0);
    render_vfpu_sprites(1300, 1);
    gu_core_apply_bloom();
}

void fs_phys_update(float dt) { g_time += dt; vfpu_step_rigid_bodies(g_bodies, FS_MAX_BODIES, dt, 2.3f, -1.5f, 1.8f); }
void fs_phys_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF191614u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(60.0f, 480.0f / 272.0f, 0.4f, 40.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    render_rigid_boxes(FS_MAX_BODIES);
}

void fs_comb_update(float dt) {
    g_time += dt;
    vfpu_step_rigid_bodies(g_bodies, 128, dt, 2.3f, -1.5f, 1.8f);
    vfpu_update_particles(g_particles, 800, dt, -0.35f, &g_seed);
}
void fs_comb_render(void) {
    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuClearColor(0xFF120906u); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(60.0f, 480.0f / 272.0f, 0.4f, 40.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    setup_4_hardware_lights(g_time);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
    draw_cave_hall();
    draw_bezier_statues(g_time, 1.15f);
    render_rigid_boxes(128);
    render_vfpu_sprites(800, 1);
}
