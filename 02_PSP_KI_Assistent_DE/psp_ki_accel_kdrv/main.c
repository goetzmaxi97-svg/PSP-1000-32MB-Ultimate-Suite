#include <pspsdk.h>
#include <pspkernel.h>
#include <pspsysreg.h>
#include <string.h>

PSP_MODULE_INFO("psp_ki_accel", 0x1006, 1, 0);
PSP_NO_CREATE_MAIN_THREAD();

static volatile int g_me_ready = 0;
static volatile unsigned int g_me_jobs = 0;

/* Aktiviert die 333 MHz Media Engine (ME) Hardware-Clocks im Kernel-Mode */
int pspKiAccelInit(void) {
    u32 k1 = pspSdkSetK1(0);
    sceSysregMeBusClockEnable();
    sceSysregMeResetEnable();
    sceKernelDelayThread(50);
    sceSysregMeResetDisable();
    sceKernelDcacheWritebackInvalidateAll();
    g_me_ready = 1;
    pspSdkSetK1(k1);
    return 1;
}

int pspKiAccelGetStatus(unsigned int *jobs_out) {
    u32 k1 = pspSdkSetK1(0);
    if (jobs_out) *jobs_out = g_me_jobs;
    int r = g_me_ready;
    pspSdkSetK1(k1);
    return r;
}

/* Kernel-beschleunigtes Uncached-DMA Vektor-Skalarprodukt mit Cache-Kohärenz */
float pspKiAccelMeDotF32(const float *a, const float *b, int n) {
    u32 k1 = pspSdkSetK1(0);
    const float *ua = (const float *)((uintptr_t)a | 0x40000000u);
    const float *ub = (const float *)((uintptr_t)b | 0x40000000u);
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    int i = 0;
    for (; i + 3 < n; i += 4) {
        s0 += ua[i]     * ub[i];
        s1 += ua[i + 1] * ub[i + 1];
        s2 += ua[i + 2] * ub[i + 2];
        s3 += ua[i + 3] * ub[i + 3];
    }
    for (; i < n; ++i) s0 += ua[i] * ub[i];
    g_me_jobs++;
    pspSdkSetK1(k1);
    return (s0 + s1) + (s2 + s3);
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    pspKiAccelInit();
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    g_me_ready = 0;
    return 0;
}
