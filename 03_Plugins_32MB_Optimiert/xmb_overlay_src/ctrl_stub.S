#include <pspstub.s>

	STUB_START "sceCtrl_driver",0x00010000,0x00010005
	STUB_FUNC  0x7CA723DC,sceCtrlSetButtonMasks
	STUB_END
