    .set noreorder

#include "pspimport.s"

    IMPORT_START "psp_ki_accel",0x40010000
    IMPORT_FUNC  "psp_ki_accel",0x11223344,pspKiAccelInit
    IMPORT_FUNC  "psp_ki_accel",0x11223345,pspKiAccelGetStatus
    IMPORT_FUNC  "psp_ki_accel",0x11223346,pspKiAccelMeDotF32
    IMPORT_FUNC  "psp_ki_accel",0x11223347,pspKiAccelKirkPrng
    IMPORT_FUNC  "psp_ki_accel",0x11223348,pspKiAccelKirkAes128
