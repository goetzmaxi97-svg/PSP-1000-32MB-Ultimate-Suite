TARGET = CX_Explorer
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall
PSP_FW_VERSION = 660
LIBS = -lpspsystemctrl_user -lpspgu -lpspjpeg -lpsputility -lpsppower -lpspwlan -lpspnet_resolver -lpspnet_apctl -lpspnet_inet -lpspnet -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Cx File Explorer 2026
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
