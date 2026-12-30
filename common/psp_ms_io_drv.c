#include "psp_ms_io_drv.h"
#include <pspiofilemgr.h>
#include <pspkernel.h>

int psp_ms_read_aligned(const char *path, uint32_t offset, void *dst64, size_t bytes) {
    if (!path || !dst64 || bytes == 0) return -1;
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0) return -1;
    if (offset > 0) sceIoLseek(fd, (SceOff)offset, PSP_SEEK_SET);
    int r = sceIoRead(fd, dst64, bytes);
    sceIoClose(fd);
    if (r > 0) sceKernelDcacheWritebackInvalidateRange(dst64, (unsigned int)r);
    return r;
}

int psp_ms_write_atomic(const char *path, const void *src, size_t bytes) {
    if (!path || !src) return -1;
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return -1;
    int w = sceIoWrite(fd, src, bytes);
    sceIoClose(fd);
    return w;
}
