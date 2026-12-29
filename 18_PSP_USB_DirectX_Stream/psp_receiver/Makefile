TARGET = PSP_USB_Display
OBJS = main.o
CFLAGS = -O3 -G0 -Wall -ffast-math -fsingle-precision-constant
LIBS = -lpspnet -lpspnet_inet -lpspnet_apctl -lpspnet_resolver -lpsputility -lpsppower -lpspdebug -lpspdisplay -lpspge -lpspctrl -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP DirectX Live Display
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
