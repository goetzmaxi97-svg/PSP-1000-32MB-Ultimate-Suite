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

#define TS_MAX_PARTICLES 200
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
    TsLitVtx *v = (TsLitVtx *)sceGuGetMemory(26 * sizeof(TsLitVtx));
    if (v) {
        for (int i = 0; i != 13; ++i) {
            float a = (float)i * (6.2831853f / 12.0f);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (TsLitVtx){ 0, 0, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (TsLitVtx){ 0, 1, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 26, 0, v);
    }
    sceGumPopMatrix();
}

static void ts_draw_museum(float t, int mode) {
    sceGuClearColor(0xFF14110Eu);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGuEnable(GU_FOG); sceGuFog(6.0f, 22.0f, 0xFF14110Eu);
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
        ts_draw_poly( 3.8f, 0.3f, pz, 0,0,0, 0.26f, 0.26f, 0.26f, 0.26f, 2.0f, 0xFF383028u, 0xFF776655u);
    }

    /* Echtzeit-Boden-Spiegelungen unter dem polierten Museumsboden (y = -1.55f) */
    sceGuDisable(GU_DEPTH_TEST);
    if (mode == 0) {
        ts_draw_poly(0.0f, -2.95f - sinf(t * 2.0f) * 0.10f, -5.0f, 1.57f, t * 0.65f, 0, 0.24f, 0.14f, 0.04f, 0.03f, 1.15f, 0xFF332A22u, 0xFF665848u);
    } else if (mode == 1) {
        ts_draw_poly(-1.35f, -2.65f, -5.2f, 0, sinf(t * 0.8f) * 0.5f, 0, 0.22f, 0.16f, 0.36f, 0.24f, 0.38f, 0xFF282030u, 0xFF554866u);
    }
    sceGuEnable(GU_DEPTH_TEST);
    if (mode == 0) {
        /* SEKTOR 1 (Demo & GT1): Raumkreuzer + Beobachtungsdrohnen */
        ts_draw_poly(0.0f, -1.35f, -5.0f, 0, t * 0.5f, 0, 1.35f, 1.35f, 1.05f, 1.05f, 0.20f, 0xFF3A322Au, 0xFFFFEE88u);
        sceGumPushMatrix();
        ScePspFVector3 sc = { 0.0f, 0.22f + sinf(t * 2.0f) * 0.14f, -5.0f };
        sceGumTranslate(&sc); sceGumRotateY(t * 0.65f);
        ts_draw_poly(0.0f, 0.0f, 0.0f, 1.57f, 0, 0, 0.28f, 0.18f, 0.05f, 0.04f, 1.35f, 0xFF998877u, 0xFFFFFFFFu);
        ts_draw_poly(0.0f, 0.0f, -0.20f, 0, 0, 1.57f, 0.07f, 0.36f, 0.02f, 0.10f, 1.65f, 0xFF66584Cu, 0xFFFFEE99u);
        sceGumPopMatrix();
        for (int d = 0; d != 3; ++d) {
            float da = t * 1.1f + (float)d * 2.094f;
            ts_draw_poly(cosf(da) * 2.1f, 0.65f, -5.0f + sinf(da) * 1.6f, 0, -da, 0, 0.14f, 0.14f, 0.06f, 0.06f, 0.08f, 0xFFFFDD66u, 0xFFFFFFFFu);
        }
    } else if (mode == 1) {
        /* SEKTOR 2 (GT2): Kampf-Mech & Doppelhelix-Energiesaeule */
        ts_draw_poly(-1.35f, -0.35f, -5.2f, 0, sinf(t * 0.8f) * 0.5f, 0, 0.24f, 0.18f, 0.42f, 0.28f, 0.48f, 0xFF776688u, 0xFFFFFFFFu);
        ts_draw_poly(-1.35f,  0.30f, -5.2f, 0, sinf(t * 0.8f) * 0.5f, 0, 0.18f, 0.18f, 0.12f, 0.12f, 0.20f, 0xFFFFEE66u, 0xFFFFFFFFu);
        for (int h = 0; h != 8; ++h) {
            float hy = -1.05f + (float)h * 0.26f, ha = t * 2.4f + (float)h * 0.78f;
            ts_draw_poly(1.45f + cosf(ha) * 0.36f, hy, -5.2f + sinf(ha) * 0.36f, 0,0,0, 0.08f, 0.08f, 0.08f, 0.08f, 0.09f, 0xFFFFEE66u, 0xFFFFFFFFu);
            ts_draw_poly(1.45f - cosf(ha) * 0.36f, hy, -5.2f - sinf(ha) * 0.36f, 0,0,0, 0.08f, 0.08f, 0.08f, 0.08f, 0.09f, 0xFFBB77FFu, 0xFFFFFFFFu);
        }
    } else {
        /* SEKTOR 3 (CPU Test): 4D-Zeittunnel + magnetische Kristall-Welle */
        float pulse_r = 1.45f + sinf(t * 2.6f) * 0.75f;
        for (int c = 0; c != 16; ++c) {
            float ang = t * 1.2f + (float)c * (6.2831853f / 16.0f);
            ts_draw_poly(cosf(ang) * pulse_r, 0.25f + sinf(ang) * (pulse_r * 0.72f), -5.2f + (float)(c & 3) * 0.45f, t, t, 0, 0.15f, 0.15f, 0.01f, 0.01f, 0.24f, 0xFFFFDD66u, 0xFFFFFFFFu);
        }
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
