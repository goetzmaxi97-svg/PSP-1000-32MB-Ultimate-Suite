TARGET = PSP_USB_Display
OBJS = main.o
INCDIR = .
CFLAGS = -std=c99 -Os -G0 -Wall
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
LIBDIR = .
LDFLAGS =
LIBS = -lpspusb -lpsppower -lpspdisplay -lpspctrl -lpspdebug
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP USB DirectX Streamer
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
