TARGET = SuiteManager
OBJS = main.o
CFLAGS = -std=c99 -Os -G0 -Wall
PSP_FW_VERSION = 660
LIBS = -lpsppower -lpspumd -lpspsystemctrl_user -lpspsystemctrl_user -lpspsystemctrl_user -lpsprtc -lpspnet -lpspnet_inet -lpspnet_apctl -lpspnet_resolver -lpspwlan -lpsputility
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSP Suite-Manager 2026 (v3.1 M3)
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
