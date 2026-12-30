TARGET = psp_ki_accel
OBJS = main.o exports.o kirk_stub.o

USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1

CFLAGS = -O3 -G0 -Wall -ffast-math -funroll-loops
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

BUILD_PRX = 1
PRX_EXPORTS = exports.exp
LIBS =

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
