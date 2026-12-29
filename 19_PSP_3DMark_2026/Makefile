TARGET = 3DMark_PSP1001
OBJS = main.o gu_core.o vfpu_math.o assets_proc.o scenes_firestrike.o scenes_timespy.o scenes_portroyal.o audio_synth.o

CFLAGS = -O3 -G0 -Wall -ffast-math -fsingle-precision-constant
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LIBS = -lpspgum -lpspgu -lpsprtc -lpsppower -lpspaudio -lpspdebug -lm
LDFLAGS = -Wl,-zmax-page-size=128

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = 3DMark PSP-1001 Edition
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
