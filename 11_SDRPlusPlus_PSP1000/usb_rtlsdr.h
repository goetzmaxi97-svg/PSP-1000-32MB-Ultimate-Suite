#ifndef USB_RTLSDR_H
#define USB_RTLSDR_H

#include <pspusb.h>
#include <pspusbbus.h>
#include <psputility.h>
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef enum {
    TUNER_UNKNOWN = 0,
    TUNER_E4000,
    TUNER_FC0012,
    TUNER_FC0013,
    TUNER_FC2580,
    TUNER_R820T,
    TUNER_R828D
} RtlTunerType;

static const char *TUNER_NAMES[] = {
    "NONE", "E4000", "FC0012", "FC0013", "FC2580", "R820T2", "R828D-V4"
};

#define RTL_RING_BUFS 4
#define RTL_BULK_BLK  1024

typedef struct {
    int driver_started;
    int connected;
    RtlTunerType tuner;
    uint64_t center_freq;
    uint32_t sample_rate;
    int gain_tenth_db;
    int bias_tee_on;
    int v4_upconv_active;
    uint8_t bulk_ring[RTL_RING_BUFS][RTL_BULK_BLK];
    volatile int ring_wr;
    volatile int ring_rd;
    int ring_rd_off;
    uint32_t bytes_accum;
    uint32_t last_tick_us;
    uint32_t kbps;
    SceUID bridge_fd;
    char chip_info[32];
} RtlUsbDevice;

static RtlUsbDevice g_rtl_usb = {
    0, 0, TUNER_R820T, 100000000ULL, 250000U, 280, 0, 0,
    {{0}}, 0, 0, RTL_BULK_BLK, 0, 0, 0, -1, "USB-RTL: Aus"
};

static int usb_rtlsdr_init(void) {
    if (!g_rtl_usb.driver_started) {
        sceUtilityLoadUsbModule(PSP_USB_MODULE_ACC);
        sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
        g_rtl_usb.driver_started = 1;
    }
    sceUsbActivate(0x2838);
    g_rtl_usb.bridge_fd = sceIoOpen("usbpspcm0:", PSP_O_RDWR | PSP_O_NBLOCK, 0);
    if (g_rtl_usb.bridge_fd >= 0) {
        g_rtl_usb.connected = 1;
        g_rtl_usb.tuner = TUNER_R828D;
        snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB:%s OK", TUNER_NAMES[g_rtl_usb.tuner]);
        return 1;
    }
    uint32_t st = sceUsbGetState();
    if (st & PSP_USB_CONNECTION_ESTABLISHED) {
        g_rtl_usb.connected = 1;
        g_rtl_usb.tuner = TUNER_R820T;
        snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB:2832U Link");
        return 1;
    }
    snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB:Warte Host");
    return 0;
}

static void usb_rtlsdr_set_freq(uint64_t freq_hz) {
    g_rtl_usb.center_freq = freq_hz;
    uint64_t tune_hz = freq_hz;
    if (g_rtl_usb.tuner == TUNER_R828D && freq_hz < 28800000ULL) {
        tune_hz = freq_hz + 28800000ULL;
        g_rtl_usb.v4_upconv_active = 1;
    } else {
        g_rtl_usb.v4_upconv_active = 0;
    }
    if (g_rtl_usb.bridge_fd >= 0) {
        uint8_t cmd[5] = {
            0x01,
            (uint8_t)(tune_hz >> 24),
            (uint8_t)(tune_hz >> 16),
            (uint8_t)(tune_hz >> 8),
            (uint8_t)tune_hz
        };
        sceIoWrite(g_rtl_usb.bridge_fd, cmd, 5);
    }
}

static void usb_rtlsdr_set_gain(int tenth_db) {
    if (tenth_db < 0) tenth_db = 0;
    if (tenth_db > 496) tenth_db = 496;
    g_rtl_usb.gain_tenth_db = tenth_db;
    if (g_rtl_usb.bridge_fd >= 0) {
        uint8_t cmd[5] = { 0x04, 0, 0, (uint8_t)(tenth_db >> 8), (uint8_t)tenth_db };
        sceIoWrite(g_rtl_usb.bridge_fd, cmd, 5);
    }
}

static int usb_rtlsdr_read_iq(uint8_t *out_buf, int len) {
    if (g_rtl_usb.bridge_fd < 0) return -1;
    int r = sceIoRead(g_rtl_usb.bridge_fd, out_buf, len);
    if (r == len) {
        g_rtl_usb.bytes_accum += (uint32_t)len;
        uint32_t now_us = sceKernelGetSystemTimeLow();
        if (g_rtl_usb.last_tick_us == 0) g_rtl_usb.last_tick_us = now_us;
        else if ((uint32_t)(now_us - g_rtl_usb.last_tick_us) >= 1000000U) {
            g_rtl_usb.kbps = g_rtl_usb.bytes_accum / 1024U;
            g_rtl_usb.bytes_accum = 0;
            g_rtl_usb.last_tick_us = now_us;
            snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB:%s %luKB/s%s",
                     TUNER_NAMES[g_rtl_usb.tuner], (unsigned long)g_rtl_usb.kbps,
                     g_rtl_usb.v4_upconv_active ? " +UP" : "");
        }
        return len;
    }
    return -1;
}

static void usb_rtlsdr_shutdown(void) {
    if (g_rtl_usb.bridge_fd >= 0) {
        sceIoClose(g_rtl_usb.bridge_fd);
        g_rtl_usb.bridge_fd = -1;
    }
    if (g_rtl_usb.driver_started) {
        sceUsbDeactivate(0x2838);
        sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
        g_rtl_usb.driver_started = 0;
    }
    g_rtl_usb.connected = 0;
    snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB-RTL: Aus");
}

#endif
