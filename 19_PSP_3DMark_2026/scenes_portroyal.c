#include "scenes_portroyal.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

typedef struct { float u, v; unsigned int color; float nx, ny, nz; float x, y, z; } PrLitVtx;
typedef struct { short u, v; unsigned short color; short x, y, z; } PrSprite2D;

static float g_pr_time = 0.0f, g_pr_cam_ox = 0.0f, g_pr_cam_oy = 0.0f;
void pr_set_cam_offset(float ox, float oy) { g_pr_cam_ox = ox; g_pr_cam_oy = oy; }

static void pr_draw_poly(float tx, float ty, float tz, float rx, float ry, float rz,
                         float rxb, float rzb, float rxt, float rzt, float h,
                         unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    PrLitVtx *v = (PrLitVtx *)sceGuGetMemory(50 * sizeof(PrLitVtx));
    if (v) {
        for (int i = 0; i != 25; ++i) {
            float a = (float)i * (6.2831853f / 24.0f);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (PrLitVtx){ 0, 0, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (PrLitVtx){ 0, 1, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 50, 0, v);
    }
    sceGumPopMatrix();
}

static void pr_draw_sphere(float cx, float cy, float cz, float r, unsigned int cbot, unsigned int cmid, unsigned int ctop) {
    pr_draw_poly(cx, cy - r * 0.45f, cz, 0,0,0, r * 0.45f, r * 0.45f, r, r, r * 0.50f, cbot, cmid);
    pr_draw_poly(cx, cy + r * 0.45f, cz, 0,0,0, r, r, r * 0.42f, r * 0.42f, r * 0.50f, cmid, ctop);
}

static void pr_render_relic(float t, float y_scale, unsigned int mask) {
    assets_bind_armor_ice(); assets_enable_envmap();
    float cy = -1.45f + (1.75f + sinf(t * 2.0f) * 0.14f) * y_scale;
    pr_draw_sphere(0.0f, cy, -4.8f, 0.36f, 0xFF443366u & mask, 0xFFFFCCFFu & mask, 0xFFFFFFFFu & mask);
    pr_draw_poly(0.0f, cy, -4.8f, 0.45f, t * 1.4f, 0.35f, 0.85f, 0.85f, 0.88f, 0.88f, 0.03f, 0xFFFFEE88u & mask, 0xFFFFFFFFu & mask);
    pr_draw_poly(0.0f, cy, -4.8f,-0.45f,-t * 1.8f,-0.35f, 1.15f, 1.15f, 1.18f, 1.18f, 0.03f, 0xFF66DDFFu & mask, 0xFFFFFFFFu & mask);
    for (int s = 0; s != 6; ++s) {
        float ang = t * 0.72f + (float)s * (6.2831853f / 6.0f);
        float sy = -1.45f + (1.35f + sinf(t * 2.2f + (float)s) * 0.26f) * y_scale;
        pr_draw_sphere(cosf(ang) * 2.05f, sy, -4.8f + sinf(ang) * 1.55f, 0.22f,
                       ((s & 1) ? 0xFF553388u : 0xFF225588u) & mask,
                       ((s & 1) ? 0xFFFFBBFFu : 0xFF66DDFFu) & mask, 0xFFFFFFFFu & mask);
    }
}

static void pr_draw_cathedral(float t, int heavy_rays) {
    sceGuClearColor(0xFF181024u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(6.0f, 22.0f, 0xFF181024u);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(60.0f, 16.0f / 9.0f, 0.50f, 120.00f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { sinf(t * 0.40f) * 2.35f + g_pr_cam_ox, 0.55f + g_pr_cam_oy, -0.3f + cosf(t * 0.40f) * 1.50f };
    ScePspFVector3 ctr = { 0.0f, -0.05f, -4.8f }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);

    sceGuEnable(GU_LIGHTING); sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu); sceGuSpecular(24.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuAmbient(0xFF887898u);
    ScePspFVector3 p0 = { sinf(t * 1.4f) * 2.2f, 2.0f, -4.2f }, p1 = { -2.0f, 1.6f, -5.2f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFFFFBBFFu); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(0, 0.28f, 0.06f, 0.005f);
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFF66EEFFu); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(1, 0.28f, 0.06f, 0.005f);

    assets_bind_scifi_tile();
    PrLitVtx *v = (PrLitVtx *)sceGuGetMemory(6 * sizeof(PrLitVtx));
    if (v) {
        v[0]=(PrLitVtx){0,0,0xFF553A7Au,0,1,0,-9.5f,-1.45f,-13.0f}; v[1]=(PrLitVtx){0,6,0xFF3A2855u,0,1,0,-9.5f,-1.45f,-0.5f}; v[2]=(PrLitVtx){8,6,0xFF664488u,0,1,0,9.5f,-1.45f,-0.5f};
        v[3]=(PrLitVtx){0,0,0xFF553A7Au,0,1,0,-9.5f,-1.45f,-13.0f}; v[4]=(PrLitVtx){8,6,0xFF664488u,0,1,0,9.5f,-1.45f,-0.5f}; v[5]=(PrLitVtx){8,0,0xFF775299u,0,1,0,9.5f,-1.45f,-13.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
    }
    sceGuDisable(GU_TEXTURE_2D);

    for (int p = 0; p != 3; ++p) {
        float pz = -3.8f - (float)p * 2.8f;
        pr_draw_poly(-3.6f, 0.5f, pz, 0,0,0, 0.26f, 0.26f, 0.22f, 0.22f, 2.1f, 0xFF34224Au, 0xFF6A4894u);
        pr_draw_poly( 3.6f, 0.5f, pz, 0,0,0, 0.26f, 0.26f, 0.22f, 0.22f, 2.1f, 0xFF34224Au, 0xFF6A4894u);
    }

    sceGuDisable(GU_DEPTH_TEST); pr_render_relic(t, -0.75f, 0xFF776699u);
    sceGuEnable(GU_DEPTH_TEST);  pr_render_relic(t,  1.00f, 0xFFFFFFFFu);

    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x3A3A3Au, 0x888888u);
    int rays = heavy_rays ? 3 : 2;
    PrLitVtx *rv = (PrLitVtx *)sceGuGetMemory(rays * 6 * sizeof(PrLitVtx));
    if (rv) {
        int ri = 0;
        for (int r = 0; r != rays; ++r) {
            float rx = -1.7f + (float)r * 1.7f;
            rv[ri++]=(PrLitVtx){0,0,0x44FFCCFFu,0,0,1,rx-0.3f,3.2f,-5.5f}; rv[ri++]=(PrLitVtx){0,0,0x00221133u,0,0,1,rx-1.1f,-1.45f,-3.8f}; rv[ri++]=(PrLitVtx){0,0,0x00221133u,0,0,1,rx+0.9f,-1.45f,-3.8f};
            rv[ri++]=(PrLitVtx){0,0,0x44FFCCFFu,0,0,1,rx-0.3f,3.2f,-5.5f}; rv[ri++]=(PrLitVtx){0,0,0x00221133u,0,0,1,rx+0.9f,-1.45f,-3.8f}; rv[ri++]=(PrLitVtx){0,0,0x44FFCCFFu,0,0,1,rx+0.3f,3.2f,-5.5f};
        }
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, ri, 0, rv);
    }
    sceGuDisable(GU_BLEND); sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHT0); sceGuDisable(GU_LIGHT1); sceGuSpecular(0.0f);
    sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void pr_scenes_init(void) { g_pr_time = 0.0f; }
void pr_scenes_free(void) {}
void pr_demo_update(float dt) { g_pr_time += dt; }
void pr_demo_render(void) { pr_draw_cathedral(g_pr_time, 0); }
void pr_gt1_update(float dt) { g_pr_time += dt; }
void pr_gt1_render(void) { pr_draw_cathedral(g_pr_time * 1.25f, 1); }
void pr_gt2_update(float dt) { g_pr_time += dt; }
void pr_gt2_render(void) { pr_draw_cathedral(g_pr_time * 1.5f, 1); gu_core_apply_bloom(); }
void pr_inspect_relic(float t) { pr_render_relic(t, 1.0f, 0xFFFFFFFFu); assets_disable_envmap(); }
