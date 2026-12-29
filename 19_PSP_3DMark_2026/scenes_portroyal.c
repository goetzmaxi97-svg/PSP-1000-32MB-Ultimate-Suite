#include "scenes_portroyal.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

typedef struct {
    float u, v;
    unsigned int color;
    float nx, ny, nz;
    float x, y, z;
} PrLitVtx;

static float g_pr_time = 0.0f;

static void pr_draw_poly(float tx, float ty, float tz, float rx, float ry, float rz,
                         float rxb, float rzb, float rxt, float rzt, float h,
                         unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    PrLitVtx *v = (PrLitVtx *)sceGuGetMemory(26 * sizeof(PrLitVtx));
    if (v) {
        for (int i = 0; i != 13; ++i) {
            float a = (float)i * (6.2831853f / 12.0f);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (PrLitVtx){ 0, 0, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (PrLitVtx){ 0, 1, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
    }
    sceGumPopMatrix();
}

static void pr_draw_sphere(float cx, float cy, float cz, float r, unsigned int cbot, unsigned int cmid, unsigned int ctop) {
    pr_draw_poly(cx, cy - r * 0.45f, cz, 0,0,0, r * 0.45f, r * 0.45f, r, r, r * 0.50f, cbot, cmid);
    pr_draw_poly(cx, cy + r * 0.45f, cz, 0,0,0, r, r, r * 0.42f, r * 0.42f, r * 0.50f, cmid, ctop);
}

/* Rendert alle schwebenden Chrom-/Gold-Sphaeren & den Cyber-Gleiter (wird 2x aufgerufen: Original + Spiegelung!) */
static void pr_render_objects(float t, float y_scale, unsigned int tint_mask) {
    float fy = -1.45f;
    /* 1. Zentraler schwebender Cyber-Gleiter */
    float bob = sinf(t * 2.1f) * 0.14f;
    float cy = fy + (1.65f + bob) * y_scale;
    sceGumPushMatrix();
    ScePspFVector3 sc = { 0.0f, cy, -4.6f };
    sceGumTranslate(&sc); sceGumRotateY(t * 0.9f);
    pr_draw_poly(0.0f, 0.0f, 0.0f, 1.57f, 0, 0, 0.20f, 0.12f * y_scale, 0.04f, 0.03f, 0.85f, 0xFF6644AAu & tint_mask, 0xFFFFEE99u & tint_mask);
    pr_draw_poly(0.0f, 0.0f, 0.0f, 0, 0, 1.57f, 0.05f * y_scale, 0.22f, 0.02f, 0.06f, 0.95f, 0xFF8855CCu & tint_mask, 0xFFFFFFFFu & tint_mask);
    sceGumPopMatrix();

    /* 2. 6 kreisende Raytracing-Chrom- & Gold-Sphaeren */
    for (int s = 0; s != 6; ++s) {
        float ang = t * 0.75f + (float)s * (6.2831853f / 6.0f);
        float sx = cosf(ang) * 1.85f;
        float sz = -4.6f + sinf(ang) * 1.45f;
        float sy = fy + (1.25f + sinf(t * 2.4f + (float)s) * 0.25f) * y_scale;
        unsigned int c1 = (s & 1) ? (0xFF553388u & tint_mask) : (0xFF225588u & tint_mask);
        unsigned int c2 = (s & 1) ? (0xFFFFBBFFu & tint_mask) : (0xFF66DDFFu & tint_mask);
        unsigned int c3 = 0xFFFFFFFFu & tint_mask;
        pr_draw_sphere(sx, sy, sz, 0.22f, c1, c2, c3);
    }
}

static void pr_draw_cathedral(float t, int heavy_rays) {
    sceGuClearColor(0xFF140C1Eu);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 16.0f / 9.0f, 0.50f, 120.00f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { sinf(t * 0.45f) * 2.25f, 0.45f + sinf(t * 0.3f) * 0.35f, -0.5f + cosf(t * 0.45f) * 1.45f };
    ScePspFVector3 ctr = { 0.0f, -0.15f, -4.6f }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);

    sceGuEnable(GU_LIGHTING);
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu);
    sceGuSpecular(24.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1);
    sceGuAmbient(0xFF786888u);

    ScePspFVector3 p0 = { sinf(t * 1.5f) * 2.0f, 1.8f, -4.0f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFFFFAAFFu); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu);
    sceGuLightAtt(0, 0.42f, 0.10f, 0.02f);

    ScePspFVector3 p1 = { -1.8f, 1.4f, -5.0f };
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFF66DDFFu); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu);
    sceGuLightAtt(1, 0.42f, 0.10f, 0.02f);

    sceGuDisable(GU_TEXTURE_2D);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();

    /* 1. Kathedralen-Rueckwand & Texturierter Spiegel-Kachelboden */
    assets_bind_scifi_tile();
    PrLitVtx *v = (PrLitVtx *)sceGuGetMemory(12 * sizeof(PrLitVtx));
    if (v) {
        v[0]=(PrLitVtx){0,0,0xFF3E285Cu,0,0,1,-16.0f,5.5f,-12.0f}; v[1]=(PrLitVtx){0,4,0xFF5A3A88u,0,0,1,-16.0f,-1.45f,-12.0f}; v[2]=(PrLitVtx){10,4,0xFF6A4699u,0,0,1,16.0f,-1.45f,-12.0f};
        v[3]=(PrLitVtx){0,0,0xFF3E285Cu,0,0,1,-16.0f,5.5f,-12.0f}; v[4]=(PrLitVtx){10,4,0xFF6A4699u,0,0,1,16.0f,-1.45f,-12.0f}; v[5]=(PrLitVtx){10,0,0xFF483068u,0,0,1,16.0f,5.5f,-12.0f};
        v[6]=(PrLitVtx){0,0,0xFF483068u,0,1,0,-9.0f,-1.45f,-12.0f}; v[7]=(PrLitVtx){0,6,0xFF302048u,0,1,0,-9.0f,-1.45f,-0.8f}; v[8]=(PrLitVtx){8,6,0xFF553877u,0,1,0,9.0f,-1.45f,-0.8f};
        v[9]=(PrLitVtx){0,0,0xFF483068u,0,1,0,-9.0f,-1.45f,-12.0f}; v[10]=(PrLitVtx){8,6,0xFF553877u,0,1,0,9.0f,-1.45f,-0.8f}; v[11]=(PrLitVtx){8,0,0xFF664488u,0,1,0,9.0f,-1.45f,-12.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, v);
    }
    sceGuDisable(GU_TEXTURE_2D);

    for (int p = 0; p != 3; ++p) {
        float pz = -3.8f - (float)p * 2.6f;
        pr_draw_poly(-3.5f, 0.5f, pz, 0,0,0, 0.25f, 0.25f, 0.22f, 0.22f, 2.1f, 0xFF241834u, 0xFF553877u);
        pr_draw_poly( 3.5f, 0.5f, pz, 0,0,0, 0.25f, 0.25f, 0.22f, 0.22f, 2.1f, 0xFF241834u, 0xFF553877u);
    }

    /* 2. Echtzeit-Planar-Spiegelung (ohne Tiefenkonflikt ueber dem Spiegelboden) */
    sceGuDisable(GU_DEPTH_TEST);
    pr_render_objects(t, -0.75f, 0xFF665588u);
    sceGuEnable(GU_DEPTH_TEST);
    pr_render_objects(t,  1.00f, 0xFFFFFFFFu);

    /* 3. Volumetrische Lichtstrahlen (God-Rays) durch die Kathedralenfenster */
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x333333u, 0x888888u);
    int rays = heavy_rays ? 3 : 2;
    PrLitVtx *rv = (PrLitVtx *)sceGuGetMemory(rays * 6 * sizeof(PrLitVtx));
    if (rv) {
        int ri = 0;
        for (int r = 0; r != rays; ++r) {
            float rx = -1.6f + (float)r * 1.6f;
            rv[ri++]=(PrLitVtx){0,0,0x44FFCCFFu,0,0,1,rx-0.3f,3.0f,-5.5f}; rv[ri++]=(PrLitVtx){0,0,0x00221133u,0,0,1,rx-1.1f,-1.45f,-3.8f}; rv[ri++]=(PrLitVtx){0,0,0x00221133u,0,0,1,rx+0.9f,-1.45f,-3.8f};
            rv[ri++]=(PrLitVtx){0,0,0x44FFCCFFu,0,0,1,rx-0.3f,3.0f,-5.5f}; rv[ri++]=(PrLitVtx){0,0,0x00221133u,0,0,1,rx+0.9f,-1.45f,-3.8f}; rv[ri++]=(PrLitVtx){0,0,0x44FFCCFFu,0,0,1,rx+0.3f,3.0f,-5.5f};
        }
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, ri, 0, rv);
    }
    sceGuDisable(GU_BLEND); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_LIGHT0); sceGuDisable(GU_LIGHT1); sceGuSpecular(0.0f); sceGuSpecular(0.0f); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void pr_scenes_init(void) { g_pr_time = 0.0f; }
void pr_scenes_free(void) {}
void pr_demo_update(float dt) { g_pr_time += dt; }
void pr_demo_render(void) { pr_draw_cathedral(g_pr_time, 0); }
void pr_gt1_update(float dt) { g_pr_time += dt; }
void pr_gt1_render(void) { pr_draw_cathedral(g_pr_time * 1.25f, 1); }
void pr_gt2_update(float dt) { g_pr_time += dt; }
void pr_gt2_render(void) { pr_draw_cathedral(g_pr_time * 1.5f, 1); gu_core_apply_bloom(); }
