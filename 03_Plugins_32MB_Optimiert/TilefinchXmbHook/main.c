#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("Tilefinch_XMB_Hook", 0x1000, 1, 0);
PSP_MAIN_THREAD_ATTR(0);

static int (*orig_LoadExecWithApitype)(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param) = NULL;

static const char *find_tilefinch_eboot(void) {
    static const char *candidates[] = {
        "ms0:/PSP/GAME/CAT_03_Internet & Dateien/Tilefinch_Browser/EBOOT.PBP",
        "ms0:/PSP/GAME/CAT_02_TilefinchBrowser/EBOOT.PBP",
        "ms0:/PSP/GAME/Tilefinch_Browser/EBOOT.PBP"
    };
    for (int i = 0; i < 3; ++i) {
        SceUID fd = sceIoOpen(candidates[i], PSP_O_RDONLY, 0);
        if (fd >= 0) {
            sceIoClose(fd);
            return candidates[i];
        }
    }
    return NULL;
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
            return orig_LoadExecWithApitype(0x141, tf, &p); /* 0x141 = PSP_INIT_APITYPE_MS2 */
        }
    }
    return orig_LoadExecWithApitype ? orig_LoadExecWithApitype(apitype, file, param) : -1;
}

static int hook_init_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(1500000);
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
