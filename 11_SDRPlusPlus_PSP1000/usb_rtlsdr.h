#ifndef USB_RTLSDR_H
#define USB_RTLSDR_H

#include <pspkernel.h>
#include <pspusb.h>
#include <pspusbbus.h>
#include <pspiofilemgr.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

/* Unterstuetzte RTL-SDR Dongle VID/PIDs */
#define RTL_VID_REALTEK     0x0BDA
#define RTL_PID_2838        0x2838  /* RTL-SDR Blog V3/V4 & Generic */
#define RTL_PID_2832        0x2832  /* RTL2832U Standard */
#define RTL_VID_TERRATEC    0x0CCD
#define RTL_PID_NOXON       0x00D7
#define RTL_VID_DEXATEK     0x1D19
#define RTL_PID_DEXATEK     0x1101

/* Tuner I2C-Adressen & Typen */
typedef enum {
    TUNER_NONE = 0,
    TUNER_R820T,
    TUNER_R828D,    /* RTL-SDR Blog V4 */
    TUNER_E4000,
    TUNER_BRIDGE    /* ESP32-S3 / RP2040 USB-Host-Bridge */
} RtlTunerType;

static const char *TUNER_NAMES[] = { "Kein Tuner", "R820T2", "R828D (V4)", "E4000", "USB-Bridge" };

/* RTL2832U Register-Bloecke & Adressen */
#define BLK_DEMOD           0
#define BLK_USB             1
#define BLK_SYS             2
#define BLK_IIC             6

#define REG_USB_SYSCTL      0x2000
#define REG_USB_EPA_CTL     0x2148
#define REG_USB_EPA_MAXPKT  0x2158
#define REG_DEMOD_CTL       0x3000
#define REG_GPO             0x3001
#define REG_GPOE            0x3003
#define REG_GPD             0x3004
#define REG_DEMOD_CTL_1     0x300B

/* 64-Byte Cache-Line-aligned 2x 4KB Bulk-Ringpuffer fuer MIPS R4000 DMA */
#define RTL_BULK_BLK        4096
typedef struct {
    int initialized;
    int connected;
    int bridge_active;
    SceUID bridge_fd;
    RtlTunerType tuner;
    uint32_t sample_rate;
    uint64_t center_freq;
    int gain_tenth_db;      /* 0 .. 496 (0.0 .. 49.6 dB) */
    int bias_tee;           /* GPIO 0: 1 = 4.5V Antennenspeisung EIN */
    uint8_t bulk_ring[2][RTL_BULK_BLK] __attribute__((aligned(64)));
    int ring_rd_buf;
    int ring_rd_off;
    uint32_t bytes_accum;
    uint32_t last_tick_us;
    uint32_t kbps;
    int v4_upconv_active;
    char chip_info[44];
} RtlUsbDevice;

static RtlUsbDevice g_rtl_usb = {
    0, 0, 0, -1, TUNER_NONE, 250000, 100000000ULL, 280, 0,
    {{0}}, 0, RTL_BULK_BLK, 0, 0, 0, 0, "USB-RTL: Aus"
};

static const uint8_t R82XX_INIT[27] = {
    0x83, 0x32, 0x75, 0xC0, 0x40, 0xD6, 0x6C, 0xF5, 0x63,
    0x75, 0x68, 0x6C, 0x83, 0x80, 0x00, 0x0F, 0x00, 0xC0,
    0x30, 0x48, 0xCC, 0x60, 0x00, 0x54, 0xAE, 0x4A, 0xC0
};

/* R820T2 Gain-Stufen (in 0.1 dB) */
static const int R82XX_GAINS[15] = {
    0, 9, 14, 27, 37, 77, 87, 125, 144, 157, 166, 197, 207, 229, 254
};

static struct UsbEndpoint g_rtl_eps[2] = { { 0, 0, 0 }, { 1, 0, 0 } };
static struct UsbInterface g_rtl_intfs[1] = { { 0xFFFFFFFF, 0, 1 } };

/* Synchroner EP0-Control-Transfer (Vendor IN/OUT) */
static int rtl_ep0_ctrl(uint8_t req_type, uint16_t val, uint16_t idx, uint8_t *buf, uint16_t len) {
    if (!g_rtl_usb.connected) return -1;
    uint8_t setup_pkt[8 + 32] __attribute__((aligned(64)));
    setup_pkt[0] = req_type;
    setup_pkt[1] = 0x00;
    setup_pkt[2] = (uint8_t)(val & 0xFF);
    setup_pkt[3] = (uint8_t)(val >> 8);
    setup_pkt[4] = (uint8_t)(idx & 0xFF);
    setup_pkt[5] = (uint8_t)(idx >> 8);
    setup_pkt[6] = (uint8_t)(len & 0xFF);
    setup_pkt[7] = (uint8_t)(len >> 8);
    if (len > 0 && len <= 32 && !(req_type & 0x80)) memcpy(setup_pkt + 8, buf, len);
    sceKernelDcacheWritebackInvalidateRange(setup_pkt, 64);

    struct UsbbdDeviceRequest req;
    memset(&req, 0, sizeof(req));
    req.endp = &g_rtl_eps[0];
    req.data = setup_pkt;
    req.size = 8 + len;
    int r = (req_type & 0x80) ? sceUsbbdReqRecv(&req) : sceUsbbdReqSend(&req);
    if (r >= 0 && (req_type & 0x80) && len > 0 && len <= 32) {
        sceKernelDcacheWritebackInvalidateRange(setup_pkt, 64);
        memcpy(buf, setup_pkt + 8, len);
    }
    return r;
}

static int rtl_write_reg(uint8_t block, uint16_t addr, uint16_t val, uint8_t len) {
    uint8_t data[2] = { (uint8_t)(val & 0xFF), (uint8_t)(val >> 8) };
    if (len == 1) data[0] = (uint8_t)(val & 0xFF);
    else { data[0] = (uint8_t)(val >> 8); data[1] = (uint8_t)(val & 0xFF); }
    return rtl_ep0_ctrl(0x40, addr, ((uint16_t)block << 8) | 0x10, data, len);
}

static uint8_t rtl_read_reg(uint8_t block, uint16_t addr) {
    uint8_t data[1] = { 0 };
    rtl_ep0_ctrl(0xC0, addr, ((uint16_t)block << 8), data, 1);
    return data[0];
}

static void rtl_set_i2c_repeater(int on) {
    uint8_t v = rtl_read_reg(BLK_DEMOD, 0x01);
    rtl_write_reg(BLK_DEMOD, 0x01, on ? (v | 0x18) : (v & ~0x18), 1);
}

static int rtl_i2c_write(uint8_t i2c_addr, uint8_t reg, const uint8_t *vals, uint8_t len) {
    uint8_t buf[16];
    if (len > 15) len = 15;
    buf[0] = reg;
    memcpy(buf + 1, vals, len);
    return rtl_ep0_ctrl(0x40, i2c_addr, ((uint16_t)BLK_IIC << 8) | 0x10, buf, len + 1);
}

static uint8_t rtl_i2c_read_reg(uint8_t i2c_addr, uint8_t reg) {
    uint8_t r = reg, out = 0;
    rtl_ep0_ctrl(0x40, i2c_addr, ((uint16_t)BLK_IIC << 8) | 0x10, &r, 1);
    rtl_ep0_ctrl(0xC0, i2c_addr, ((uint16_t)BLK_IIC << 8), &out, 1);
    return out;
}

/* Erkennt R820T2 (0x34), R828D V4 (0x74) oder E4000 (0xC8) per I2C-Probe */
static RtlTunerType rtl_detect_tuner(void) {
    rtl_set_i2c_repeater(1);
    uint8_t id_r820 = rtl_i2c_read_reg(0x34, 0x00);
    uint8_t id_r828 = rtl_i2c_read_reg(0x74, 0x00);
    uint8_t id_e4k  = rtl_i2c_read_reg(0xC8, 0x02);
    rtl_set_i2c_repeater(0);
    if (id_r820 == 0x69 || id_r820 == 0x96) return TUNER_R820T;
    if (id_r828 == 0x69 || id_r828 == 0x96) return TUNER_R828D;
    if (id_e4k  == 0x40) return TUNER_E4000;
    return TUNER_R820T; /* Standard-Fallback fuer RTL2832U */
}

/* Initialisiert RTL2832U Baseband + R82xx Register */
static void rtl_hw_configure(void) {
    rtl_write_reg(BLK_USB, REG_USB_SYSCTL, 0x09, 1);
    rtl_write_reg(BLK_USB, REG_USB_EPA_MAXPKT, 0x0002, 2);
    rtl_write_reg(BLK_USB, REG_USB_EPA_CTL, 0x1002, 2);
    rtl_write_reg(BLK_SYS, REG_DEMOD_CTL_1, 0x22, 1);
    rtl_write_reg(BLK_SYS, REG_DEMOD_CTL, 0xE8, 1);
    /* USB Bulk FIFO Reset */
    rtl_write_reg(BLK_USB, REG_USB_EPA_CTL, 0x0210, 2);
    rtl_write_reg(BLK_USB, REG_USB_EPA_CTL, 0x0000, 2);

    g_rtl_usb.tuner = rtl_detect_tuner();
    uint8_t i2c_a = (g_rtl_usb.tuner == TUNER_R828D) ? 0x74 : 0x34;
    rtl_set_i2c_repeater(1);
    rtl_i2c_write(i2c_a, 0x05, R82XX_INIT, 27);
    rtl_set_i2c_repeater(0);
}

/* Bias-Tee auf GPIO 0 schalten (4.5V Speisung fuer aktive Antenne / LNA) */
static void usb_rtlsdr_set_bias_tee(int enable) {
    g_rtl_usb.bias_tee = enable ? 1 : 0;
    if (g_rtl_usb.connected) {
        uint8_t gpo = rtl_read_reg(BLK_SYS, REG_GPO);
        uint8_t gpd = rtl_read_reg(BLK_SYS, REG_GPD);
        uint8_t gpoe = rtl_read_reg(BLK_SYS, REG_GPOE);
        rtl_write_reg(BLK_SYS, REG_GPD, gpd & ~0x01, 1);
        rtl_write_reg(BLK_SYS, REG_GPOE, gpoe | 0x01, 1);
        rtl_write_reg(BLK_SYS, REG_GPO, enable ? (gpo | 0x01) : (gpo & ~0x01), 1);
    }
    if (g_rtl_usb.bridge_active && g_rtl_usb.bridge_fd >= 0) {
        uint8_t cmd[5] = { 0x0E, 0, 0, 0, (uint8_t)g_rtl_usb.bias_tee };
        sceIoWrite(g_rtl_usb.bridge_fd, cmd, 5);
    }
}

/* Tuner-Gain (0.0 .. 49.6 dB) setzen */
static void usb_rtlsdr_set_gain(int gain_tenth_db) {
    if (gain_tenth_db < 0) gain_tenth_db = 0;
    if (gain_tenth_db > 496) gain_tenth_db = 496;
    g_rtl_usb.gain_tenth_db = gain_tenth_db;
    if (g_rtl_usb.connected) {
        int idx = (gain_tenth_db * 14) / 496;
        uint8_t i2c_a = (g_rtl_usb.tuner == TUNER_R828D) ? 0x74 : 0x34;
        uint8_t lna_vga[2] = { (uint8_t)(idx & 0x0F), (uint8_t)(idx & 0x0F) };
        rtl_set_i2c_repeater(1);
        rtl_i2c_write(i2c_a, 0x05, &lna_vga[0], 1);
        rtl_i2c_write(i2c_a, 0x0C, &lna_vga[1], 1);
        rtl_set_i2c_repeater(0);
    }
    if (g_rtl_usb.bridge_active && g_rtl_usb.bridge_fd >= 0) {
        uint8_t cmd[5] = { 0x04, 0, 0, (uint8_t)(gain_tenth_db >> 8), (uint8_t)gain_tenth_db };
        sceIoWrite(g_rtl_usb.bridge_fd, cmd, 5);
    }
}

/* R820T2 / R828D PLL-Abstimmung + Bridge-Kommando */
static void usb_rtlsdr_set_freq(uint64_t freq_hz) {
    g_rtl_usb.center_freq = freq_hz;
    uint64_t tune_hz = freq_hz;
    /* RTL-SDR Blog V4 (R828D): Automatischer +28.8 MHz Upconverter fuer Kurzwelle (< 28.8 MHz) */
    if (g_rtl_usb.tuner == TUNER_R828D && freq_hz < 28800000ULL) {
        tune_hz = freq_hz + 28800000ULL;
        g_rtl_usb.v4_upconv_active = 1;
    } else {
        g_rtl_usb.v4_upconv_active = 0;
    }
    if (g_rtl_usb.connected) {
        if (g_rtl_usb.tuner == TUNER_R828D) {
            uint8_t gpio_v = rtl_read_reg(BLK_SYS, REG_GPO);
            rtl_write_reg(BLK_SYS, REG_GPO, g_rtl_usb.v4_upconv_active ? (gpio_v | 0x20) : (gpio_v & ~0x20), 1);
        }
        uint32_t vco_min = 1770000;
        uint32_t f_khz = (uint32_t)(tune_hz / 1000ULL);
        uint8_t mix_div = 2, div_num = 0;
        while (mix_div <= 64 && (f_khz * mix_div) < vco_min) { mix_div <<= 1; div_num++; }
        uint32_t vco_freq = f_khz * mix_div;
        uint32_t xtal_khz = 28800;
        uint8_t nint = (uint8_t)(vco_freq / (2 * xtal_khz));
        uint16_t sdm = (uint16_t)(((vco_freq % (2 * xtal_khz)) * 65536ULL) / (2 * xtal_khz));
        uint8_t pll[5] = { (uint8_t)(div_num << 5), nint, (uint8_t)(sdm & 0xFF), (uint8_t)(sdm >> 8), 0x00 };
        uint8_t i2c_a = (g_rtl_usb.tuner == TUNER_R828D) ? 0x74 : 0x34;
        rtl_set_i2c_repeater(1);
        rtl_i2c_write(i2c_a, 0x10, pll, 5);
        rtl_set_i2c_repeater(0);
    }
    if (g_rtl_usb.bridge_active && g_rtl_usb.bridge_fd >= 0) {
        uint32_t f32 = (uint32_t)freq_hz;
        uint8_t cmd[5] = { 0x01, (uint8_t)(f32 >> 24), (uint8_t)(f32 >> 16), (uint8_t)(f32 >> 8), (uint8_t)f32 };
        sceIoWrite(g_rtl_usb.bridge_fd, cmd, 5);
    }
}

static int rtl_usb_attach(int speed, void *a1, void *a2) {
    (void)speed; (void)a1; (void)a2;
    g_rtl_usb.connected = 1;
    rtl_hw_configure();
    snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB: %s LIVE", TUNER_NAMES[g_rtl_usb.tuner]);
    return 0;
}

static int rtl_usb_detach(int a1, void *a2, void *a3) {
    (void)a1; (void)a2; (void)a3;
    g_rtl_usb.connected = 0;
    snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB-RTL getrennt");
    return 0;
}

static struct UsbDriver g_rtl_driver = {
    "RTL2832U_SDR_DRV", 2, g_rtl_eps, g_rtl_intfs,
    NULL, NULL, NULL, NULL, rtl_usb_attach, rtl_usb_detach, 0, NULL
};

/* Startet USB-RTL2832U Treiber & prueft zusaetzlich auf ESP32/RP2040 USB-Host-Bridge (sio:) */
static int usb_rtlsdr_init(void) {
    if (!g_rtl_usb.initialized) {
        sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, 0);
        sceUsbbdRegister(&g_rtl_driver);
        sceUsbStart("RTL2832U_SDR_DRV", 0, 0);
        sceUsbActivate(RTL_PID_2838);
        g_rtl_usb.initialized = 1;
    }
    if ((sceUsbGetState() & PSP_USB_CONNECTION_ESTABLISHED) && g_rtl_usb.connected) {
        snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB: %s LIVE", TUNER_NAMES[g_rtl_usb.tuner]);
        return 1;
    }
    /* Pruefen, ob eine ESP32-S3 / RP2040 USB-Host-Bridge am Serial-Port (sio:) antwortet */
    if (g_rtl_usb.bridge_fd < 0) {
        g_rtl_usb.bridge_fd = sceIoOpen("sio:", PSP_O_RDWR | PSP_O_NBLOCK, 0);
    }
    if (g_rtl_usb.bridge_fd >= 0) {
        uint8_t ping[2] = { 0xAA, 0x55 }, pong[4] = {0};
        sceIoWrite(g_rtl_usb.bridge_fd, ping, 2);
        sceKernelDelayThread(15000);
        if (sceIoRead(g_rtl_usb.bridge_fd, pong, 4) >= 2 && pong[0] == 0x52 && pong[1] == 0x54) {
            g_rtl_usb.bridge_active = 1;
            g_rtl_usb.tuner = TUNER_BRIDGE;
            snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "ESP32/RP2040 Bridge LIVE");
            return 1;
        }
    }
    snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "Kein USB-Dongle/Bridge");
    return 0;
}

/* Cache-kohaerentes Lesen ueber 2x 4KB Bulk-Ringpuffer (kein Frame-Drop) */
static int usb_rtlsdr_read_iq(uint8_t *out_buf, int len) {
    if (!g_rtl_usb.initialized) return -1;
    if (g_rtl_usb.bridge_active && g_rtl_usb.bridge_fd >= 0) {
        int r = sceIoRead(g_rtl_usb.bridge_fd, out_buf, len);
        return (r == len) ? len : -1;
    }
    if (!g_rtl_usb.connected) return -1;
    if (g_rtl_usb.ring_rd_off + len > RTL_BULK_BLK) {
        int next_b = g_rtl_usb.ring_rd_buf ^ 1;
        sceKernelDcacheWritebackInvalidateRange(g_rtl_usb.bulk_ring[next_b], RTL_BULK_BLK);
        struct UsbbdDeviceRequest req;
        memset(&req, 0, sizeof(req));
        req.endp = &g_rtl_eps[1];
        req.data = g_rtl_usb.bulk_ring[next_b];
        req.size = RTL_BULK_BLK;
        if (sceUsbbdReqRecv(&req) < 0) return -1;
        sceKernelDcacheWritebackInvalidateRange(g_rtl_usb.bulk_ring[next_b], RTL_BULK_BLK);
        g_rtl_usb.ring_rd_buf = next_b;
        g_rtl_usb.ring_rd_off = 0;
    }
    memcpy(out_buf, &g_rtl_usb.bulk_ring[g_rtl_usb.ring_rd_buf][g_rtl_usb.ring_rd_off], len);
    g_rtl_usb.ring_rd_off += len;
    g_rtl_usb.bytes_accum += (uint32_t)len;
    uint32_t now_us = sceKernelGetSystemTimeLow();
    if (g_rtl_usb.last_tick_us == 0) g_rtl_usb.last_tick_us = now_us;
    else if ((uint32_t)(now_us - g_rtl_usb.last_tick_us) >= 1000000U) {
        g_rtl_usb.kbps = g_rtl_usb.bytes_accum / 1024U;
        g_rtl_usb.bytes_accum = 0;
        g_rtl_usb.last_tick_us = now_us;
        snprintf(g_rtl_usb.chip_info, sizeof(g_rtl_usb.chip_info), "USB:%s %uKB/s%s",
                 TUNER_NAMES[g_rtl_usb.tuner], g_rtl_usb.kbps, g_rtl_usb.v4_upconv_active ? " +UP" : "");
    }
    return len;
}

static void usb_rtlsdr_shutdown(void) {
    if (g_rtl_usb.bridge_fd >= 0) { sceIoClose(g_rtl_usb.bridge_fd); g_rtl_usb.bridge_fd = -1; }
    g_rtl_usb.bridge_active = 0;
    if (!g_rtl_usb.initialized) return;
    sceUsbDeactivate(RTL_PID_2838);
    sceUsbStop("RTL2832U_SDR_DRV", 0, 0);
    sceUsbbdUnregister(&g_rtl_driver);
    sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, 0);
    g_rtl_usb.initialized = 0;
    g_rtl_usb.connected = 0;
}

#endif
