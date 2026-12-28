TARGET = PSPOscilloscope
OBJS = main.o
CFLAGS = -O3 -G0 -Wall -std=c99 -D_PSP_FW_VERSION=660
LIBS = -lpspaudio -lpsppower -lpsputility -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Oscilloscope & Gen (VFPU)
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
