#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspusb.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("Tilefinch_XMB_Hook", 0x1000, 3, 0);
PSP_MAIN_THREAD_ATTR(0);

static int (*orig_LoadExecWithApitype)(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param) = NULL;
static SceUID (*orig_sceIoOpen)(const char *file, int flags, SceMode mode) = NULL;
static volatile int g_launch_target = 0; /* 1 = Tilefinch Browser, 2 = WaveOS Audio */

static const char *find_app_eboot(int target) {
    static const char *browser_paths[] = {
        "ms0:/PSP/GAME/CAT_03_Internet & Dateien/Tilefinch_Browser/EBOOT.PBP",
        "ms0:/PSP/GAME/CAT_02_TilefinchBrowser/EBOOT.PBP",
        "ms0:/PSP/GAME/Tilefinch_Browser/EBOOT.PBP"
    };
    static const char *audio_paths[] = {
        "ms0:/PSP/GAME/CAT_04_Audio & Funk/WaveOS_Audio/EBOOT.PBP",
        "ms0:/PSP/GAME/CAT_03_WaveOSAudio/EBOOT.PBP",
        "ms0:/PSP/GAME/WaveOS_Audio/EBOOT.PBP"
    };
    const char **list = (target == 2) ? audio_paths : browser_paths;
    for (int i = 0; i < 3; ++i) {
        SceUID fd = orig_sceIoOpen ? orig_sceIoOpen(list[i], PSP_O_RDONLY, 0) : sceIoOpen(list[i], PSP_O_RDONLY, 0);
        if (fd >= 0) {
            sceIoClose(fd);
            return list[i];
        }
    }
    return NULL;
}

static void launch_app_now(int target) {
    const char *path = find_app_eboot(target);
    if (!path || !orig_LoadExecWithApitype) return;
    struct SceKernelLoadExecVSHParam p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.args = (int)strlen(path) + 1;
    p.argp = (void *)path;
    p.key  = "game";
    orig_LoadExecWithApitype(0x141, path, &p); /* 0x141 = PSP_INIT_APITYPE_MS2 */
}

static SceUID hooked_sceIoOpen(const char *file, int flags, SceMode mode) {
    if (file && !(sceUsbGetState() & PSP_USB_ACTIVATED)) {
        if (strstr(file, "flash0:/vsh/module/lftv_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/oneseg_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/skype_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/rss_browser_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/premo_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/np_signup_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/store_browser_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/radioshack_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/content_browser_plugin.prx")) {
            return -1;
        }
        /* Wenn im XMB Musik -> Memory Stick gewaehlt wird, WaveOS_Audio starten! */
        if (strstr(file, "flash0:/vsh/module/music_browser_plugin.prx") ||
            strstr(file, "flash0:/vsh/module/msaudio_plugin.prx")) {
            g_launch_target = 2;
            return -1;
        }
        if (strstr(file, "flash0:/vsh/resource/topmenu_plugin.rco")) {
            SceUID custom = orig_sceIoOpen ? orig_sceIoOpen("ms0:/seplugins/topmenu_clean.rco", flags, mode) : -1;
            if (custom >= 0) return custom;
        }
    }
    return orig_sceIoOpen ? orig_sceIoOpen(file, flags, mode) : -1;
}

static int hooked_LoadExecWithApitype(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param) {
    if (file && (strstr(file, "htmlviewer") || strstr(file, "browser") || strstr(file, "netfront"))) {
        const char *tf = find_app_eboot(1);
        if (tf && orig_LoadExecWithApitype) {
            struct SceKernelLoadExecVSHParam p;
            memset(&p, 0, sizeof(p));
            p.size = sizeof(p);
            p.args = (int)strlen(tf) + 1;
            p.argp = (void *)tf;
            p.key  = "game";
            return orig_LoadExecWithApitype(0x141, tf, &p);
        }
    }
    return orig_LoadExecWithApitype ? orig_LoadExecWithApitype(apitype, file, param) : -1;
}

static int hook_init_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(1200000);
    u32 f_open = sctrlHENFindFunction("sceIOFileManager", "IoFileMgrForUser", 0x109F50BC);
    if (f_open) {
        orig_sceIoOpen = (void *)f_open;
        sctrlHENPatchSyscall((void *)f_open, hooked_sceIoOpen);
    }
    u32 fn = sctrlHENFindFunction("sceLoadExec", "LoadExecForKernel", 0xD8320A28);
    if (!fn) fn = sctrlHENFindFunction("sceLoadExec", "LoadExecForUser", 0xBD2F1094);
    if (fn) {
        orig_LoadExecWithApitype = (void *)fn;
        sctrlHENPatchSyscall((void *)fn, hooked_LoadExecWithApitype);
    }
    while (1) {
        if (g_launch_target != 0) {
            int t = g_launch_target;
            g_launch_target = 0;
            launch_app_now(t);
        }
        sceKernelDelayThread(80000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int thid = sceKernelCreateThread("tf_xmb_hook", hook_init_thread, 0x32, 0x1000, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    return 0;
}
