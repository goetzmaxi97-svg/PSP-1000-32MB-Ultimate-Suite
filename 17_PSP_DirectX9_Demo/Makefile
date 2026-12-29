TARGET = PSP_DX9_Demo
OBJS = main.o
INCDIR = . ../common
CFLAGS = -std=c99 -Os -G0 -Wall
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)
LIBDIR = .
LDFLAGS =
LIBS = -lpspgum -lpspgu -lpspdisplay -lpspctrl -lpspdebug -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP DirectX 9 GE Bridge Demo
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
