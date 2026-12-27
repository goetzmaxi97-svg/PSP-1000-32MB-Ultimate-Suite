.set noreorder
#include "pspimport.s"
    IMPORT_START "sceNetApctl",0x00090000
    IMPORT_FUNC  "sceNetApctl",0xE9B2E5E6,sceNetApctlScanUser
    IMPORT_FUNC  "sceNetApctl",0x6BD10C15,sceNetApctlGetBSSDescIDListUser
    IMPORT_FUNC  "sceNetApctl",0x04776994,sceNetApctlGetBSSDescEntryUser
