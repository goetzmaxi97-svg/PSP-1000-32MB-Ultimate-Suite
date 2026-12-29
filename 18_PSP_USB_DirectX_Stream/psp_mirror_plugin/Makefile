TARGET = psp_usb_mirror
OBJS = main.o
USE_KERNEL_LIBC = 1
USE_KERNEL_LIBS = 1
BUILD_PRX = 1
LIBS = -lpspusb_driver -lpspdisplay_driver
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
