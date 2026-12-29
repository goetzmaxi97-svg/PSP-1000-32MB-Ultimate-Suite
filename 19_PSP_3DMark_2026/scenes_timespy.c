#include "scenes_timespy.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

typedef struct { float u, v; unsigned int color; float nx, ny, nz; float x, y, z; } TsLitVtx;
typedef struct { short u, v; unsigned short color; short x, y, z; } TsSprite2D;
typedef struct { float x, y, z; unsigned short color; } TsPart;

#define TS_MAX_PARTICLES 220
static TsPart g_ts_part[TS_MAX_PARTICLES];
static float g_ts_time = 0.0f, g_ts_cam_ox = 0.0f, g_ts_cam_oy = 0.0f;
void ts_set_cam_offset(float ox, float oy) { g_ts_cam_ox = ox; g_ts_cam_oy = oy; }

static void ts_draw_poly(float tx, float ty, float tz, float rx, float ry, float rz,
                         float rxb, float rzb, float rxt, float rzt, float h,
                         unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    TsLitVtx *v = (TsLitVtx *)sceGuGetMemory(50 * sizeof(TsLitVtx));
    if (v) {
        for (int i = 0; i != 25; ++i) {
            float a = (float)i * (6.2831853f / 24.0f);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (TsLitVtx){ 0, 0, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (TsLitVtx){ 0, 1, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 50, 0, v);
    }
    sceGumPopMatrix();
}

static void ts_draw_sphere(float cx, float cy, float cz, float r, unsigned int c1, unsigned int c2) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { cx, cy, cz };
    sceGumTranslate(&tr);
    const int stacks = 8, slices = 18;
    for (int st = 0; st != stacks; ++st) {
        float p0 = -1.570796f + 3.141592f * ((float)st / (float)stacks);
        float p1 = -1.570796f + 3.141592f * ((float)(st + 1) / (float)stacks);
        float y0 = sinf(p0), r0 = cosf(p0), y1 = sinf(p1), r1 = cosf(p1);
        TsLitVtx *v = (TsLitVtx *)sceGuGetMemory((slices + 1) * 2 * sizeof(TsLitVtx));
        if (v) {
            for (int sl = 0; sl <= slices; ++sl) {
                float th = (float)sl * (6.2831853f / (float)slices);
                float ct = cosf(th), st_h = sinf(th);
                v[sl * 2 + 0] = (TsLitVtx){ 0, 0, c2, ct * r1, y1, st_h * r1, ct * r1 * r, y1 * r, st_h * r1 * r };
                v[sl * 2 + 1] = (TsLitVtx){ 0, 1, c1, ct * r0, y0, st_h * r0, ct * r0 * r, y0 * r, st_h * r0 * r };
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, (slices + 1) * 2, 0, v);
        }
    }
    sceGumPopMatrix();
}

static void ts_draw_torus(float cx, float cy, float cz, float rx, float ry, float rz,
                          float R, float tube, unsigned int c1, unsigned int c2) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { cx, cy, cz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);
    const int segs = 32, sides = 10;
    for (int j = 0; j != sides; ++j) {
        float v0 = (float)j * (6.2831853f / (float)sides);
        float v1 = (float)(j + 1) * (6.2831853f / (float)sides);
        float cv0 = cosf(v0), sv0 = sinf(v0), cv1 = cosf(v1), sv1 = sinf(v1);
        TsLitVtx *v = (TsLitVtx *)sceGuGetMemory((segs + 1) * 2 * sizeof(TsLitVtx));
        if (v) {
            for (int i = 0; i <= segs; ++i) {
                float u = (float)i * (6.2831853f / (float)segs);
                float cu = cosf(u), su = sinf(u);
                float d0 = R + tube * cv0, d1 = R + tube * cv1;
                v[i * 2 + 0] = (TsLitVtx){ 0, 0, c2, cu * cv1, sv1, su * cv1, cu * d1, tube * sv1, su * d1 };
                v[i * 2 + 1] = (TsLitVtx){ 0, 1, c1, cu * cv0, sv0, su * cv0, cu * d0, tube * sv0, su * d0 };
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, (segs + 1) * 2, 0, v);
        }
    }
    sceGumPopMatrix();
}

static void ts_render_exhibits(float t, int mode, float y_scale, unsigned int mask) {
    assets_bind_armor_ice(); assets_enable_envmap();
    float fy = -1.55f;
    if (mode == 0) {
        /* SEKTOR 1 (Demo & GT1): Hologramm-Raumkreuzer + 3 Beobachtungsdrohnen */
        float cy = fy + (1.78f + sinf(t * 2.0f) * 0.14f) * y_scale;
        sceGumPushMatrix();
        ScePspFVector3 sc = { 0.0f, cy, -5.0f };
        sceGumTranslate(&sc); sceGumRotateY(t * 0.65f); sceGumRotateZ(sinf(t * 0.9f) * 0.14f);
        ts_draw_poly(0.0f, 0.0f, 0.0f, 1.57f, 0, 0, 0.30f, 0.18f * y_scale, 0.05f, 0.04f * y_scale, 1.40f, 0xFF998877u & mask, 0xFFFFFFFFu & mask);
        ts_draw_poly(0.0f, 0.0f, -0.22f, 0, 0, 1.57f, 0.07f * y_scale, 0.38f, 0.02f * y_scale, 0.10f, 1.70f, 0xFF66584Cu & mask, 0xFFFFEE99u & mask);
        ts_draw_poly(-0.44f, 0.0f, 0.78f, 1.57f, 0, 0, 0.10f, 0.10f * y_scale, 0.07f, 0.07f * y_scale, 0.34f, 0xFFFFEE66u & mask, 0xFFFFFFFFu & mask);
        ts_draw_poly( 0.44f, 0.0f, 0.78f, 1.57f, 0, 0, 0.10f, 0.10f * y_scale, 0.07f, 0.07f * y_scale, 0.34f, 0xFFFFEE66u & mask, 0xFFFFFFFFu & mask);
        sceGumPopMatrix();
        for (int d = 0; d != 3; ++d) {
            float da = t * 1.1f + (float)d * 2.094f;
            ts_draw_poly(cosf(da) * 2.15f, fy + 2.2f * y_scale, -5.0f + sinf(da) * 1.6f, 0, -da, 0, 0.14f, 0.14f, 0.06f, 0.06f, 0.08f * y_scale, 0xFFFFDD66u & mask, 0xFFFFFFFFu & mask);
        }
    } else if (mode == 1) {
        /* SEKTOR 2 (GT2): Artikulierter 3D-Kampf-Mech + Doppelhelix-Energiesaeule */
        float mbob = sinf(t * 1.8f) * 0.10f;
        float my = fy + (1.20f + mbob) * y_scale;
        ts_draw_poly(-1.35f, my, -5.2f, 0, sinf(t * 0.8f) * 0.5f, 0, 0.26f, 0.20f, 0.44f, 0.30f, 0.48f * y_scale, 0xFF776688u & mask, 0xFFFFFFFFu & mask);
        ts_draw_poly(-1.35f, my + 0.65f * y_scale, -5.2f, 0, sinf(t * 0.8f) * 0.5f, 0, 0.18f, 0.18f, 0.12f, 0.12f, 0.20f * y_scale, 0xFFFFEE66u & mask, 0xFFFFFFFFu & mask);
        ts_draw_poly(-1.60f, fy + 0.48f * y_scale, -5.2f, 0.18f, 0, 0.08f, 0.11f, 0.11f, 0.14f, 0.14f, 0.46f * y_scale, 0xFF554866u & mask, 0xFF9988AAu & mask);
        ts_draw_poly(-1.10f, fy + 0.48f * y_scale, -5.2f,-0.18f, 0,-0.08f, 0.11f, 0.11f, 0.14f, 0.14f, 0.46f * y_scale, 0xFF554866u & mask, 0xFF9988AAu & mask);
        ts_draw_poly(-1.92f, my + 0.10f * y_scale, -5.2f, 0.35f, 0, 0.25f, 0.10f, 0.10f, 0.15f, 0.15f, 0.42f * y_scale, 0xFF554866u & mask, 0xFFFFEE88u & mask);
        ts_draw_poly(-0.78f, my + 0.10f * y_scale, -5.2f,-0.35f, 0,-0.25f, 0.10f, 0.10f, 0.15f, 0.15f, 0.42f * y_scale, 0xFF554866u & mask, 0xFFFFEE88u & mask);

        for (int h = 0; h != 8; ++h) {
            float hy = fy + (0.50f + (float)h * 0.26f) * y_scale, ha = t * 2.4f + (float)h * 0.78f;
            ts_draw_sphere(1.45f + cosf(ha) * 0.36f, hy, -5.2f + sinf(ha) * 0.36f, 0.11f, 0xFFFFEE66u & mask, 0xFFFFFFFFu & mask);
            ts_draw_sphere(1.45f - cosf(ha) * 0.36f, hy, -5.2f - sinf(ha) * 0.36f, 0.11f, 0xFFBB77FFu & mask, 0xFFFFFFFFu & mask);
        }
    } else {
        /* SEKTOR 3 (CPU Test): 4D-Zeittunnel + magnetische Kristall-Welle */
        for (int r = 0; r != 5; ++r) {
            float rz = -4.2f - (float)r * 1.15f, rad = 1.65f - (float)r * 0.15f;
            ts_draw_torus(0.0f, fy + 1.80f * y_scale, rz, 1.57f, t * 0.4f, t * (1.1f + (float)r * 0.25f), rad, 0.055f, 0xFFFFEE66u & mask, 0xFFBB77FFu & mask);
        }
        float pulse_r = 1.45f + sinf(t * 2.6f) * 0.75f;
        for (int c = 0; c != 16; ++c) {
            float ang = t * 1.2f + (float)c * (6.2831853f / 16.0f);
            ts_draw_poly(cosf(ang) * pulse_r, fy + (1.80f + sinf(ang) * (pulse_r * 0.72f)) * y_scale, -5.2f + (float)(c & 3) * 0.45f, t, t, 0, 0.15f, 0.15f, 0.01f, 0.01f, 0.24f * y_scale, 0xFFFFDD66u & mask, 0xFFFFFFFFu & mask);
        }
    }
}

static void ts_draw_museum(float t, int mode) {
    sceGuClearColor(0xFF14110Eu);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(7.0f, 24.0f, 0xFF14110Eu);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(60.0f, 16.0f / 9.0f, 0.50f, 120.00f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();

    float cx = sinf(t * 0.35f) * 2.2f + g_ts_cam_ox, cy = 0.65f + sinf(t * 0.25f) * 0.35f + g_ts_cam_oy;
    ScePspFVector3 eye = { cx, cy, 0.5f + cosf(t * 0.35f) * 1.4f }, ctr = { 0.0f, 0.05f, -5.2f }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);

    sceGuEnable(GU_LIGHTING); sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu); sceGuSpecular(18.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuAmbient(0xFF908880u);
    ScePspFVector3 p0 = { 0.0f, 2.2f, -4.6f }, p1 = { sinf(t * 1.2f) * 2.6f, 1.5f, -5.8f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, (mode == 1) ? 0xFFBB77FFu : 0xFFFFEE88u); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(0, 0.25f, 0.05f, 0.005f);
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFFFDD66u); sceGuLightColor(1, GU_SPECULAR, 0xFFFFFFFFu); sceGuLightAtt(1, 0.28f, 0.06f, 0.005f);

    assets_bind_scifi_tile();
    TsLitVtx *v = (TsLitVtx *)sceGuGetMemory(6 * sizeof(TsLitVtx));
    if (v) {
        v[0]=(TsLitVtx){0,0,0xFFAA9988u,0,1,0,-9.5f,-1.55f,-14.0f}; v[1]=(TsLitVtx){0,8,0xFF776655u,0,1,0,-9.5f,-1.55f,2.0f}; v[2]=(TsLitVtx){10,8,0xFFBBAA99u,0,1,0,9.5f,-1.55f,2.0f};
        v[3]=(TsLitVtx){0,0,0xFFAA9988u,0,1,0,-9.5f,-1.55f,-14.0f}; v[4]=(TsLitVtx){10,8,0xFFBBAA99u,0,1,0,9.5f,-1.55f,2.0f}; v[5]=(TsLitVtx){10,0,0xFFCCBBAAu,0,1,0,9.5f,-1.55f,-14.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
    }
    sceGuDisable(GU_TEXTURE_2D);

    for (int p = 0; p != 3; ++p) {
        float pz = -3.8f - (float)p * 3.0f;
        ts_draw_poly(-3.8f, 0.3f, pz, 0,0,0, 0.26f, 0.26f, 0.26f, 0.26f, 2.0f, 0xFF383028u, 0xFF776655u);
        ts_draw_poly(-3.52f, 0.3f, pz, 0,0,0, 0.035f, 0.035f, 0.035f, 0.035f, 1.8f, 0xFFFFEE66u, 0xFFFFFFFFu);
        ts_draw_poly( 3.8f, 0.3f, pz, 0,0,0, 0.26f, 0.26f, 0.26f, 0.26f, 2.0f, 0xFF383028u, 0xFF776655u);
        ts_draw_poly( 3.52f, 0.3f, pz, 0,0,0, 0.035f, 0.035f, 0.035f, 0.035f, 1.8f, 0xFFFFEE66u, 0xFFFFFFFFu);
    }

    /* Echtzeit-Boden-Spiegelung + Original-Exponate */
    sceGuDisable(GU_DEPTH_TEST); ts_render_exhibits(t, mode, -0.75f, 0xFF66584Cu);
    sceGuEnable(GU_DEPTH_TEST);  ts_render_exhibits(t, mode,  1.00f, 0xFFFFFFFFu);

    if (mode == 1) {
        float scan_y = -0.8f + (sinf(t * 2.2f) * 0.5f + 0.5f) * 2.0f;
        ts_draw_poly(0.0f, scan_y, -5.2f, 0, 0, 1.57f, 0.02f, 0.02f, 0.02f, 0.02f, 2.4f, 0xFFFFEE66u, 0xFFFFFFFFu);
    }

    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_FOG); sceGuDisable(GU_LIGHT0); sceGuDisable(GU_LIGHT1); sceGuSpecular(0.0f);
    sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void ts_scenes_init(void) { g_ts_time = 0.0f; }
void ts_scenes_free(void) {}
void ts_demo_update(float dt) { g_ts_time += dt; }
void ts_demo_render(void) { ts_draw_museum(g_ts_time, 0); }
void ts_gt1_update(float dt) { g_ts_time += dt; }
void ts_gt1_render(void) { ts_draw_museum(g_ts_time * 1.15f, 0); }
void ts_gt2_update(float dt) { g_ts_time += dt; }
void ts_gt2_render(void) { ts_draw_museum(g_ts_time * 1.25f, 1); gu_core_apply_bloom(); }
void ts_cpu_update(float dt) { g_ts_time += dt; }
void ts_cpu_render(void) { ts_draw_museum(g_ts_time * 1.35f, 2); }
void ts_inspect_cruiser(float t) { ts_render_exhibits(t, 0, 1.0f, 0xFFFFFFFFu); assets_disable_envmap(); }
void ts_inspect_mech(float t)    { ts_render_exhibits(t, 1, 1.0f, 0xFFFFFFFFu); assets_disable_envmap(); }
