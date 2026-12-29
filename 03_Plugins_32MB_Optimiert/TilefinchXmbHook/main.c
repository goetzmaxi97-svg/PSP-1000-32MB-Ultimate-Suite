#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspusb.h>
#include <systemctrl.h>
#include <string.h>

PSP_MODULE_INFO("Tilefinch_XMB_Hook", 0x1000, 4, 0);
PSP_MAIN_THREAD_ATTR(0);

static SceUID (*orig_LoadModule)(const char *path, int flags, SceKernelLMOption *option) = NULL;
static volatile int g_launch_target = 0; /* 1 = Tilefinch Browser, 2 = WaveOS Audio */

static const char *find_app_eboot(int target) {
    static const char *browser_paths[] = {
        "ms0:/PSP/GAME/CAT_03_Internet & Dateien/Tilefinch_Browser/EBOOT.PBP",
        "ms0:/PSP/GAME/CAT_02_TilefinchBrowser/EBOOT.PBP",
        "ms0:/PSP/GAME/04_Tilefinch_2026_Browser_32MB/EBOOT.PBP"
    };
    static const char *audio_paths[] = {
        "ms0:/PSP/GAME/CAT_04_Audio & Funk/WaveOS_Audio/EBOOT.PBP",
        "ms0:/PSP/GAME/CAT_03_WaveOSAudio/EBOOT.PBP",
        "ms0:/PSP/GAME/08_WaveOS_Audio_2026/EBOOT.PBP"
    };
    const char **list = (target == 2) ? audio_paths : browser_paths;
    for (int i = 0; i < 3; ++i) {
        SceUID fd = sceIoOpen(list[i], PSP_O_RDONLY, 0);
        if (fd >= 0) {
            sceIoClose(fd);
            return list[i];
        }
    }
    return NULL;
}

static void launch_app_now(int target) {
    const char *path = find_app_eboot(target);
    if (!path) return;
    struct SceKernelLoadExecVSHParam p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.args = (int)strlen(path) + 1;
    p.argp = (void *)path;
    p.key  = "game";
    sctrlKernelLoadExecVSHMs2(path, &p);
}

static SceUID hooked_LoadModule(const char *path, int flags, SceKernelLMOption *option) {
    if (path && !(sceUsbGetState() & PSP_USB_ACTIVATED)) {
        if (strstr(path, "htmlviewer_plugin.prx") || strstr(path, "netfront") || strstr(path, "browser_plugin.prx")) {
            if (find_app_eboot(1)) {
                g_launch_target = 1;
                return -1;
            }
        }
        if (strstr(path, "music_browser_plugin.prx") || strstr(path, "msaudio_plugin.prx")) {
            if (find_app_eboot(2)) {
                g_launch_target = 2;
                return -1;
            }
        }
    }
    return orig_LoadModule ? orig_LoadModule(path, flags, option) : -1;
}

static int hook_init_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelDelayThread(1200000);

    u32 f_lm = sctrlHENFindFunction("sceModuleManager", "ModuleMgrForUser", 0x977DE386);
    if (!f_lm) f_lm = sctrlHENFindFunction("sceModuleManager", "ModuleMgrForKernel", 0x977DE386);
    if (f_lm) {
        orig_LoadModule = (void *)f_lm;
        sctrlHENPatchSyscall((void *)f_lm, hooked_LoadModule);
    }

    while (1) {
        if (g_launch_target != 0) {
            int t = g_launch_target;
            g_launch_target = 0;
            sceKernelDelayThread(120000);
            launch_app_now(t);
        }
        sceKernelDelayThread(60000);
    }
    return 0;
}

int module_start(SceSize args, void *argp) {
    (void)args; (void)argp;
    int thid = sceKernelCreateThread("tf_xmb_hook", hook_init_thread, 0x32, 0x800, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
    return 0;
}

int module_stop(SceSize args, void *argp) {
    (void)args; (void)argp;
    return 0;
}
