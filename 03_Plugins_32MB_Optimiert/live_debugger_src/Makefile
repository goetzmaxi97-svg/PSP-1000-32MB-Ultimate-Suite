TARGET = psp_live_debugger
OBJS = main.o
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
CFLAGS = -O2 -G0 -Wall -fno-pic
ASFLAGS = $(CFLAGS)
LDFLAGS = -mno-crt0 -nostartfiles
LIBS = -lpspsystemctrl_kernel -lpspdisplay_driver -lpspctrl_driver -lpspiofilemgr_kernel -lpsppower_driver -lpsprtc_driver
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
