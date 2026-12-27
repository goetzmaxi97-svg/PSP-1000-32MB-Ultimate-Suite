    .set noreorder

#include "pspimport.s"

    IMPORT_START "KUBridge", 0x40090000
    IMPORT_FUNC  "KUBridge", 0x4C25EA72, kuKernelLoadModule
    IMPORT_FUNC  "KUBridge", 0x24331850, kuKernelGetModel

    IMPORT_START "sceNetApctl",0x00090000
    IMPORT_FUNC  "sceNetApctl",0xE9B2E5E6,sceNetApctlScanUser
    IMPORT_FUNC  "sceNetApctl",0x6BD10C15,sceNetApctlGetBSSDescIDListUser
    IMPORT_FUNC  "sceNetApctl",0x04776994,sceNetApctlGetBSSDescEntryUser
