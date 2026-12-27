TARGET = WaveOS
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall
LIBS = -lpspmp3 -lpspaudio -lpsputility -lpsppower -lpspdisplay
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = WaveOS
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
