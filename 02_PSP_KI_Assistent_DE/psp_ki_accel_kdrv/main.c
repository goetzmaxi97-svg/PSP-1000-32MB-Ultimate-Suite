#include <pspsdk.h>
#include <pspkernel.h>
#include <pspsysreg.h>
#include <string.h>

PSP_MODULE_INFO("psp_ki_accel", 0x1006, 1, 0);
PSP_NO_CREATE_MAIN_THREAD();

/* Media Engine (ME) On-Chip-SRAM Mailbox @ 0xBFC00000 (uncached Kernel-Space) */
#define ME_SRAM_BASE   0xBFC00000u
#define ME_MAILBOX_CMD (*(volatile unsigned int *)0xBFC00600u)
#define ME_MAILBOX_A   (*(volatile unsigned int *)0xBFC00604u)
#define ME_MAILBOX_B   (*(volatile unsigned int *)0xBFC00608u)
#define ME_MAILBOX_N   (*(volatile unsigned int *)0xBFC0060Cu)
#define ME_MAILBOX_OUT (*(volatile float *)0xBFC00610u)

static volatile int g_me_ready = 0;
static volatile unsigned int g_me_jobs = 0;

/* Kompakter MIPS32-Worker fuer die zweite 333 MHz Media-Engine-CPU:
 * Wartet in einer Spin-Loop auf ME_MAILBOX_CMD == 1, berechnet float-Dot-Product
 * aus (ME_MAILBOX_A, ME_MAILBOX_B, ME_MAILBOX_N), schreibt Ergebnis nach ME_MAILBOX_OUT
 * und setzt ME_MAILBOX_CMD = 0. */
static const unsigned int ME_MIPS32_WORKER[] = {
    0x3C08BFC0u, /* lui   $t0, 0xBFC0       */
    0x8D090600u, /* lw    $t1, 0x600($t0)   */
    0x1120FFFEu, /* beq   $t1, $zero, -4    */
    0x00000000u, /* nop                     */
    0x8D0A0604u, /* lw    $t2, 0x604($t0)   (ptr a) */
    0x8D0B0608u, /* lw    $t3, 0x608($t0)   (ptr b) */
    0x8D0C060Cu, /* lw    $t4, 0x60C($t0)   (count n) */
    0x44800000u, /* mtc1  $zero, $f0        (sum = 0.0f) */
    0x00000000u, /* nop                     */
    0x11800009u, /* beq   $t4, $zero, done  */
    0x00000000u, /* nop                     */
    0xC5420000u, /* lwc1  $f2, 0($t2)       */
    0xC5640000u, /* lwc1  $f4, 0($t3)       */
    0x254A0004u, /* addiu $t2, $t2, 4       */
    0x46041182u, /* mul.s $f6, $f2, $f4     */
    0x256B0004u, /* addiu $t3, $t3, 4       */
    0x46060000u, /* add.s $f0, $f0, $f6     */
    0x258CFFFFu, /* addiu $t4, $t4, -1      */
    0x1580FFF8u, /* bne   $t4, $zero, loop  */
    0x00000000u, /* nop                     */
    0xE5000610u, /* swc1  $f0, 0x610($t0)   */
    0xAD000600u, /* sw    $zero, 0x600($t0) */
    0x1000FFEBu, /* b     wait_loop         */
    0x00000000u  /* nop                     */
};

int pspKiAccelInit(void) {
    u32 k1 = pspSdkSetK1(0);
    sceSysregMeBusClockEnable();
    sceSysregMeResetEnable();
    sceKernelDelayThread(50);

    ME_MAILBOX_CMD = 0;
    ME_MAILBOX_OUT = 0.0f;
    memcpy((void *)ME_SRAM_BASE, ME_MIPS32_WORKER, sizeof(ME_MIPS32_WORKER));
    sceKernelDcacheWritebackInvalidateAll();

    sceSysregMeResetDisable();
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

/* Echte Dual-Core-Berechnung: Haupt-CPU (Haelfte 1) + Media Engine 333 MHz (Haelfte 2) */
float pspKiAccelMeDotF32(const float *a, const float *b, int n) {
    u32 k1 = pspSdkSetK1(0);
    const float *ua = (const float *)((uintptr_t)a | 0x40000000u);
    const float *ub = (const float *)((uintptr_t)b | 0x40000000u);

    if (g_me_ready && n >= 128) {
        int half = n >> 1;
        ME_MAILBOX_A = (unsigned int)(ua + half);
        ME_MAILBOX_B = (unsigned int)(ub + half);
        ME_MAILBOX_N = (unsigned int)(n - half);
        ME_MAILBOX_CMD = 1; /* Startet Media Engine parallel! */

        float s0 = 0.0f, s1 = 0.0f;
        int i = 0;
        for (; i + 1 < half; i += 2) {
            s0 += ua[i] * ub[i];
            s1 += ua[i + 1] * ub[i + 1];
        }
        for (; i < half; ++i) s0 += ua[i] * ub[i];

        int spin = 0;
        while (ME_MAILBOX_CMD != 0 && ++spin < 200000) { }
        float me_sum = (spin < 200000) ? ME_MAILBOX_OUT : 0.0f;
        g_me_jobs++;
        pspSdkSetK1(k1);
        return (s0 + s1) + me_sum;
    }

    float sum = 0.0f;
    for (int i = 0; i < n; ++i) sum += ua[i] * ub[i];
    g_me_jobs++;
    pspSdkSetK1(k1);
    return sum;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    pspKiAccelInit();
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    ME_MAILBOX_CMD = 0;
    g_me_ready = 0;
    return 0;
}
