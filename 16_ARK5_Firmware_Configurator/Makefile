TARGET = ARK5Config
OBJS = main.o
INCDIR = .
CFLAGS = -std=c99 -Os -G0 -Wall
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
LIBDIR = .
LDFLAGS =
LIBS = -lpsppower -lpspsystemctrl_user -lpspdisplay -lpspctrl -lpspdebug
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = ARK-5 Firmware Konfigurator
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
