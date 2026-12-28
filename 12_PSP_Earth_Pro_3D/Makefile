TARGET = PSPEarthPro
OBJS = main.o
CFLAGS = -O3 -G0 -Wall -std=c99 -D_PSP_FW_VERSION=660
LIBS = -lpspgu -lpspgum -lpsppower -lpsputility -lpspwlan -lpspnet -lpspnet_inet -lpspnet_apctl -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Earth Pro 3D 2026 (All-Chip)
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
