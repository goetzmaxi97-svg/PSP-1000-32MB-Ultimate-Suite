TARGET = psp_ki_vsh
OBJS = main_vsh.o ctrl_stub.o
BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
CFLAGS = -O2 -G0 -Wall
LIBS = -lpspdisplay_driver -lpspge_driver -lpspctrl -lpspctrl_driver -lpsppower_driver -lpsprtc_driver -lpspaudio_driver

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build_prx.mak
