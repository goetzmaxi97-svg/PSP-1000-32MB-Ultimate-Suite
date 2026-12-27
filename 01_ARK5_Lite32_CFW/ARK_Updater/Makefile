TARGET = ARK_Updater
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall
LIBS = -lpsppower
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = ARK-5 Lite32 Updater
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
