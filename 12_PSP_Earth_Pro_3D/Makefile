TARGET = PSPEarthPro
OBJS = main.o
CFLAGS = -O3 -G0 -Wall -std=c99 -D_PSP_FW_VERSION=660
LIBS = -lpspgu -lpspgum_vfpu -lpspvfpu -lpsprtc -lpsppower -lpsputility -lpspwlan -lpspnet -lpspnet_inet -lpspnet_apctl -lpspnet_resolver -lpspusb -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Earth Pro 3D v6.0 (Tiles+OSK+GPS)
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
