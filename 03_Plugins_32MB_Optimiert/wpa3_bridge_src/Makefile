TARGET = psp_wpa3_bridge
OBJS = main.o

USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1

CFLAGS = -O3 -G0 -Wall -ffast-math
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

BUILD_PRX = 1
LIBS = -lpspwlan -lpspnet -lpspnet_apctl -lpspnet_inet -lpsprtc

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
