#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspusb.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("Tilefinch_XMB_Hook", 0x1000, 2, 0);
PSP_MAIN_THREAD_ATTR(0);

static int (*orig_LoadExecWithApitype)(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param) = NULL;
static SceUID (*orig_sceIoOpen)(const char *file, int flags, SceMode mode) = NULL;

static const char *find_tilefinch_eboot(void) {
    static const char *candidates[] = {
        "ms0:/PSP/GAME/CAT_03_Internet & Dateien/Tilefinch_Browser/EBOOT.PBP",
        "ms0:/PSP/GAME/CAT_02_TilefinchBrowser/EBOOT.PBP",
        "ms0:/PSP/GAME/Tilefinch_Browser/EBOOT.PBP"
    };
    for (int i = 0; i < 3; ++i) {
        SceUID fd = orig_sceIoOpen ? orig_sceIoOpen(candidates[i], PSP_O_RDONLY, 0) : sceIoOpen(candidates[i], PSP_O_RDONLY, 0);
        if (fd >= 0) {
            sceIoClose(fd);
            return candidates[i];
        }
    }
    return NULL;
}

/* Blendet veraltete Sony-XMB-Icons (Comics, LocationFree, RSS, Store, SensMe, RemotePlay, InfoBoard) durch Dummy-RCO-Redirect aus */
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
            return -1; /* Veraltete Dienste im XMB unsichtbar machen */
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
        const char *tf = find_tilefinch_eboot();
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
