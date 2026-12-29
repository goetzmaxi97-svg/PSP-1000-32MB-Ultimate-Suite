TARGET = tilefinch_xmb_hook
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall -fno-pic
PSP_FW_VERSION = 660
BUILD_PRX = 1
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
LDFLAGS = -nostartfiles
LIBS = -lpspsystemctrl_kernel -lpspiofilemgr_driver
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
