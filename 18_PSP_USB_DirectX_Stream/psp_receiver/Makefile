TARGET = PSP_USB_Display
OBJS = main.o RawUsbDispLib.o
CFLAGS = -O3 -G0 -Wall -ffast-math -fsingle-precision-constant
LIBS = -lpspkubridge -lpspusb -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP USB DirectX Stream
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
