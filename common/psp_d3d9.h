#ifndef PSP_D3D9_H
#define PSP_D3D9_H

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <string.h>

/* Direct3D 9 Kompatibilitaets-Konstanten fuer PSP-1001 Graphics Engine */
#define D3D_OK                      0
#define D3D_SDK_VERSION             32

typedef enum {
    D3DRS_ZENABLE          = 7,
    D3DRS_FILLMODE         = 8,
    D3DRS_SHADEMODE        = 9,
    D3DRS_ZWRITEENABLE     = 14,
    D3DRS_ALPHATESTENABLE  = 15,
    D3DRS_CULLMODE         = 22,
    D3DRS_ALPHABLENDENABLE = 27,
    D3DRS_DITHERENABLE     = 26,
    D3DRS_LIGHTING         = 137
} D3DRENDERSTATETYPE;

typedef enum {
    D3DTS_VIEW       = 2,
    D3DTS_PROJECTION = 3,
    D3DTS_WORLD      = 256
} D3DTRANSFORMSTATETYPE;

typedef enum {
    D3DPT_POINTLIST     = 1,
    D3DPT_LINELIST      = 2,
    D3DPT_LINESTRIP     = 3,
    D3DPT_TRIANGLELIST  = 4,
    D3DPT_TRIANGLESTRIP = 5,
    D3DPT_TRIANGLEFAN   = 6
} D3DPRIMITIVETYPE;

#define D3DFVF_XYZ     0x002
#define D3DFVF_NORMAL  0x010
#define D3DFVF_DIFFUSE 0x040
#define D3DFVF_TEX1    0x100

typedef struct {
    float x, y, z;
    unsigned int color; /* ABGR / D3DCOLOR */
} D3DVERTEX_XYZ_DIFFUSE;

/* Gemeinsamer IPC-Block mit psp_dx_bridge.prx (0x00013FD0) & psp_ge_turbo.prx (0x00013FF0) */
typedef struct {
    unsigned int dx_magic;       /* "DX09" */
    unsigned int dx_version;     /* 0x0900 */
    unsigned int dx_draw_calls;
    unsigned int dx_state_flags; /* Bit0=ZEnable, Bit1=AlphaBlend, Bit2=Bilinear, Bit3=Dither */
} PspDxBridgeIpc;

#define PSP_DX_IPC ((volatile PspDxBridgeIpc *)0x00013FD0u)

typedef struct {
    unsigned int __attribute__((aligned(16))) dlist[65536];
    void *fbp0;
    void *fbp1;
    void *zbp;
    unsigned int clear_color;
    unsigned int state_flags;
    unsigned int frame_draws;
    int initialized;
} IDirect3DDevice9;

static inline int IDirect3DDevice9_Create(IDirect3DDevice9 *dev) {
    if (!dev) return -1;
    memset(dev, 0, sizeof(*dev));
    dev->fbp0 = (void *)0;
    dev->fbp1 = (void *)(512 * 272 * 4);
    dev->zbp  = (void *)(512 * 272 * 8);
    dev->clear_color = 0xFF0B1324u;
    dev->state_flags = 0x0Fu;

    sceGuInit();
    sceGuStart(GU_DIRECT, dev->dlist);
    sceGuDrawBuffer(GU_PSM_8888, dev->fbp0, 512);
    sceGuDispBuffer(480, 272, dev->fbp1, 512);
    sceGuDepthBuffer(dev->zbp, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_DITHER);
    sceGuFinish();
    sceGuSync(0, 0);

    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
    dev->initialized = 1;
    return D3D_OK;
}

static inline void IDirect3DDevice9_SetRenderState(IDirect3DDevice9 *dev, D3DRENDERSTATETYPE state, unsigned int val) {
    if (!dev || !dev->initialized) return;
    if (state == D3DRS_ZENABLE) {
        if (val) { sceGuEnable(GU_DEPTH_TEST); dev->state_flags |= 1u; }
        else     { sceGuDisable(GU_DEPTH_TEST); dev->state_flags &= ~1u; }
    } else if (state == D3DRS_ALPHABLENDENABLE) {
        if (val) {
            sceGuEnable(GU_BLEND);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
            dev->state_flags |= 2u;
        } else {
            sceGuDisable(GU_BLEND);
            dev->state_flags &= ~2u;
        }
    } else if (state == D3DRS_DITHERENABLE) {
        if (val) { sceGuEnable(GU_DITHER); dev->state_flags |= 8u; }
        else     { sceGuDisable(GU_DITHER); dev->state_flags &= ~8u; }
    } else if (state == D3DRS_CULLMODE) {
        if (val == 1) sceGuDisable(GU_CULL_FACE);
        else { sceGuEnable(GU_CULL_FACE); sceGuFrontFace(val == 2 ? GU_CW : GU_CCW); }
    }
    if (PSP_DX_IPC->dx_magic == 0x39305844u) {
        PSP_DX_IPC->dx_state_flags = dev->state_flags;
    }
}

static inline void IDirect3DDevice9_SetTransform(IDirect3DDevice9 *dev, D3DTRANSFORMSTATETYPE type, const ScePspFMatrix4 *mat) {
    (void)dev;
    if (!mat) return;
    if (type == D3DTS_PROJECTION) sceGumSetMatrix(GU_PROJECTION, mat);
    else if (type == D3DTS_VIEW)  sceGumSetMatrix(GU_VIEW, mat);
    else if (type == D3DTS_WORLD) sceGumSetMatrix(GU_MODEL, mat);
}

static inline void IDirect3DDevice9_Clear(IDirect3DDevice9 *dev, unsigned int color) {
    if (!dev) return;
    dev->clear_color = color;
    sceGuClearColor(color);
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
}

static inline int IDirect3DDevice9_BeginScene(IDirect3DDevice9 *dev) {
    if (!dev || !dev->initialized) return -1;
    dev->frame_draws = 0;
    sceGuStart(GU_DIRECT, dev->dlist);
    return D3D_OK;
}

static inline void IDirect3DDevice9_DrawPrimitiveUP(IDirect3DDevice9 *dev, D3DPRIMITIVETYPE prim, unsigned int prim_count, const void *verts, unsigned int stride) {
    if (!dev || !verts || prim_count == 0) return;
    int gu_prim = GU_TRIANGLES;
    int vcount = (int)(prim_count * 3);
    if (prim == D3DPT_POINTLIST)          { gu_prim = GU_POINTS;         vcount = (int)prim_count; }
    else if (prim == D3DPT_LINELIST)      { gu_prim = GU_LINES;          vcount = (int)(prim_count * 2); }
    else if (prim == D3DPT_LINESTRIP)     { gu_prim = GU_LINE_STRIP;     vcount = (int)(prim_count + 1); }
    else if (prim == D3DPT_TRIANGLESTRIP) { gu_prim = GU_TRIANGLE_STRIP; vcount = (int)(prim_count + 2); }
    else if (prim == D3DPT_TRIANGLEFAN)   { gu_prim = GU_TRIANGLE_FAN;   vcount = (int)(prim_count + 2); }

    void *vmem = sceGuGetMemory((int)(vcount * stride));
    if (!vmem) return;
    memcpy(vmem, verts, (size_t)(vcount * stride));
    sceGumDrawArray(gu_prim, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, vcount, 0, vmem);
    dev->frame_draws++;
}

static inline int IDirect3DDevice9_EndScene(IDirect3DDevice9 *dev) {
    if (!dev || !dev->initialized) return -1;
    sceGuFinish();
    sceGuSync(0, 0);
    if (PSP_DX_IPC->dx_magic == 0x39305844u) {
        PSP_DX_IPC->dx_draw_calls = dev->frame_draws;
    }
    return D3D_OK;
}

static inline void IDirect3DDevice9_Present(IDirect3DDevice9 *dev) {
    if (!dev || !dev->initialized) return;
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

static inline void IDirect3DDevice9_Release(IDirect3DDevice9 *dev) {
    if (!dev || !dev->initialized) return;
    sceGuTerm();
    dev->initialized = 0;
}

#endif
