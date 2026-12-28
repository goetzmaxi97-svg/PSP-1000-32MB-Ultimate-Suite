TARGET = PSPEarthPro
OBJS = main.o

CFLAGS = -O3 -G0 -Wall -std=c99
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBS = -lpspgu -lpspgum_vfpu -lpspvfpu -lpsprtc -lpsppower -lpsputility -lpspwlan -lpspnet -lpspnet_inet -lpspnet_apctl -lpspnet_resolver -lpspusb -lm

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Google Earth Pro 3D v27.0 (Cockpit Flight Sim, Aurora v26.1 (Modern 3-Tab Settings + CFG Save) 24h Timelapse)
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG
PSP_LARGE_MEMORY = 1

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
