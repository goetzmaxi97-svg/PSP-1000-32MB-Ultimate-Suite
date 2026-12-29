#include <pspkernel.h>
#include <pspctrl.h>
#include "psp_d3d9.h"

PSP_MODULE_INFO("PSP_DX9_Bridge_Demo", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

static int exit_cb(int a1, int a2, void *c) { (void)a1; (void)a2; (void)c; sceKernelExitGame(); return 0; }
static int cb_th(SceSize a, void *p) { (void)a; (void)p; sceKernelRegisterExitCallback(sceKernelCreateCallback("ExitCB", exit_cb, NULL)); sceKernelSleepThreadCB(); return 0; }

int main(void) {
    int th = sceKernelCreateThread("cb", cb_th, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);

    IDirect3DDevice9 d3d;
    IDirect3DDevice9_Create(&d3d);
    IDirect3DDevice9_SetRenderState(&d3d, D3DRS_ZENABLE, 1);
    IDirect3DDevice9_SetRenderState(&d3d, D3DRS_DITHERENABLE, 1);

    /* 3D-Pyramide im D3DVERTEX_XYZ_DIFFUSE Format */
    static const D3DVERTEX_XYZ_DIFFUSE pyr[12] = {
        {  0.0f,  1.1f,  0.0f, 0xFF38BDF8u }, { -1.0f, -0.9f,  1.0f, 0xFF34D399u }, {  1.0f, -0.9f,  1.0f, 0xFFF8B48Au },
        {  0.0f,  1.1f,  0.0f, 0xFF38BDF8u }, {  1.0f, -0.9f,  1.0f, 0xFFF8B48Au }, {  1.0f, -0.9f, -1.0f, 0xFFC084FCu },
        {  0.0f,  1.1f,  0.0f, 0xFF38BDF8u }, {  1.0f, -0.9f, -1.0f, 0xFFC084FCu }, { -1.0f, -0.9f, -1.0f, 0xFFF43F5Eu },
        {  0.0f,  1.1f,  0.0f, 0xFF38BDF8u }, { -1.0f, -0.9f, -1.0f, 0xFFF43F5Eu }, { -1.0f, -0.9f,  1.0f, 0xFF34D399u }
    };

    float angle = 0.0f;
    SceCtrlData pad;

    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        if (pad.Buttons & PSP_CTRL_CIRCLE) break;

        IDirect3DDevice9_BeginScene(&d3d);
        IDirect3DDevice9_Clear(&d3d, 0xFF0B1324u);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(60.0f, 480.0f / 272.0f, 0.5f, 100.0f);

        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();
        ScePspFVector3 pos = { 0.0f, 0.0f, -3.2f };
        sceGumTranslate(&pos);
        sceGumRotateY(angle);
        sceGumRotateX(angle * 0.45f);

        IDirect3DDevice9_DrawPrimitiveUP(&d3d, D3DPT_TRIANGLELIST, 4, pyr, sizeof(D3DVERTEX_XYZ_DIFFUSE));
        IDirect3DDevice9_EndScene(&d3d);
        IDirect3DDevice9_Present(&d3d);

        angle += 0.035f;
    }

    IDirect3DDevice9_Release(&d3d);
    sceKernelExitGame();
    return 0;
}
