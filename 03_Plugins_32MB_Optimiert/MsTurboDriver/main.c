#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspusb.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("PSP_MS_Turbo_2026", 0x1000, 1, 0);
PSP_MAIN_THREAD_ATTR(0);

#define CACHE_SIZE (16 * 1024)

static unsigned char __attribute__((aligned(64))) g_cache[CACHE_SIZE];
static SceUID g_cached_fd = -1;
static SceOff g_cache_start = 0;
static int g_cache_valid = 0;
static volatile int g_lock = 0;

static SceUID (*orig_sceIoOpen)(const char *file, int flags, SceMode mode) = NULL;
static int (*orig_sceIoRead)(SceUID fd, void *data, SceSize size) = NULL;
static SceOff (*orig_sceIoLseek)(SceUID fd, SceOff offset, int whence) = NULL;
static int (*orig_sceIoClose)(SceUID fd) = NULL;

static SceUID hooked_sceIoOpen(const char *file, int flags, SceMode mode) {
    SceUID fd = orig_sceIoOpen ? orig_sceIoOpen(file, flags, mode) : -1;
    if (fd >= 0 && file && strncmp(file, "ms0:", 4) == 0 && !(flags & PSP_O_WRONLY)) {
        if (!g_lock) { g_lock = 1; g_cached_fd = fd; g_cache_valid = 0; g_lock = 0; }
    }
    return fd;
}

static int hooked_sceIoRead(SceUID fd, void *data, SceSize size) {
    if (!orig_sceIoRead) return -1;
    if (fd != g_cached_fd || !data || size == 0 || size >= (CACHE_SIZE / 2) || (sceUsbGetState() & PSP_USB_ACTIVATED)) {
        if (fd == g_cached_fd && !g_lock) { g_lock = 1; g_cache_valid = 0; g_lock = 0; }
        return orig_sceIoRead(fd, data, size);
    }
    if (g_lock) return orig_sceIoRead(fd, data, size);
    g_lock = 1;

    SceOff cur = orig_sceIoLseek ? orig_sceIoLseek(fd, 0, PSP_SEEK_CUR) : -1;
    if (cur < 0) { g_lock = 0; return orig_sceIoRead(fd, data, size); }

    if (g_cache_valid > 0 && cur >= g_cache_start && (cur + (SceOff)size) <= (g_cache_start + g_cache_valid)) {
        int off = (int)(cur - g_cache_start);
        memcpy(data, g_cache + off, size);
        if (orig_sceIoLseek) orig_sceIoLseek(fd, cur + (SceOff)size, PSP_SEEK_SET);
        g_lock = 0;
        return (int)size;
    }

    int r = orig_sceIoRead(fd, g_cache, CACHE_SIZE);
    if (r > 0) {
        g_cache_start = cur;
        g_cache_valid = r;
        int copy_n = ((int)size <= r) ? (int)size : r;
        memcpy(data, g_cache, (size_t)copy_n);
        if (orig_sceIoLseek) orig_sceIoLseek(fd, cur + (SceOff)copy_n, PSP_SEEK_SET);
        g_lock = 0;
        return copy_n;
    }
    g_cache_valid = 0;
    g_lock = 0;
    return r;
}

static int hooked_sceIoClose(SceUID fd) {
    if (fd == g_cached_fd && !g_lock) { g_lock = 1; g_cached_fd = -1; g_cache_valid = 0; g_lock = 0; }
    return orig_sceIoClose ? orig_sceIoClose(fd) : 0;
}

static int ms_turbo_init(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(1200000);
    u32 f_open  = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x109F50BC);
    u32 f_read  = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x6A638D83);
    u32 f_lseek = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x27EB27B8);
    u32 f_close = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x810C4BC3);

    if (f_open && f_read && f_lseek && f_close) {
        orig_sceIoOpen  = (void *)f_open;
        orig_sceIoRead  = (void *)f_read;
        orig_sceIoLseek = (void *)f_lseek;
        orig_sceIoClose = (void *)f_close;
        sctrlHENPatchSyscall((void *)f_open,  hooked_sceIoOpen);
        sctrlHENPatchSyscall((void *)f_read,  hooked_sceIoRead);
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
