TARGET = PSPHardwareLab
OBJS = main.o
CFLAGS = -O3 -G0 -Wall -std=c99 -D_PSP_FW_VERSION=660
LIBS = -lpsppower -lm
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Hardware-Lab (Akku & Stick)
PSP_LARGE_MEMORY = 1
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
