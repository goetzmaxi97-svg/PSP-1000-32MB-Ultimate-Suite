TARGET = PSPEarthPro
OBJS = main.o
CFLAGS = -O3 -G0 -Wall -std=c99 -D_PSP_FW_VERSION=660
LIBS = -lpspgu -lpspgum_vfpu -lpsprtc -lpsppower -lpsputility -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Earth Pro 3D v3.0 (VFPU+RTC)
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
