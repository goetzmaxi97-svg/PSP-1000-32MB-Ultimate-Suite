#ifndef PSP_MS_IO_DRV_H
#define PSP_MS_IO_DRV_H

#include <stddef.h>
#include <stdint.h>

int psp_ms_read_aligned(const char *path, uint32_t offset, void *dst64, size_t bytes);
int psp_ms_write_atomic(const char *path, const void *src, size_t bytes);

#endif
