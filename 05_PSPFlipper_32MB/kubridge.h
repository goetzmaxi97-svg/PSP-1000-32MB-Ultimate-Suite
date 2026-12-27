#ifndef __KUBRIDGE_H__
#define __KUBRIDGE_H__

#include <pspsdk.h>
#include <pspkernel.h>
#include <pspmodulemgr.h>

#ifdef __cplusplus
extern "C" {
#endif

SceUID kuKernelLoadModule(const char *path, int flags, SceKernelLMOption *option);
int kuKernelGetModel(void);

#ifdef __cplusplus
}
#endif

#endif
