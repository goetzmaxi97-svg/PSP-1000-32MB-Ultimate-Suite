TARGET = PSPHardwareLab
OBJS = main.o VoltKDrvLib.o
CFLAGS = -O3 -G0 -Wall -ffast-math -fsingle-precision-constant
LIBS = -lpspkubridge -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Hardware Lab
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
