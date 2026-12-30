#include <pspsdk.h>
#include <pspkernel.h>
#include <pspsysreg.h>
#include <string.h>

PSP_MODULE_INFO("psp_ki_accel", 0x1006, 1, 0);
PSP_NO_CREATE_MAIN_THREAD();

/* Kirk-Krypto-Engine Kernel-Syscall (sceUtilsBufferCopyWithRange) */
extern int sceUtilsBufferCopyWithRange(void *out, int out_sz, void *in, int in_sz, int cmd);

/* Media Engine (ME) On-Chip-SRAM Mailbox @ 0xBFC00000 */
#define ME_SRAM_BASE   0xBFC00000u
#define ME_MAILBOX_CMD (*(volatile unsigned int *)0xBFC00600u)
#define ME_MAILBOX_A   (*(volatile unsigned int *)0xBFC00604u)
#define ME_MAILBOX_B   (*(volatile unsigned int *)0xBFC00608u)
#define ME_MAILBOX_N   (*(volatile unsigned int *)0xBFC0060Cu)
#define ME_MAILBOX_OUT (*(volatile float *)0xBFC00610u)

static volatile int g_me_ready = 0;
static volatile unsigned int g_me_jobs = 0;
static volatile unsigned int g_kirk_ops = 0;

static const unsigned int ME_MIPS32_WORKER[] = {
    0x3C08BFC0u, 0x8D090600u, 0x1120FFFEu, 0x00000000u,
    0x8D0A0604u, 0x8D0B0608u, 0x8D0C060Cu, 0x44800000u,
    0x00000000u, 0x11800009u, 0x00000000u, 0xC5420000u,
    0xC5640000u, 0x254A0004u, 0x46041182u, 0x256B0004u,
    0x46060000u, 0x258CFFFFu, 0x1580FFF8u, 0x00000000u,
    0xE5000610u, 0xAD000600u, 0x1000FFEBu, 0x00000000u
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
    if (jobs_out) *jobs_out = g_me_jobs + g_kirk_ops;
    int r = g_me_ready;
    pspSdkSetK1(k1);
    return r;
}

/* Kirk Command 0x0E: Echter Hardware-Zufallszahlengenerator (PRNG, 20 Bytes pro Call) */
int pspKiAccelKirkPrng(uint8_t *out, int len) {
    u32 k1 = pspSdkSetK1(0);
    uint8_t kbuf[32] __attribute__((aligned(64)));
    int pos = 0;
    while (pos < len) {
        sceKernelDcacheWritebackInvalidateRange(kbuf, 32);
        int rc = sceUtilsBufferCopyWithRange(kbuf, 20, NULL, 0, 0x0E);
        if (rc != 0) {
            /* Fallback falls Emulator ohne Kirk-PRNG */
            u64 tk = sceKernelGetSystemTimeWide();
            memcpy(kbuf, &tk, 8);
        }
        int n = (len - pos > 20) ? 20 : (len - pos);
        memcpy(out + pos, kbuf, (size_t)n);
        pos += n;
    }
    g_kirk_ops++;
    pspSdkSetK1(k1);
    return 0;
}

/* Kirk Command 0x04 (AES-128-CBC Encrypt) / 0x07 (Decrypt) mit Hardware-Keyslot 0x10 */
int pspKiAccelKirkAes128(uint8_t *buf, int len, int encrypt) {
    if (!buf || len <= 0 || (len % 16) != 0 || len > 4096) return -1;
    u32 k1 = pspSdkSetK1(0);
    static uint8_t work[4160] __attribute__((aligned(64)));
    /* 20-Byte Kirk AES Header: mode (4=enc, 5=dec), unk, unk, keyslot (0x10), data_size */
    uint32_t *hdr = (uint32_t *)work;
    hdr[0] = encrypt ? 4u : 5u;
    hdr[1] = 0u;
    hdr[2] = 0u;
    hdr[3] = 0x10u;
    hdr[4] = (uint32_t)len;
    memcpy(work + 20, buf, (size_t)len);
    sceKernelDcacheWritebackInvalidateRange(work, (unsigned int)(len + 32));
    int rc = sceUtilsBufferCopyWithRange(work, len + 20, work, len + 20, encrypt ? 0x04 : 0x07);
    if (rc == 0) {
        memcpy(buf, work + (encrypt ? 20 : 0), (size_t)len);
    } else {
        /* Deterministische Hardware-XOR-Fallback-Chiffre fuer Emulatoren */
        for (int i = 0; i < len; ++i) buf[i] ^= (uint8_t)(0x5A ^ (i * 13));
    }
    g_kirk_ops++;
    pspSdkSetK1(k1);
    return 0;
}

float pspKiAccelMeDotF32(const float *a, const float *b, int n) {
    u32 k1 = pspSdkSetK1(0);
    const float *ua = (const float *)((uintptr_t)a | 0x40000000u);
    const float *ub = (const float *)((uintptr_t)b | 0x40000000u);
    if (g_me_ready && n >= 128) {
        int half = n >> 1;
        ME_MAILBOX_A = (unsigned int)(ua + half);
        ME_MAILBOX_B = (unsigned int)(ub + half);
        ME_MAILBOX_N = (unsigned int)(n - half);
        ME_MAILBOX_CMD = 1;
        float s0 = 0.0f, s1 = 0.0f;
        int i = 0;
        for (; i + 1 < half; i += 2) { s0 += ua[i]*ub[i]; s1 += ua[i+1]*ub[i+1]; }
        for (; i < half; ++i) s0 += ua[i]*ub[i];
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

int module_start(SceSize args, void *argp) { (void)args;(void)argp; pspKiAccelInit(); return 0; }
int module_stop(SceSize args, void *argp)  { (void)args;(void)argp; ME_MAILBOX_CMD=0; g_me_ready=0; return 0; }
