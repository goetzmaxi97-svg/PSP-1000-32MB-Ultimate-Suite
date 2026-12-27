TARGET = WaveOS
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall
PSP_FW_VERSION = 660
LIBS = -lpspmp3 -lpspaudio -lpsputility -lpsppower
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = WaveOS (MusicBee Edition)
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
