TARGET = VSHMENU
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall -fno-pic
PSP_FW_VERSION = 660
BUILD_PRX = 1
USE_PSPSDK_LIBS = 1
USE_PSPSDK_LIBC = 1
LDFLAGS = -nostartfiles
LIBS = -lpspsystemctrl_user -lpspvshctrl -lpspkubridge -lpspdisplay -lpspctrl -lpsppower -lpspusb -lpspusbstor
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
