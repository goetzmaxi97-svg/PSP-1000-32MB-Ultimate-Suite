#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspusb.h>
#include <psppower.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("PSP_MS_Turbo_2026", 0x1000, 3, 0);
PSP_MAIN_THREAD_ATTR(0);

#define SLOT_SIZE (16 * 1024)
#define NUM_SLOTS 2

typedef struct {
    SceUID fd;
    SceOff start;
    SceOff vpos;
    int valid;
    int writable;
    unsigned int age;
} CacheSlot;

static unsigned char __attribute__((aligned(64))) g_buf[NUM_SLOTS][SLOT_SIZE];
static CacheSlot g_slots[NUM_SLOTS];
static unsigned int g_tick = 1;
static volatile int g_lock = 0;

static SceUID (*orig_sceIoOpen)(const char *file, int flags, SceMode mode) = NULL;
static int (*orig_sceIoRead)(SceUID fd, void *data, SceSize size) = NULL;
static int (*orig_sceIoWrite)(SceUID fd, const void *data, SceSize size) = NULL;
static SceOff (*orig_sceIoLseek)(SceUID fd, SceOff offset, int whence) = NULL;
static int (*orig_sceIoClose)(SceUID fd) = NULL;

static int find_slot(SceUID fd) {
    for (int i = 0; i < NUM_SLOTS; ++i)
        if (g_slots[i].fd == fd) return i;
    return -1;
}

static int alloc_slot(SceUID fd, int writable) {
    int idx = find_slot(fd);
    if (idx < 0) idx = (g_slots[0].age <= g_slots[1].age) ? 0 : 1;
    g_slots[idx].fd = fd;
    g_slots[idx].start = 0;
    g_slots[idx].vpos = 0;
    g_slots[idx].valid = 0;
    g_slots[idx].writable = writable;
    g_slots[idx].age = ++g_tick;
    return idx;
}

static SceUID hooked_sceIoOpen(const char *file, int flags, SceMode mode) {
    SceUID fd = orig_sceIoOpen ? orig_sceIoOpen(file, flags, mode) : -1;
    if (fd >= 0 && file && strncmp(file, "ms0:", 4) == 0 && !g_lock) {
        g_lock = 1;
        alloc_slot(fd, (flags & (PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC | PSP_O_APPEND)) ? 1 : 0);
        g_lock = 0;
    }
    return fd;
}

static SceOff hooked_sceIoLseek(SceUID fd, SceOff offset, int whence) {
    if (!orig_sceIoLseek) return -1;
    if ((sceUsbGetState() & PSP_USB_ACTIVATED) || g_lock) return orig_sceIoLseek(fd, offset, whence);
    g_lock = 1;
    int idx = find_slot(fd);
    if (idx >= 0 && !g_slots[idx].writable && g_slots[idx].valid > 0 && whence == PSP_SEEK_SET) {
        CacheSlot *s = &g_slots[idx];
        if (offset >= s->start && offset <= (s->start + s->valid)) {
            s->vpos = offset;
            s->age = ++g_tick;
            g_lock = 0;
            return offset; /* Zero-Hardware-Seek innerhalb des 16KB-Puffers */
        }
    }
    SceOff res = orig_sceIoLseek(fd, offset, whence);
    if (idx >= 0 && res >= 0) g_slots[idx].vpos = res;
    g_lock = 0;
    return res;
}

static int hooked_sceIoRead(SceUID fd, void *data, SceSize size) {
    if (!orig_sceIoRead) return -1;
    if (!data || size == 0 || size >= (SLOT_SIZE / 2) || (sceUsbGetState() & PSP_USB_ACTIVATED) || g_lock) {
        g_lock = 1;
        int idx = find_slot(fd);
        if (idx >= 0 && orig_sceIoLseek && !g_slots[idx].writable) orig_sceIoLseek(fd, g_slots[idx].vpos, PSP_SEEK_SET);
        g_lock = 0;
        int r_direct = orig_sceIoRead(fd, data, size);
        if (!g_lock && idx >= 0 && r_direct > 0) { g_lock = 1; g_slots[idx].vpos += r_direct; g_slots[idx].valid = 0; g_lock = 0; }
        return r_direct;
    }
    g_lock = 1;
    int idx = find_slot(fd);
    if (idx < 0 || g_slots[idx].writable) { g_lock = 0; return orig_sceIoRead(fd, data, size); }

    CacheSlot *s = &g_slots[idx];
    SceOff cur = s->vpos;
    s->age = ++g_tick;

    if (s->valid > 0 && cur >= s->start && (cur + (SceOff)size) <= (s->start + s->valid)) {
        int off = (int)(cur - s->start);
        memcpy(data, g_buf[idx] + off, size);
        s->vpos = cur + (SceOff)size;
        g_lock = 0;
        return (int)size;
    }

    if (orig_sceIoLseek) orig_sceIoLseek(fd, cur, PSP_SEEK_SET);
    if (scePowerGetBusClockFrequency() < 166) scePowerSetBusClockFrequency(166);
    int r = orig_sceIoRead(fd, g_buf[idx], SLOT_SIZE);
    if (r > 0) {
        s->start = cur;
        s->valid = r;
        int copy_n = ((int)size <= r) ? (int)size : r;
        memcpy(data, g_buf[idx], (size_t)copy_n);
        s->vpos = cur + (SceOff)copy_n;
        g_lock = 0;
        return copy_n;
    }
    s->valid = 0;
    g_lock = 0;
    return r;
}

static int hooked_sceIoWrite(SceUID fd, const void *data, SceSize size) {
    if (!g_lock) {
        g_lock = 1;
        int idx = find_slot(fd);
        if (idx >= 0) { g_slots[idx].valid = 0; g_slots[idx].writable = 1; }
        g_lock = 0;
    }
    return orig_sceIoWrite ? orig_sceIoWrite(fd, data, size) : -1;
}

static int hooked_sceIoClose(SceUID fd) {
    int need_sync = 0;
    if (!g_lock) {
        g_lock = 1;
        int idx = find_slot(fd);
        if (idx >= 0) {
            need_sync = g_slots[idx].writable;
            g_slots[idx].fd = -1;
            g_slots[idx].valid = 0;
            g_slots[idx].writable = 0;
        }
        g_lock = 0;
    }
    int res = orig_sceIoClose ? orig_sceIoClose(fd) : 0;
    if (need_sync && !(sceUsbGetState() & PSP_USB_ACTIVATED)) sceIoSync("ms0:", 0);
    return res;
}

static int pwr_cb(int unknown, int powerInfo, void *common) {
    (void)unknown; (void)common;
    if (powerInfo & PSP_POWER_CB_RESUME_COMPLETE) {
        for (int i = 0; i < NUM_SLOTS; ++i) g_slots[i].valid = 0;
    }
    return 0;
}

static int ms_turbo_init(SceSize args, void *argp) {
    (void)args; (void)argp;
    for (int i = 0; i < NUM_SLOTS; ++i) g_slots[i].fd = -1;
    sceKernelDelayThread(1200000);
    int cbid = sceKernelCreateCallback("ms_turbo_pwr", pwr_cb, NULL);
    if (cbid >= 0) scePowerRegisterCallback(-1, cbid);

    u32 f_open  = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x109F50BC);
    u32 f_read  = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x6A638D83);
    u32 f_write = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x42EC03AC);
    u32 f_lseek = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x27EB27B8);
    u32 f_close = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x810C4BC3);

    if (f_open && f_read && f_write && f_lseek && f_close) {
        orig_sceIoOpen  = (void *)f_open;
        orig_sceIoRead  = (void *)f_read;
        orig_sceIoWrite = (void *)f_write;
        orig_sceIoLseek = (void *)f_lseek;
        orig_sceIoClose = (void *)f_close;
        sctrlHENPatchSyscall((void *)f_open,  hooked_sceIoOpen);
        sctrlHENPatchSyscall((void *)f_read,  hooked_sceIoRead);
        sctrlHENPatchSyscall((void *)f_write, hooked_sceIoWrite);
        sctrlHENPatchSyscall((void *)f_lseek, hooked_sceIoLseek);
        sctrlHENPatchSyscall((void *)f_close, hooked_sceIoClose);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int thid = sceKernelCreateThread("ms_turbo_th", ms_turbo_init, 0x30, 0x1000, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}
int module_stop(SceSize args, void *argp) { (void)args; (void)argp; return 0; }
