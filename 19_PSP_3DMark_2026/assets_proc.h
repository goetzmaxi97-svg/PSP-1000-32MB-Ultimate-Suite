#ifndef ASSETS_PROC_H
#define ASSETS_PROC_H

#include <pspkernel.h>
#include <pspgu.h>

void assets_proc_init(void);
void assets_bind_magma(void);
void assets_bind_scifi(void);
void assets_bind_lightmap(void);
void *assets_get_env_vram(void);

void assets_bind_chrome(void);
void assets_bind_lava_veins(void);
void assets_bind_scifi_tile(void);
#endif
