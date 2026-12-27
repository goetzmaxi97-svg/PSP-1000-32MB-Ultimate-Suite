TARGET = CX_Explorer
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall
LIBS = -lpsppower -lpspusb -lpspusbstor
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = CX Datei-Explorer 2026
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
