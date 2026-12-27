TARGET = SuiteManager
OBJS = main.o

CFLAGS = -Os -G0 -Wall
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBS = -lpsppower -lpsprtc -lpspnet -lpspnet_inet -lpspnet_apctl -lpspnet_resolver -lpspwlan -lpsputility

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Suite-Manager 2026

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
