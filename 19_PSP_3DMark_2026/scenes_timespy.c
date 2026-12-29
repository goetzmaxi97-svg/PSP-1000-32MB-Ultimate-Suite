#include "scenes_timespy.h"
#include "gu_core.h"
#include "vfpu_math.h"
#include "assets_proc.h"
#include <pspkernel.h>
#include <pspgu.h>
#include <pspgum.h>
#include <malloc.h>
#include <math.h>

#define TS_MAX_PARTICLES 900

typedef struct {
    float u, v;
    unsigned int color;
    float nx, ny, nz;
    float x, y, z;
} TsLitVtx;

typedef struct {
    short u, v;
    unsigned short color;
    short x, y, z;
} TsSprite2D;

static VfpuParticle *g_ts_part = NULL;
static float g_ts_time = 0.0f;

static void ts_draw_poly(float tx, float ty, float tz, float rx, float ry, float rz,
                         float rxb, float rzb, float rxt, float rzt, float h,
                         unsigned int cbot, unsigned int ctop) {
    sceGumPushMatrix();
    ScePspFVector3 tr = { tx, ty, tz };
    sceGumTranslate(&tr);
    if (rz != 0.0f) sceGumRotateZ(rz);
    if (ry != 0.0f) sceGumRotateY(ry);
    if (rx != 0.0f) sceGumRotateX(rx);

    TsLitVtx *v = (TsLitVtx *)sceGuGetMemory(18 * sizeof(TsLitVtx));
    if (v) {
        for (int i = 0; i != 9; ++i) {
            float a = (float)i * (6.2831853f / 8.0f);
            float ca = cosf(a), sa = sinf(a);
            v[i * 2 + 0] = (TsLitVtx){ 0, 0, ctop, ca, 0.25f, sa, ca * rxt,  h, sa * rzt };
            v[i * 2 + 1] = (TsLitVtx){ 0, 1, cbot, ca, 0.25f, sa, ca * rxb, -h, sa * rzb };
        }
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, v);
    }
    sceGumPopMatrix();
}

void ts_scenes_init(void) {
    g_ts_time = 0.0f;
    if (!g_ts_part) g_ts_part = (VfpuParticle *)memalign(16, TS_MAX_PARTICLES * sizeof(VfpuParticle));
    if (g_ts_part) {
        for (int i = 0; i != TS_MAX_PARTICLES; ++i) {
            float a = (float)i * 0.19f;
            float r = 0.35f + (float)(i % 28) * 0.09f;
            g_ts_part[i].x = cosf(a) * r;
            g_ts_part[i].y = -1.4f + (float)(i % 32) * 0.11f;
            g_ts_part[i].z = -4.5f + sinf(a) * r;
            g_ts_part[i].vx = (float)((i % 5) - 2) * 0.08f;
            g_ts_part[i].vy = 0.35f + (float)(i % 7) * 0.06f;
            g_ts_part[i].vz = 0.0f;
            g_ts_part[i].color = (i & 1) ? 0xFFE0u : 0xFFFFu;
            g_ts_part[i].size = 2;
        }
    }
}

void ts_scenes_free(void) {
    if (g_ts_part) { free(g_ts_part); g_ts_part = NULL; }
}

static void ts_step(float dt) {
    g_ts_time += dt;
    if (!g_ts_part) return;
    for (int i = 0; i != TS_MAX_PARTICLES; ++i) {
        g_ts_part[i].y += g_ts_part[i].vy * dt;
        if ((int)(g_ts_part[i].y * 10.0f) == 22) g_ts_part[i].y = -1.4f;
    }
}

static void ts_setup_lights(float t) {
    sceGuEnable(GU_LIGHTING);
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuMaterial(GU_AMBIENT | GU_DIFFUSE | GU_SPECULAR, 0xFFFFFFFFu);
    sceGuSpecular(18.0f);
    sceGuEnable(GU_LIGHT0); sceGuEnable(GU_LIGHT1); sceGuEnable(GU_LIGHT2);
    sceGuAmbient(0xFF3A4458u);

    ScePspFVector3 p0 = { sinf(t * 1.4f) * 1.8f, 1.4f, -4.0f };
    sceGuLight(0, GU_POINTLIGHT, GU_DIFFUSE_AND_SPECULAR, &p0);
    sceGuLightColor(0, GU_DIFFUSE, 0xFFFFEE88u); sceGuLightColor(0, GU_SPECULAR, 0xFFFFFFFFu);
    sceGuLightAtt(0, 0.45f, 0.10f, 0.02f);

    ScePspFVector3 p1 = { -1.8f, 0.8f, -5.0f };
    sceGuLight(1, GU_POINTLIGHT, GU_DIFFUSE, &p1);
    sceGuLightColor(1, GU_DIFFUSE, 0xFFBB77FFu); sceGuLightAtt(1, 0.5f, 0.12f, 0.03f);

    ScePspFVector3 p2 = { 0.0f, 3.2f, -4.5f };
    sceGuLight(2, GU_POINTLIGHT, GU_DIFFUSE, &p2);
    sceGuLightColor(2, GU_DIFFUSE, 0xFFFFF4CCu); sceGuLightAtt(2, 0.4f, 0.08f, 0.02f);
}

/* Futuristische Time-Spy Museumshalle + rotierendes Raumschiff + Kristall-Monolithen + Lichtkegel */
static void ts_draw_museum(float t, int mode) {
    sceGuClearColor(0xFF1A1410u);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_CULL_FACE);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(56.0f, 480.0f / 272.0f, 0.5f, 35.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    ScePspFVector3 eye = { sinf(t * 0.42f) * 2.15f, 0.35f + sinf(t * 0.28f) * 0.35f, -0.55f + cosf(t * 0.42f) * 1.45f };
    ScePspFVector3 ctr = { 0.0f, 0.05f, -4.6f }, up = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);
    ts_setup_lights(t);

    sceGuDisable(GU_TEXTURE_2D);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();

    /* 1. Texturierter Marmor-/Sci-Fi-Kachelboden & Rueckwand */
    assets_bind_scifi_tile();
    TsLitVtx *v = (TsLitVtx *)sceGuGetMemory(12 * sizeof(TsLitVtx));
    if (v) {
        v[0]=(TsLitVtx){0,0,0xFF776655u,0,1,0,-8.5f,-1.55f,-12.0f}; v[1]=(TsLitVtx){0,6,0xFF554438u,0,1,0,-8.5f,-1.55f,-1.0f}; v[2]=(TsLitVtx){8,6,0xFF887766u,0,1,0,8.5f,-1.55f,-1.0f};
        v[3]=(TsLitVtx){0,0,0xFF776655u,0,1,0,-8.5f,-1.55f,-12.0f}; v[4]=(TsLitVtx){8,6,0xFF887766u,0,1,0,8.5f,-1.55f,-1.0f}; v[5]=(TsLitVtx){8,0,0xFF998877u,0,1,0,8.5f,-1.55f,-12.0f};
        v[6]=(TsLitVtx){0,0,0xFF2A2018u,0,0,1,-16.0f,5.0f,-12.0f}; v[7]=(TsLitVtx){0,0,0xFF443424u,0,0,1,-16.0f,-1.55f,-12.0f}; v[8]=(TsLitVtx){0,0,0xFF55402Cu,0,0,1,16.0f,-1.55f,-12.0f};
        v[9]=(TsLitVtx){0,0,0xFF2A2018u,0,0,1,-16.0f,5.0f,-12.0f}; v[10]=(TsLitVtx){0,0,0xFF55402Cu,0,0,1,16.0f,-1.55f,-12.0f}; v[11]=(TsLitVtx){0,0,0xFF33261Cu,0,0,1,16.0f,5.0f,-12.0f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 12, 0, v);
    }
    sceGuDisable(GU_TEXTURE_2D);

    /* 2. Museums-Saeulen links & rechts + echte Boden-Spiegelung (Mirror-Reflektion) */
    for (int p = 0; p != 3; ++p) {
        float pz = -3.8f - (float)p * 2.6f;
        ts_draw_poly(-3.4f, 0.3f, pz, 0,0,0, 0.24f, 0.24f, 0.24f, 0.24f, 2.0f, 0xFF302A24u, 0xFF665848u);
        ts_draw_poly(-3.14f, 0.3f, pz, 0,0,0, 0.03f, 0.03f, 0.03f, 0.03f, 1.8f, 0xFFFFEE66u, 0xFFFFFFFFu);
        ts_draw_poly(-3.14f,-2.3f, pz, 0,0,0, 0.03f, 0.03f, 0.03f, 0.03f, 0.7f, 0x00443311u, 0x55FFEE66u);
        ts_draw_poly( 3.4f, 0.3f, pz, 0,0,0, 0.24f, 0.24f, 0.24f, 0.24f, 2.0f, 0xFF302A24u, 0xFF665848u);
        ts_draw_poly( 3.14f, 0.3f, pz, 0,0,0, 0.03f, 0.03f, 0.03f, 0.03f, 1.8f, 0xFFFFEE66u, 0xFFFFFFFFu);
        ts_draw_poly( 3.14f,-2.3f, pz, 0,0,0, 0.03f, 0.03f, 0.03f, 0.03f, 0.7f, 0x00443311u, 0x55FFEE66u);
    }

    /* 3. Holoprojektor-Sockel + konzentrische Cyan-Holoringe + Raumschiff */
    ts_draw_poly(0.0f, -1.35f, -4.6f, 0, t * 0.5f, 0, 1.15f, 1.15f, 0.85f, 0.85f, 0.20f, 0xFF332C26u, 0xFFFFEE88u);
    ts_draw_poly(0.0f, -1.12f, -4.6f, 0,-t * 1.2f, 0, 1.35f, 1.35f, 1.38f, 1.38f, 0.03f, 0xFFFFEE66u, 0xFFFFFFFFu);
    ts_draw_poly(0.0f, -1.06f, -4.6f, 0, t * 1.8f, 0, 0.92f, 0.92f, 0.95f, 0.95f, 0.03f, 0xFFFFDD44u, 0xFFFFFFFFu);
    float bob = sinf(t * 2.2f) * 0.14f;
    sceGumPushMatrix();
    ScePspFVector3 sc = { 0.0f, 0.15f + bob, -4.6f };
    sceGumTranslate(&sc); sceGumRotateY(t * 0.85f); sceGumRotateZ(sinf(t * 1.1f) * 0.18f);
    ts_draw_poly(0.0f, 0.0f, 0.0f, 1.57f, 0, 0, 0.22f, 0.14f, 0.04f, 0.04f, 0.95f, 0xFF887766u, 0xFFFFFFFFu);
    ts_draw_poly(0.0f, 0.0f, -0.15f, 0, 0, 1.57f, 0.06f, 0.28f, 0.02f, 0.08f, 1.15f, 0xFF554A40u, 0xFFFFEE99u);
    ts_draw_poly(-0.32f, 0.0f, 0.55f, 1.57f, 0, 0, 0.08f, 0.08f, 0.06f, 0.06f, 0.25f, 0xFFFFEE66u, 0xFFFFFFFFu);
    ts_draw_poly( 0.32f, 0.0f, 0.55f, 1.57f, 0, 0, 0.08f, 0.08f, 0.06f, 0.06f, 0.25f, 0xFFFFEE66u, 0xFFFFFFFFu);
    sceGumPopMatrix();

    /* 3B. Linke & rechte Hologramm-Vitrinen (Kampf-Mech links, Doppelhelix-Energiekern rechts) */
    ts_draw_poly(-2.25f, -1.35f, -5.8f, 0, -t * 0.6f, 0, 0.58f, 0.58f, 0.45f, 0.45f, 0.18f, 0xFF2A2420u, 0xFFFFEE88u);
    ts_draw_poly(-2.25f, -0.45f, -5.8f, 0,  t * 0.7f, 0, 0.14f, 0.12f, 0.24f, 0.18f, 0.28f, 0xFFFFDD66u, 0xFFFFFFFFu);
    ts_draw_poly(-2.25f, -0.05f, -5.8f, 0,  t * 0.7f, 0, 0.11f, 0.11f, 0.08f, 0.08f, 0.14f, 0xFFFFFFFFu, 0xFFFFEE88u);
    ts_draw_poly(-2.55f, -0.42f, -5.8f, 0,  t * 0.7f, 0.3f, 0.06f, 0.06f, 0.08f, 0.08f, 0.22f, 0xFFFFEE88u, 0xFFFFFFFFu);
    ts_draw_poly(-1.95f, -0.42f, -5.8f, 0,  t * 0.7f,-0.3f, 0.06f, 0.06f, 0.08f, 0.08f, 0.22f, 0xFFFFEE88u, 0xFFFFFFFFu);

    ts_draw_poly( 2.25f, -1.35f, -5.8f, 0,  t * 0.6f, 0, 0.58f, 0.58f, 0.45f, 0.45f, 0.18f, 0xFF2A2420u, 0xFFBB77FFu);
    for (int h = 0; h != 5; ++h) {
        float hy = -0.95f + (float)h * 0.24f;
        float ha = t * 2.2f + (float)h * 0.9f;
        ts_draw_poly(2.25f + cosf(ha) * 0.22f, hy, -5.8f + sinf(ha) * 0.22f, 0,0,0, 0.06f, 0.06f, 0.06f, 0.06f, 0.07f, 0xFFFFEE66u, 0xFFFFFFFFu);
        ts_draw_poly(2.25f - cosf(ha) * 0.22f, hy, -5.8f - sinf(ha) * 0.22f, 0,0,0, 0.06f, 0.06f, 0.06f, 0.06f, 0.07f, 0xFFBB77FFu, 0xFFFFFFFFu);
    }

    /* 4. Schwebende Kristall-Monolithen + CPU-Zeittunnel-Portal (mode == 2) */
    int crystals = (mode == 2) ? 8 : 4;
    for (int c = 0; c != crystals; ++c) {
        float ang = t * 0.9f + (float)c * (6.2831853f / (float)crystals);
        float cx = cosf(ang) * 1.75f, cz = -4.6f + sinf(ang) * 1.35f;
        float cy = 0.25f + sinf(t * 2.5f + (float)c) * 0.28f;
        ts_draw_poly(cx, cy, cz, t + (float)c, t * 1.3f, 0, 0.16f, 0.16f, 0.01f, 0.01f, 0.28f, 0xFFFFDD66u, 0xFFFFFFFFu);
        ts_draw_poly(cx, cy - 0.28f, cz, t + (float)c, t * 1.3f, 3.14f, 0.16f, 0.16f, 0.01f, 0.01f, 0.28f, 0xFFFFDD66u, 0xFFAA8855u);
    }
    if (mode == 2) {
        for (int r = 0; r != 4; ++r) {
            float rz = -4.8f - (float)r * 0.85f;
            float rad = 1.35f - (float)r * 0.16f;
            ts_draw_poly(0.0f, 0.25f, rz, 1.57f, 0, t * (1.2f + (float)r * 0.3f), rad, rad, rad + 0.04f, rad + 0.04f, 0.04f, 0xFFFFEE66u, 0xFFBB77FFu);
        }
    }

    /* 5. Volumetrischer Cyan-Lichtkegel von oben + schwebende Daten-Partikel */
    sceGuDisable(GU_LIGHTING); sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND); sceGuBlendFunc(GU_ADD, GU_FIX, GU_FIX, 0x333333u, 0x888888u);
    TsLitVtx *beam = (TsLitVtx *)sceGuGetMemory(6 * sizeof(TsLitVtx));
    if (beam) {
        beam[0]=(TsLitVtx){0,0,0x55FFEE88u,0,0,1,-0.35f,2.8f,-4.6f}; beam[1]=(TsLitVtx){0,0,0x00443311u,0,0,1,-1.45f,-1.4f,-4.6f}; beam[2]=(TsLitVtx){0,0,0x00443311u,0,0,1,1.45f,-1.4f,-4.6f};
        beam[3]=(TsLitVtx){0,0,0x55FFEE88u,0,0,1,-0.35f,2.8f,-4.6f}; beam[4]=(TsLitVtx){0,0,0x00443311u,0,0,1,1.45f,-1.4f,-4.6f}; beam[5]=(TsLitVtx){0,0,0x55FFEE88u,0,0,1,0.35f,2.8f,-4.6f};
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, beam);
    }
    if (g_ts_part) {
        TsSprite2D *sp = (TsSprite2D *)sceGuGetMemory(TS_MAX_PARTICLES * 2 * sizeof(TsSprite2D));
        if (sp) {
            int n = 0;
            for (int i = 0; i != TS_MAX_PARTICLES; ++i) {
                float z = -g_ts_part[i].z;
                int sx = 240 + (int)((g_ts_part[i].x * 230.0f) / z);
                int sy = 136 - (int)((g_ts_part[i].y * 230.0f) / z);
                if ((sx & ~511) != 0 || (sy & ~255) != 0) continue;
                sp[n++] = (TsSprite2D){ 0, 0, g_ts_part[i].color, (short)sx, (short)sy, 0 };
                sp[n++] = (TsSprite2D){ 0, 0, g_ts_part[i].color, (short)(sx + 2), (short)(sy + 2), 0 };
            }
            if (n != 0) sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, n, 0, sp);
        }
    }
    sceGuDisable(GU_BLEND); sceGuDisable(GU_LIGHTING); sceGuDisable(GU_LIGHT0); sceGuDisable(GU_LIGHT1); sceGuEnable(GU_TEXTURE_2D); sceGuEnable(GU_DEPTH_TEST);
}

void ts_demo_update(float dt) { ts_step(dt); }
void ts_demo_render(void) { ts_draw_museum(g_ts_time, 0); }
void ts_gt1_update(float dt) { ts_step(dt); }
void ts_gt1_render(void) { ts_draw_museum(g_ts_time * 1.25f, 1); }
void ts_gt2_update(float dt) { ts_step(dt); }
void ts_gt2_render(void) { ts_draw_museum(g_ts_time * 1.5f, 1); gu_core_apply_bloom(); }
void ts_cpu_update(float dt) { ts_step(dt); }
void ts_cpu_render(void) { ts_draw_museum(g_ts_time * 1.35f, 2); }
