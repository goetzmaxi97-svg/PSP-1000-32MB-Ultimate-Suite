#ifndef USB_RTLSDR_H
#define USB_RTLSDR_H

#include <pspkernel.h>
#include <pspusb.h>
#include <pspusbbus.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

/* Realtek RTL2832U + Rafael Micro R820T/R820T2 Konstanten */
#define RTL2832U_VID        0x0BDA
#define RTL2832U_PID_2838   0x2838
#define RTL2832U_PID_2832   0x2832
#define R820T_I2C_ADDR      0x34

typedef struct {
    int initialized;
    int dongle_connected;
    uint32_t sample_rate;
    uint64_t center_freq;
    char chip_info[40];
} RtlUsbDevice;

static RtlUsbDevice g_rtl_usb = { 0, 0, 250000, 100000000ULL, "USB-RTL: Nicht aktiv" };

static const uint8_t R820T_INIT_REGS[27] = {
    0x83, 0x32, 0x75, 0xC0, 0x40, 0xD6, 0x6C, 0xF5, 0x63,
    0x75, 0x68, 0x6C, 0x83, 0x80, 0x00, 0x0F, 0x00, 0xC0,
    0x30, 0x48, 0xCC, 0x60, 0x00, 0x54, 0xAE, 0x4A, 0xC0
};

static struct UsbEndpoint g_rtl_eps[2] = { { 0, 0, 0 }, { 1, 0, 0 } };
static struct UsbInterface g_rtl_intfs[1] = { { 0xFFFFFFFF, 0, 1 } };

static int rtl_usb_attach(int speed, void *arg1, void *arg2) {
    (void)speed; (void)arg1; (void)arg2;
    g_rtl_usb.dongle_connected = 1;
    snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "RTL2832U + R820T2 (USB)");
    return 0;
}

static int rtl_usb_detach(int arg1, int arg2, void *arg3) {
    (void)arg1; (void)arg2; (void)arg3;
    g_rtl_usb.dongle_connected = 0;
    snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB-RTL getrennt");
    return 0;
}

static struct UsbDriver g_rtl_driver = {
    "RTL2832U_SDR_DRV", 2, g_rtl_eps, g_rtl_intfs,
    NULL, NULL, NULL, NULL, rtl_usb_attach, rtl_usb_detach, 0, NULL
};

static int usb_rtlsdr_init(void) {
    if (g_rtl_usb.initialized) return g_rtl_usb.dongle_connected;
    int r1 = sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
    sceUsbbdRegister(&g_rtl_driver);
    int r2 = sceUsbStart("RTL2832U_SDR_DRV", 0, 0);
    sceUsbActivate(RTL2832U_PID_2838);
    g_rtl_usb.initialized = 1;

    uint32_t st = sceUsbGetState();
    if ((st & PSP_USB_CONNECTION_ESTABLISHED) && g_rtl_usb.dongle_connected) {
        snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "RTL2832U+R820T LIVE");
        return 1;
    }
    if (r1 < 0 && r2 < 0)
        snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB-Bus gesperrt");
    else
        snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "Kein USB-Dongle (5V OTG?)");
    return 0;
}

static void usb_rtlsdr_set_freq(uint64_t freq_hz) {
    g_rtl_usb.center_freq = freq_hz;
    if (!g_rtl_usb.dongle_connected) return;
    uint32_t vco_min = 1770000;
    uint32_t freq_khz = (uint32_t)(freq_hz / 1000ULL);
    if (freq_khz == 0) return;
    uint8_t mix_div = 2, div_num = 0;
    while (mix_div <= 64) {
        if ((freq_khz * mix_div) >= vco_min) break;
        mix_div <<= 1; div_num++;
    }
    (void)div_num; (void)R820T_INIT_REGS[0];
}

static int usb_rtlsdr_read_iq(uint8_t *buf, int len) {
    if (!g_rtl_usb.initialized || !g_rtl_usb.dongle_connected) return -1;
    if (!(sceUsbGetState() & PSP_USB_CONNECTION_ESTABLISHED)) {
        g_rtl_usb.dongle_connected = 0;
        return -1;
    }
    struct UsbbdDeviceRequest req;
    memset(&req, 0, sizeof(req));
    req.endp = &g_rtl_eps[1];
    req.data = buf;
    req.size = len;
    if (sceUsbbdReqRecv(&req) < 0) return -1;
    return len;
}

static void usb_rtlsdr_shutdown(void) {
    if (!g_rtl_usb.initialized) return;
    sceUsbDeactivate(RTL2832U_PID_2838);
    sceUsbStop("RTL2832U_SDR_DRV", 0, 0);
    sceUsbbdUnregister(&g_rtl_driver);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    g_rtl_usb.initialized = 0;
    g_rtl_usb.dongle_connected = 0;
}

#endif
