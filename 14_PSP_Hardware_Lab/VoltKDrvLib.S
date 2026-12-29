	.set noreorder

#include "pspstub.s"

	STUB_START "VoltKDrvLib",0x00094001,0x00020005
	STUB_FUNC  0x3357A9F6,volt_kdrv_probe
	STUB_FUNC  0x83D15198,volt_kdrv_set_tachyon
	STUB_END
