	.set noreorder

#include "pspstub.s"

	STUB_START "RawUsbDispLib",0x00094001,0x00010005
	STUB_FUNC  0x7A77BF20,raw_usb_get_fb
	STUB_END
