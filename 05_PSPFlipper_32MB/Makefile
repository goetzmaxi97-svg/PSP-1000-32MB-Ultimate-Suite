TARGET = PSPFlipper
OBJS = main.o gfx.o sound.o ui.o ir_parser.o ir_module.o wifi_module.o sys_module.o usb_module.o audio_module.o gen_module.o KUBridge.o apctl_stubs.o

INCDIR = .
CFLAGS = -Os -G0 -Wall
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR = .
LDFLAGS =
LIBS = -lpspnet -lpspnet_inet -lpspnet_apctl -lpspnet_resolver -lpspwlan -lpspusb -lpspaudio -lpsputility -lpsppower -lpspgu -lpspge -lpspdisplay -lpspctrl -lpspdebug

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Flipper Zero
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG
PSP_LARGE_MEMORY = 1

PSPSDK=$(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
