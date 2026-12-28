TARGET = SDRPlusPlus_PSP
OBJS = main.o
CFLAGS = -O3 -G0 -Wall -std=c99 -D_PSP_FW_VERSION=660
LIBS = -lpspgu -lpspusb -lpspusbbus -lpspaudio -lpsppower -lpspnet -lpspnet_inet -lpspnet_apctl -lpspnet_resolver -lpspwlan -lpsputility -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = SDR++ PSP-1000 v8.0 (Stereo+ADSB)
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
