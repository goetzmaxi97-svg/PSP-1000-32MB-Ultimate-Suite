#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspvfpu.h>
#include <psprtc.h>
#include <pspctrl.h>
#include <psppower.h>
#include <psputility.h>
#include <pspwlan.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include "earth_xml.h"
#include "offline_db.h"

PSP_MODULE_INFO("EarthAndroidM3", 0, 29, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static volatile int g_exit = 0;
static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_exit = 1; return 0; }
static int cb_thread(SceSize a, void *p) { (void)a; (void)p; int id = sceKernelCreateCallback("ExitCB", exit_cb, NULL); sceKernelRegisterExitCallback(id); sceKernelSleepThreadCB(); return 0; }

static unsigned int __attribute__((aligned(16))) g_gu_list[65536];

static uint16_t *g_world_tiles[32] = { NULL };
static float g_world_center[32][3];
static int g_has_hd_world = 0;

typedef struct { uint32_t key; uint32_t pad; uint64_t offset; } PakEntry;
static SceUID g_pak_fd = -1;
static PakEntry *g_pak_index = NULL;
static uint32_t g_pak_count = 0;

#define LRU_SLOTS 24
typedef struct { uint32_t key; uint32_t stamp; uint16_t *tex; } LruSlot;
static LruSlot g_lru[LRU_SLOTS];
static uint32_t g_lru_clock = 1;
static int g_tiles_loaded_tick = 0;

/* Offline-Vektoren (Autobahnen, Fluesse, Grenzen) & GPX-Track */
#define MAX_VEC_POLYS 24
#define MAX_VEC_PTS   32
typedef struct { uint16_t ptype; uint16_t count; float lon[MAX_VEC_PTS]; float lat[MAX_VEC_PTS]; } VecPoly;
static VecPoly g_vecs[MAX_VEC_POLYS];
static int g_vec_count = 0;

#define MAX_GPX_PTS 256
static float g_gpx_lon[MAX_GPX_PTS];
static float g_gpx_lat[MAX_GPX_PTS];
static int g_gpx_count = 0;
static char __attribute__((unused)) g_gpx_name[48] = "haiming_inn_runde.gpx";

typedef struct { float u, v; uint32_t color; float x, y, z; } EarthVertex;
typedef struct { uint32_t color; float x, y, z; } LineVertex;

#define SEC_C 12
#define SEC_R 12
#define V_PER_SEC (SEC_R * SEC_C * 6)
static EarthVertex __attribute__((aligned(16))) g_world_verts[32][V_PER_SEC];

static int g_cfg_preset    = 1;
static int g_cfg_sun       = 1;
static int g_cfg_rtc       = 1;
static int g_cfg_relief    = 1;
static int g_cfg_atmo      = 1;
static int g_cfg_labels    = 1;
static int g_cfg_vectors   = 1;
static int g_cfg_gpx       = 1;
static int g_cfg_grid      = 0;
static int g_cfg_dms       = 1;
static int g_cfg_sidebar   = 0;
static int g_cfg_clouds    = 1;
static int g_cfg_lights    = 1;
static int g_cfg_buildings = 1;
static int g_cfg_micro     = 1;
static int g_cfg_camspeed  = 1; /* 0=Sanft, 1=Normal, 2=Schnell */
static int g_cfg_tab       = 0; /* 0=Grafik, 1=Ebenen, 2=System */
static int g_cfg_saved_msg = 0;
static int g_flight_sim    = 0;
static float g_flight_hdg  = 0.0f;   /* Kurs in Grad (0=Nord, 90=Ost, 180=Sued, 270=West) */
static float g_flight_spd  = 320.0f; /* Geschwindigkeit in Knoten (kt) */
static int g_sun_timelapse = 0;      /* 24h Sonnen-Zeitraffer Modus */
static float g_aurora_time = 0.0f;

/* Material-3 Android App (v10.x) State */
static int   g_m3_sheet_mode   = 0;     /* 0=Kompakt, 1=Orts-Infokarte, 2=Projekte, 3=Entdecken/Tools */
static int   g_m3_layers_open  = 0;     /* 1=Kartenstil & Ebenen Bottom-Sheet offen */
static int   g_m3_account_open = 0;     /* 1=Kontomenue / Einstellungen offen */
static int   g_m3_style_preset = 1;     /* 0=Uebersichtlich, 1=Erkunden, 2=Alles, 3=Benutzerdefiniert */
static int   g_m3_imperial     = 0;     /* 0=Metrisch (m/km), 1=Imperial (ft/mi) */
static int   g_m3_pegman_mode  = 0;     /* 1=Blaue Fotosphaeren aktiv */
static int   g_m3_streetview   = 0;     /* 1=360-Grad Panorama Vollbildmodus */
static float g_m3_sv_yaw       = 0.0f;  /* Blickrichtung im 360-Panorama */
static int   g_m3_timelapse_ui = 0;     /* 1=Historischer Zeitstrahl (1984-2026) */
static int   g_m3_year         = 2026;
static int   g_m3_selected_idx = 0;     /* Aktiver Ort fuer Orts-Infokarte */
static int   g_m3_sheet_cur    = 0;
static float g_cam_heading     = 0.0f;  /* Kompasskurs 0-360 Grad */

/* Multi-Punkt Lineal & Auto-Polygon Flaechenmesser */
#define MAX_MEAS_PTS 16
static float g_meas_lon[MAX_MEAS_PTS];
static float g_meas_lat[MAX_MEAS_PTS];
static int   g_meas_count      = 0;
static int   g_meas_closed     = 0;
static int   g_meas_active     = 0;

/* Projekte & KML (<LookAt>) + Praesentations-Diashow */
#define MAX_PROJ_PINS 16
typedef struct {
    char name[32];
    float lat, lon, dist, heading, tilt;
    int elev_m;
} M3ProjectPin;
static M3ProjectPin g_proj_pins[MAX_PROJ_PINS];
static int g_proj_count        = 0;
static int g_proj_slide_mode   = 0;
static int g_proj_slide_idx    = 0;

static void m3_apply_style_preset(int preset) {
    g_m3_style_preset = preset & 3;
    if (g_m3_style_preset == 0) { /* Uebersichtlich */
        g_cfg_labels = 0; g_cfg_vectors = 0; g_cfg_buildings = 0; g_cfg_gpx = 0; g_cfg_grid = 0;
    } else if (g_m3_style_preset == 1) { /* Erkunden */
        g_cfg_labels = 1; g_cfg_vectors = 1; g_cfg_buildings = 1; g_cfg_gpx = 0; g_cfg_grid = 0;
    } else if (g_m3_style_preset == 2) { /* Alles */
        g_cfg_labels = 1; g_cfg_vectors = 1; g_cfg_buildings = 1; g_cfg_gpx = 1; g_cfg_clouds = 1;
    }
}

static void m3_save_project_kml(void) {
    SceUID fd = sceIoOpen("ms0:/EARTH/projekt_m3.kml", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) fd = sceIoOpen("projekt_m3.kml", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        const char *hdr = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<kml xmlns=\"http://opengis.net\">\n<Document><name>PSP Earth Android M3 Projekt</name>\n";
        sceIoWrite(fd, hdr, strlen(hdr));
        for (int i = 0; i < g_proj_count; ++i) {
            char buf[384];
            int n = snprintf(buf, sizeof(buf),
                "<Placemark><name>%s</name><LookAt><longitude>%.5f</longitude><latitude>%.5f</latitude><altitude>%d</altitude><heading>%.1f</heading><tilt>%.1f</tilt><range>%.0f</range></LookAt><Point><coordinates>%.5f,%.5f,%d</coordinates></Point></Placemark>\n",
                g_proj_pins[i].name, g_proj_pins[i].lon, g_proj_pins[i].lat, g_proj_pins[i].elev_m,
                g_proj_pins[i].heading, g_proj_pins[i].tilt, (g_proj_pins[i].dist - 1.0f) * 6371000.0f,
                g_proj_pins[i].lon, g_proj_pins[i].lat, g_proj_pins[i].elev_m);
            if (n > 0) sceIoWrite(fd, buf, (size_t)n);
        }
        const char *ftr = "</Document></kml>\n";
        sceIoWrite(fd, ftr, strlen(ftr));
        sceIoClose(fd);
    }
}

static void m3_capture_view_pin(const char *title, float lat, float lon, float dist, float hdg, float tilt, int elev) {
    if (g_proj_count >= MAX_PROJ_PINS) return;
    snprintf(g_proj_pins[g_proj_count].name, 32, "%s", title);
    g_proj_pins[g_proj_count].lat = lat;
    g_proj_pins[g_proj_count].lon = lon;
    g_proj_pins[g_proj_count].dist = dist;
    g_proj_pins[g_proj_count].heading = hdg;
    g_proj_pins[g_proj_count].tilt = tilt;
    g_proj_pins[g_proj_count].elev_m = elev;
    g_proj_count++;
    m3_save_project_kml();
}

static float m3_calc_polygon_area_km2(void) {
    if (g_meas_count < 3) return 0.0f;
    double area = 0.0;
    for (int i = 0; i < g_meas_count; ++i) {
        int j = (i + 1) % g_meas_count;
        double x1 = (double)g_meas_lon[i] * 111.32 * cos((double)g_meas_lat[i] * 0.01745329);
        double y1 = (double)g_meas_lat[i] * 110.57;
        double x2 = (double)g_meas_lon[j] * 111.32 * cos((double)g_meas_lat[j] * 0.01745329);
        double y2 = (double)g_meas_lat[j] * 110.57;
        area += (x1 * y2 - x2 * y1);
    }
    if (area < 0.0) area = -area;
    return (float)(area * 0.5);
}

static void save_settings_cfg(void) {
    SceUID fd = sceIoOpen("ms0:/EARTH/settings.cfg", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) {
        int vals[16] = {
            g_cfg_preset, g_cfg_sun, g_cfg_rtc, g_cfg_relief,
            g_cfg_atmo, g_cfg_labels, g_cfg_vectors, g_cfg_gpx,
            g_cfg_grid, g_cfg_dms, g_cfg_sidebar, g_cfg_clouds,
            g_cfg_lights, g_cfg_buildings, g_cfg_micro, g_cfg_camspeed
        };
        sceIoWrite(fd, vals, sizeof(vals));
        sceIoClose(fd);
        g_cfg_saved_msg = 90;
    }
}

static void load_settings_cfg(void) {
    SceUID fd = sceIoOpen("ms0:/EARTH/settings.cfg", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        int vals[16];
        if (sceIoRead(fd, vals, sizeof(vals)) == (int)sizeof(vals)) {
            g_cfg_preset = vals[0]; g_cfg_sun = vals[1]; g_cfg_rtc = vals[2]; g_cfg_relief = vals[3];
            g_cfg_atmo = vals[4]; g_cfg_labels = vals[5]; g_cfg_vectors = vals[6]; g_cfg_gpx = vals[7];
            g_cfg_grid = vals[8]; g_cfg_dms = vals[9]; g_cfg_sidebar = vals[10]; g_cfg_clouds = vals[11];
            g_cfg_lights = vals[12]; g_cfg_buildings = vals[13]; g_cfg_micro = vals[14]; g_cfg_camspeed = vals[15];
        }
        sceIoClose(fd);
    }
}
static float g_sun_vec[3]  = { 0.0f, 0.22f, 0.97f };
static float g_cam_pos[3]  = { 0.0f, 0.0f, 2.45f };
static uint16_t *g_micro_tex = NULL; /* 128x128 RGBA4444 Swizzled */
static uint16_t *g_cloud_tex = NULL; /* 256x128 RGBA4444 Swizzled */
static float g_cloud_drift   = 0.0f;
static float g_water_phase   = 0.0f;
static uint16_t *g_micro_m1  = NULL; /* 128x128 Mipmap Level 1 */
static uint16_t *g_lights_tex = NULL; /* 1024x512 NASA Night City Lights (1 MB) */

static void load_offline_vectors_and_gpx(void) {
    SceUID fd = sceIoOpen("ms0:/EARTH/offline_vectors.bin", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        uint32_t hdr[3] = {0};
        if (sceIoRead(fd, hdr, 12) == 12 && hdr[0] == 0x43455650u) {
            int cnt = (int)hdr[1];
            if (cnt > MAX_VEC_POLYS) cnt = MAX_VEC_POLYS;
            for (int i = 0; i != cnt; ++i) {
                uint16_t meta[2] = {0};
                if (sceIoRead(fd, meta, 4) != 4) break;
                g_vecs[i].ptype = meta[0];
                int pc = meta[1];
                g_vecs[i].count = (uint16_t)((pc > MAX_VEC_PTS) ? MAX_VEC_PTS : pc);
                for (int k = 0; k != pc; ++k) {
                    float pt[2];
                    if (sceIoRead(fd, pt, 8) != 8) break;
                    if (k < MAX_VEC_PTS) { g_vecs[i].lon[k] = pt[0]; g_vecs[i].lat[k] = pt[1]; }
                }
                g_vec_count++;
            }
        }
        sceIoClose(fd);
    }

    SceUID gfd = sceIoOpen("ms0:/EARTH/haiming_inn_runde.gpx", PSP_O_RDONLY, 0);
    if (gfd >= 0) {
        static char gbuf[8192];
        int rd = sceIoRead(gfd, gbuf, sizeof(gbuf) - 1);
        sceIoClose(gfd);
        if (rd > 0) {
            gbuf[rd] = 0;
            const char *p = gbuf;
            while ((p = strstr(p, "<trkpt")) != NULL && g_gpx_count < MAX_GPX_PTS) {
                const char *la = strstr(p, "lat=\"");
                const char *lo = strstr(p, "lon=\"");
                if (la && lo) {
                    g_gpx_lat[g_gpx_count] = strtof(la + 5, NULL);
                    g_gpx_lon[g_gpx_count] = strtof(lo + 5, NULL);
                    g_gpx_count++;
                }
                p += 6;
            }
        }
    }
}

static void init_offline_pak(void) {
    for (int i = 0; i != LRU_SLOTS; ++i) {
        g_lru[i].key = 0xFFFFFFFFu;
        g_lru[i].stamp = 0;
        g_lru[i].tex = (uint16_t *)memalign(16, 256 * 256 * 2);
    }
    g_pak_fd = sceIoOpen("ms0:/EARTH/offline_world.pak", PSP_O_RDONLY, 0);
    if (g_pak_fd < 0) return;
    uint32_t hdr[4] = {0};
    if (sceIoRead(g_pak_fd, hdr, 16) != 16 || hdr[0] != 0x4B505350u) { sceIoClose(g_pak_fd); g_pak_fd = -1; return; }
    g_pak_count = hdr[2];
    if (g_pak_count == 0 || g_pak_count > 65536) { sceIoClose(g_pak_fd); g_pak_fd = -1; return; }
    size_t idx_bytes = (size_t)g_pak_count * sizeof(PakEntry);
    g_pak_index = (PakEntry *)memalign(16, idx_bytes);
    if (!g_pak_index || sceIoRead(g_pak_fd, g_pak_index, idx_bytes) != (int)idx_bytes) {
        if (g_micro_tex) free(g_micro_tex);
    if (g_micro_m1) free(g_micro_m1);
    if (g_lights_tex) free(g_lights_tex);
    if (g_cloud_tex) free(g_cloud_tex);
    if (g_pak_index) free(g_pak_index);
        g_pak_index = NULL; sceIoClose(g_pak_fd); g_pak_fd = -1;
    }
}

static int find_pak_offset(uint32_t key, uint64_t *out_off) {
    if (!g_pak_index || g_pak_count == 0) return 0;
    int lo = 0, hi = (int)g_pak_count - 1;
    while (lo <= hi) {
        int mid = lo + ((hi - lo) >> 1);
        uint32_t mk = g_pak_index[mid].key;
        if (mk == key) { *out_off = g_pak_index[mid].offset; return 1; }
        if (mk < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return 0;
}

static uint16_t *stream_tile_256(int z, int x, int y) {
    if (g_pak_fd < 0) return NULL;
    uint32_t key = ((uint32_t)z << 28) | ((uint32_t)x << 14) | (uint32_t)y;
    int oldest = 0; uint32_t min_st = 0xFFFFFFFFu;
    for (int i = 0; i != LRU_SLOTS; ++i) {
        if (g_lru[i].key == key) { g_lru[i].stamp = ++g_lru_clock; return g_lru[i].tex; }
        if (g_lru[i].stamp < min_st) { min_st = g_lru[i].stamp; oldest = i; }
    }
    if (g_tiles_loaded_tick >= 2) return NULL;
    uint64_t off = 0;
    if (!find_pak_offset(key, &off) || !g_lru[oldest].tex) return NULL;
    sceIoLseek(g_pak_fd, (SceOff)off, PSP_SEEK_SET);
    if (sceIoRead(g_pak_fd, g_lru[oldest].tex, 131072) != 131072) return NULL;
    sceKernelDcacheWritebackRange(g_lru[oldest].tex, 131072);
    g_lru[oldest].key = key; g_lru[oldest].stamp = ++g_lru_clock; g_tiles_loaded_tick++;
    return g_lru[oldest].tex;
}

static void swizzle_16(uint16_t *dst, const uint16_t *src, int w, int h) {
    int rb = (w * 2) / 16;
    for (int y = 0; y != h; ++y)
        for (int x = 0; x != w; ++x)
            dst[(((y / 8) * rb + (x * 2) / 16) * 128 + (y % 8) * 16 + ((x * 2) % 16)) / 2] = src[y * w + x];
}

static void paint_city_cluster(uint16_t *buf, int w, int h, float lon, float lat, float rad_deg, int intensity) {
    int cx = (int)(((lon + 180.0f) / 360.0f) * (float)w);
    int cy = (int)(((90.0f - lat) / 180.0f) * (float)h);
    int r_px = (int)((rad_deg / 360.0f) * (float)w);
    if (r_px < 2) r_px = 2;
    for (int dy = -r_px; dy <= r_px; ++dy) {
        int py = cy + dy;
        if (py < 0 || py >= h) continue;
        for (int dx = -r_px; dx <= r_px; ++dx) {
            int px = (cx + dx + w) % w;
            float d2 = (float)(dx*dx + dy*dy) / (float)(r_px*r_px);
            if (d2 > 1.0f) continue;
            float falloff = (1.0f - d2) * (1.0f - d2);
            float sparkle = 0.65f + 0.35f * sinf((float)(px * 19 + py * 37));
            int a = (int)((float)intensity * falloff * sparkle);
            if (a > 15) a = 15;
            uint16_t old = buf[py * w + px];
            int oa = (old >> 12) & 0xF;
            if (a > oa) {
                /* Warmes Gold-Orange (R=15, G=12, B=5) in RGBA4444 */
                buf[py * w + px] = (uint16_t)(((uint16_t)a << 12) | (0x5u << 8) | (0xCu << 4) | 0xFu);
            }
        }
    }
}

static void build_nextgen_textures(void) {
    /* 1. 256x256 Mikro-Terrain-Textur + 128x128 Hardware-Mipmap */
    uint16_t *m_lin = (uint16_t *)memalign(16, 256 * 256 * 2);
    g_micro_tex = (uint16_t *)memalign(16, 256 * 256 * 2);
    g_micro_m1  = (uint16_t *)memalign(16, 128 * 128 * 2);
    if (m_lin && g_micro_tex && g_micro_m1) {
        for (int y = 0; y != 256; ++y) {
            for (int x = 0; x != 256; ++x) {
                float fx = (float)x * 0.19635f, fy = (float)y * 0.19635f;
                float n = sinf(fx * 2.0f) * cosf(fy * 2.0f) + 0.5f * sinf((fx + fy) * 4.0f) + 0.25f * cosf((fx - fy) * 8.0f);
                int lum = 11 + (int)(n * 2.4f);
                if (lum < 6) lum = 6;
                if (lum > 15) lum = 15;
                m_lin[y * 256 + x] = (uint16_t)((0x3u << 12) | ((uint16_t)lum << 8) | ((uint16_t)lum << 4) | (uint16_t)lum);
            }
        }
        swizzle_16(g_micro_tex, m_lin, 256, 256);
        uint16_t *m1_lin = (uint16_t *)memalign(16, 128 * 128 * 2);
        if (m1_lin) {
            for (int y = 0; y != 128; ++y)
                for (int x = 0; x != 128; ++x)
                    m1_lin[y * 128 + x] = m_lin[(y * 2) * 256 + (x * 2)];
            swizzle_16(g_micro_m1, m1_lin, 128, 128);
            free(m1_lin);
        }
    }
    if (m_lin) free(m_lin);

    /* 2. 1024x512 NASA Black Marble Night City Lights (1 MB RGBA4444) */
    uint16_t *l_lin = (uint16_t *)memalign(16, 1024 * 512 * 2);
    g_lights_tex = (uint16_t *)memalign(16, 1024 * 512 * 2);
    if (l_lin && g_lights_tex) {
        memset(l_lin, 0, 1024 * 512 * 2);
        static const float CITIES[][4] = {
            { 11.58f, 48.14f, 2.2f, 15.0f }, /* Muenchen & Oberbayern */
            { 12.83f, 48.21f, 1.4f, 13.0f }, /* Inntal / Haiming / Burghausen / Salzburg */
            { 16.37f, 48.21f, 2.4f, 15.0f }, /* Wien & Donautal */
            {  7.00f, 51.45f, 3.2f, 15.0f }, /* Rhein-Ruhr / Koeln / Frankfurt */
            { 13.40f, 52.52f, 2.6f, 15.0f }, /* Berlin */
            {  9.99f, 53.55f, 2.0f, 14.0f }, /* Hamburg */
            {  2.35f, 48.86f, 2.8f, 15.0f }, /* Paris */
            { -0.13f, 51.51f, 2.8f, 15.0f }, /* London */
            {  9.19f, 45.46f, 3.0f, 15.0f }, /* Mailand & Po-Ebene */
            { 12.50f, 41.90f, 2.2f, 14.0f }, /* Rom */
            { -3.70f, 40.42f, 2.2f, 14.0f }, /* Madrid */
            { 28.98f, 41.01f, 2.5f, 15.0f }, /* Istanbul */
            { 37.62f, 55.75f, 3.2f, 15.0f }, /* Moskau */
            { 31.24f, 30.04f, 2.8f, 15.0f }, /* Kairo & Nil-Delta */
            { 55.27f, 25.20f, 2.4f, 15.0f }, /* Dubai & Persischer Golf */
            { 77.21f, 28.61f, 3.8f, 15.0f }, /* Delhi & Ganges-Ebene */
            { 72.88f, 19.08f, 2.6f, 14.0f }, /* Mumbai */
            {116.41f, 39.90f, 3.6f, 15.0f }, /* Peking */
            {121.47f, 31.23f, 3.6f, 15.0f }, /* Shanghai */
            {114.17f, 22.32f, 2.8f, 15.0f }, /* Hongkong / Pearl River */
            {126.98f, 37.57f, 2.4f, 15.0f }, /* Seoul */
            {139.69f, 35.69f, 3.2f, 15.0f }, /* Tokio */
            {-74.01f, 40.71f, 4.2f, 15.0f }, /* New York / BosWash */
            {-87.63f, 41.88f, 3.4f, 14.0f }, /* Chicago / Great Lakes */
            {-118.24f,34.05f, 3.2f, 15.0f }, /* Los Angeles */
            {-122.42f,37.77f, 2.4f, 14.0f }, /* San Francisco */
            {-99.13f, 19.43f, 2.6f, 14.0f }, /* Mexiko-Stadt */
            {-46.63f,-23.55f, 3.0f, 15.0f }, /* Sao Paulo / Rio */
            {151.21f,-33.87f, 2.2f, 14.0f }  /* Sydney */
        };
        for (int i = 0; i != 29; ++i) {
            paint_city_cluster(l_lin, 1024, 512, CITIES[i][0], CITIES[i][1], CITIES[i][2], (int)CITIES[i][3]);
        }
        swizzle_16(g_lights_tex, l_lin, 1024, 512);
    }
    if (l_lin) free(l_lin);

    uint16_t *c_lin = (uint16_t *)memalign(16, 256 * 128 * 2);
    g_cloud_tex = (uint16_t *)memalign(16, 256 * 128 * 2);
    if (c_lin && g_cloud_tex) {
        for (int y = 0; y != 128; ++y) {
            float lat = 1.5708f - ((float)y / 127.0f) * 3.14159f;
            float jet = 0.75f + 0.25f * cosf(lat * 3.0f);
            for (int x = 0; x != 256; ++x) {
                float lon = ((float)x / 256.0f) * 6.28318f;
                float swirl = sinf(lon * 3.0f + sinf(lat * 4.0f) * 1.4f) * cosf(lat * 5.0f + cosf(lon * 2.0f));
                float fine  = 0.5f * sinf(lon * 9.0f - lat * 7.0f) + 0.25f * cosf(lon * 17.0f + lat * 13.0f);
                float d = (swirl + fine) * jet;
                int a = (d > 0.12f) ? (int)((d - 0.12f) * 14.0f) : 0;
                if (a > 11) a = 11;
                c_lin[y * 256 + x] = (uint16_t)(((uint16_t)a << 12) | 0x0FFFu);
            }
        }
        swizzle_16(g_cloud_tex, c_lin, 256, 128);
    }
    if (c_lin) free(c_lin);
    sceKernelDcacheWritebackRange(g_world_verts, sizeof(g_world_verts));
}

static void load_orbit_base(void) {
    size_t tsz = 512 * 512 * 2;
    uint16_t *tmp = (uint16_t *)memalign(16, tsz);
    if (!tmp) return;
    SceUID fd = sceIoOpen("ms0:/EARTH/hd_globe.bin", PSP_O_RDONLY, 0);
    if (fd >= 0) {
        int ok = 0;
        for (int i = 0; i != 32; ++i) {
            g_world_tiles[i] = (uint16_t *)memalign(16, tsz);
            if (!g_world_tiles[i]) break;
            if (sceIoRead(fd, tmp, tsz) == (int)tsz) { swizzle_16(g_world_tiles[i], tmp, 512, 512); ok++; }
        }
        sceIoClose(fd);
        if (ok == 32) g_has_hd_world = 1;
    }
    free(tmp);
    sceKernelDcacheWritebackInvalidateAll();
}

static inline void vfpu_sincosf_fast(float rad, float *s_out, float *c_out) {
    float turns = rad * 0.636619772f;
    __asm__ volatile (
        "mtv %2, S000\n\t"
        "vrot.p C010, S000, [s, c]\n\t"
        "mfv %0, S010\n\t"
        "mfv %1, S011\n\t"
        : "=r"(*s_out), "=r"(*c_out)
        : "r"(turns)
    );
}

static void lonlat_to_xyz(float lon, float lat, float r, float *ox, float *oy, float *oz) {
    float rlon = lon * (M_PI / 180.0f), rlat = lat * (M_PI / 180.0f);
    float sla, cla, slo, clo;
    vfpu_sincosf_fast(rlat, &sla, &cla);
    vfpu_sincosf_fast(rlon, &slo, &clo);
    float rcl = r * cla;
    *ox = rcl * slo;
    *oy = r * sla;
    *oz = rcl * clo;
}

static float get_relief_r(float lon, float lat) {
    if (!g_cfg_relief) return 1.0f;
    float alps  = expf(-((lon - 11.2f)*(lon - 11.2f)/22.0f + (lat - 46.6f)*(lat - 46.6f)/4.2f)) * 0.011f;
    float watz  = expf(-((lon - 12.92f)*(lon - 12.92f)/0.08f + (lat - 47.55f)*(lat - 47.55f)/0.05f)) * 0.0045f;
    float zugsp = expf(-((lon - 10.98f)*(lon - 10.98f)/0.09f + (lat - 47.42f)*(lat - 47.42f)/0.05f)) * 0.0050f;
    float ridge = (sinf(lon * 14.0f) * cosf(lat * 16.0f)) * 0.0014f * expf(-((lon - 11.5f)*(lon - 11.5f)/30.0f + (lat - 46.8f)*(lat - 46.8f)/5.0f));
    float hima  = expf(-((lon - 86.5f)*(lon - 86.5f)/130.0f + (lat - 32.5f)*(lat - 32.5f)/20.0f)) * 0.017f;
    float andes = expf(-((lon + 69.5f)*(lon + 69.5f)/28.0f + (lat + 21.0f)*(lat + 21.0f)/240.0f)) * 0.010f;
    return 1.0f + alps + watz + zugsp + ridge + hima + andes;
}

static int estimate_elev_m(float lon, float lat) {
    float h = (get_relief_r(lon, lat) - 1.0f) * 280000.0f;
    if (h < 340.0f && lon > 11.5f && lon < 13.6f && lat > 47.7f && lat < 48.5f) return 420;
    return (int)h;
}

static uint32_t eval_bright_light(float nx, float ny, float nz, float sx, float sy, float sz, float boost) {
    if (!g_cfg_sun) {
        return 0xFFFFFFFFu;
    }
    float ndotl = nx * sx + ny * sy + nz * sz;
    if (ndotl > -0.05f) {
        float lit = 0.86f + 0.22f * ndotl * boost;
        if (lit > 1.0f) lit = 1.0f;
        uint8_t lv = (uint8_t)(lit * 255.0f);
        return 0xFF000000u | ((uint32_t)lv << 16) | ((uint32_t)lv << 8) | (uint32_t)lv;
    } else if (ndotl > -0.28f) {
        float t = (ndotl + 0.28f) / 0.23f;
        uint8_t cr = (uint8_t)(168.0f + t * 65.0f);
        uint8_t cg = (uint8_t)(160.0f + t * 65.0f);
        uint8_t cb = (uint8_t)(172.0f + t * 60.0f);
        return 0xFF000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
    }
    return 0xFFA49A92u;
}

static void rebuild_globe_mesh(float sun_deg) {
    float srad = sun_deg * (M_PI / 180.0f);
    float sx = sinf(srad), sy = 0.22f, sz = cosf(srad);
    float slen = sqrtf(sx*sx + sy*sy + sz*sz);
    sx /= slen; sy /= slen; sz /= slen;
    g_sun_vec[0] = sx; g_sun_vec[1] = sy; g_sun_vec[2] = sz;
    float boost = (g_cfg_preset == 2) ? 1.15f : ((g_cfg_preset == 1) ? 1.05f : 1.0f);

    for (int ty = 0; ty != 4; ++ty) {
        float slat0 = 90.0f - (float)ty * 45.0f, slat1 = 90.0f - (float)(ty + 1) * 45.0f;
        for (int tx = 0; tx != 8; ++tx) {
            int sidx = ty * 8 + tx;
            float slon0 = -180.0f + (float)tx * 45.0f, slon1 = -180.0f + (float)(tx + 1) * 45.0f;
            lonlat_to_xyz((slon0 + slon1) * 0.5f, (slat0 + slat1) * 0.5f, 1.0f,
                          &g_world_center[sidx][0], &g_world_center[sidx][1], &g_world_center[sidx][2]);
            int idx = 0;
            for (int r = 0; r != SEC_R; ++r) {
                float lat0 = slat0 + ((float)r / SEC_R) * (slat1 - slat0), lat1 = slat0 + ((float)(r + 1) / SEC_R) * (slat1 - slat0);
                float v0 = (float)r / SEC_R, v1 = (float)(r + 1) / SEC_R;
                for (int c = 0; c != SEC_C; ++c) {
                    float lon0 = slon0 + ((float)c / SEC_C) * (slon1 - slon0), lon1 = slon0 + ((float)(c + 1) / SEC_C) * (slon1 - slon0);
                    float u0 = (float)c / SEC_C, u1 = (float)(c + 1) / SEC_C;
                    float lons[4] = { lon0, lon1, lon0, lon1 }, lats[4] = { lat0, lat0, lat1, lat1 };
                    float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                    EarthVertex q[4];
                    for (int k = 0; k != 4; ++k) {
                        float nx, ny, nz, rad = get_relief_r(lons[k], lats[k]);
                        lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                        q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                        q[k].u = us[k]; q[k].v = vs[k];
                        q[k].color = eval_bright_light(nx, ny, nz, sx, sy, sz, boost);
                    }
                    g_world_verts[sidx][idx]=q[0]; g_world_verts[sidx][idx+1]=q[2]; g_world_verts[sidx][idx+2]=q[1];
                    g_world_verts[sidx][idx+3]=q[1]; g_world_verts[sidx][idx+4]=q[2]; g_world_verts[sidx][idx+5]=q[3];
                    idx += 6;
                }
            }
        }
    }
    sceKernelDcacheWritebackInvalidateAll();
}

/* Extrudierte 3D-Gebaeudebloecke & Wahrzeichen (Dach + 4 schattierte Waende) */
static void draw_3d_building_block(float lon, float lat, float dlon, float dlat, float h_rad, uint32_t col_roof, uint32_t col_wall) {
    float r0 = get_relief_r(lon, lat);
    float r1 = r0 + h_rad;
    float c[4][2] = { {lon - dlon, lat - dlat}, {lon + dlon, lat - dlat}, {lon + dlon, lat + dlat}, {lon - dlon, lat + dlat} };
    float b[4][3], t[4][3];
    for (int i = 0; i != 4; ++i) {
        lonlat_to_xyz(c[i][0], c[i][1], r0, &b[i][0], &b[i][1], &b[i][2]);
        lonlat_to_xyz(c[i][0], c[i][1], r1, &t[i][0], &t[i][1], &t[i][2]);
    }
    LineVertex *v = (LineVertex *)sceGuGetMemory(30 * sizeof(LineVertex));
    int vi = 0;
    /* Dach (2 Dreiecke) */
    int ridx[6] = { 0, 1, 2, 0, 2, 3 };
    for (int k = 0; k != 6; ++k) {
        int id = ridx[k];
        v[vi].color = col_roof; v[vi].x = t[id][0]; v[vi].y = t[id][1]; v[vi].z = t[id][2]; vi++;
    }
    /* 4 Waende (je 2 Dreiecke) */
    for (int w = 0; w != 4; ++w) {
        int wn = (w + 1) & 3;
        uint32_t wc = (w & 1) ? col_wall : ((col_wall & 0xFEFEFEu) >> 1 | 0xFF000000u);
        v[vi].color = wc; v[vi].x = b[w][0];  v[vi].y = b[w][1];  v[vi].z = b[w][2];  vi++;
        v[vi].color = wc; v[vi].x = b[wn][0]; v[vi].y = b[wn][1]; v[vi].z = b[wn][2]; vi++;
        v[vi].color = wc; v[vi].x = t[wn][0]; v[vi].y = t[wn][1]; v[vi].z = t[wn][2]; vi++;
        v[vi].color = wc; v[vi].x = b[w][0];  v[vi].y = b[w][1];  v[vi].z = b[w][2];  vi++;
        v[vi].color = wc; v[vi].x = t[wn][0]; v[vi].y = t[wn][1]; v[vi].z = t[wn][2]; vi++;
        v[vi].color = wc; v[vi].x = t[w][0];  v[vi].y = t[w][1];  v[vi].z = t[w][2];  vi++;
    }
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 30, 0, v);
}

static void render_nextgen_landmarks(float cam_dist) {
    if (!g_cfg_buildings || cam_dist > 1.06f) return;
    /* Burg zu Burghausen (Weltlaengste Burganlage: Hauptburg + Vorburgen) */
    draw_3d_building_block(12.8310f, 48.1570f, 0.0018f, 0.0045f, 0.0014f, 0xFF8899B8u, 0xFF556688u);
    draw_3d_building_block(12.8325f, 48.1615f, 0.0014f, 0.0030f, 0.0011f, 0xFF99AAC8u, 0xFF667799u);
    /* Haiming am Inn: Ortskern / Kirche & Inn-Staustufe */
    draw_3d_building_block(12.8250f, 48.2140f, 0.0015f, 0.0015f, 0.0009f, 0xFFDDDDDDu, 0xFF999999u);
    draw_3d_building_block(12.8380f, 48.2210f, 0.0035f, 0.0010f, 0.0007f, 0xFFBBBBBBu, 0xFF777777u);
    /* Muenchen: Olympiaturm & Frauenkirche */
    draw_3d_building_block(11.5535f, 48.1745f, 0.0010f, 0.0010f, 0.0028f, 0xFFFFFFFFu, 0xFFAAAAAAu);
    draw_3d_building_block(11.5736f, 48.1386f, 0.0018f, 0.0014f, 0.0018f, 0xFF447755u, 0xFF776655u);
    /* Watzmann & Zugspitze Gipfelbauten */
    draw_3d_building_block(12.9222f, 47.5542f, 0.0012f, 0.0012f, 0.0016f, 0xFF00E5FFu, 0xFF0099CCu);
    draw_3d_building_block(10.9853f, 47.4211f, 0.0012f, 0.0012f, 0.0018f, 0xFF00E5FFu, 0xFF0099CCu);
    /* Schloss Herrenchiemsee & Festung Hohensalzburg */
    draw_3d_building_block(12.3980f, 47.8605f, 0.0018f, 0.0014f, 0.0010f, 0xFF88D8FFu, 0xFF55A8DDu);
    draw_3d_building_block(13.0475f, 47.7950f, 0.0016f, 0.0016f, 0.0014f, 0xFFCCCCCCu, 0xFF888888u);
    /* Berliner Fernsehturm & Pariser Eiffelturm */
    draw_3d_building_block(13.4094f, 52.5208f, 0.0009f, 0.0009f, 0.0032f, 0xFFFFFFFFu, 0xFF99AABB);
    draw_3d_building_block( 2.2945f, 48.8584f, 0.0014f, 0.0014f, 0.0030f, 0xFF88BBEEu, 0xFF557799u);
}

static void draw_streamed_tile_3d(int z, int tx, int ty, uint16_t *tex, float z_lift) {
    float n = (float)(1 << z);
    float lon0 = ((float)tx / n) * 360.0f - 180.0f;
    float lon1 = ((float)(tx + 1) / n) * 360.0f - 180.0f;
    float lat0 = atanf(sinhf(M_PI * (1.0f - 2.0f * (float)ty / n))) * (180.0f / M_PI);
    float lat1 = atanf(sinhf(M_PI * (1.0f - 2.0f * (float)(ty + 1) / n))) * (180.0f / M_PI);

    int grid = (z >= 8) ? 8 : 4;
    float boost = (g_cfg_preset == 2) ? 1.15f : ((g_cfg_preset == 1) ? 1.05f : 1.0f);
    EarthVertex *verts = (EarthVertex *)sceGuGetMemory((size_t)(grid * grid * 6) * sizeof(EarthVertex));
    int vi = 0;
    for (int r = 0; r != grid; ++r) {
        float la0 = lat0 + ((float)r / (float)grid) * (lat1 - lat0);
        float la1 = lat0 + ((float)(r + 1) / (float)grid) * (lat1 - lat0);
        float v0 = (float)r / (float)grid, v1 = (float)(r + 1) / (float)grid;
        for (int c = 0; c != grid; ++c) {
            float lo0 = lon0 + ((float)c / (float)grid) * (lon1 - lon0);
            float lo1 = lon0 + ((float)(c + 1) / (float)grid) * (lon1 - lon0);
            float u0 = (float)c / (float)grid, u1 = (float)(c + 1) / (float)grid;
            float lons[4] = { lo0, lo1, lo0, lo1 }, lats[4] = { la0, la0, la1, la1 };
            float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
            EarthVertex q[4];
            for (int k = 0; k != 4; ++k) {
                float nx, ny, nz;
                lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                float r_c = get_relief_r(lons[k], lats[k]);
                float rad = r_c + z_lift;
                q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                q[k].u = us[k]; q[k].v = vs[k];

                /* Hangneigungs-Normalenvektor (Hillshading) + Echtzeit-Sonne + Specular Glint */
                float slp_x = (get_relief_r(lons[k] + 0.03f, lats[k]) - r_c) * 18.0f;
                float slp_y = (get_relief_r(lons[k], lats[k] + 0.03f) - r_c) * 18.0f;
                float hnx = nx - slp_x, hny = ny - slp_y, hnz = nz;
                uint32_t base_col = eval_bright_light(hnx, hny, hnz, g_sun_vec[0], g_sun_vec[1], g_sun_vec[2], boost);

                /* Physikalischer Specular-Glanzpunkt auf Ozeanen & Seen */
                if (g_cfg_sun && r_c <= 1.0005f) {
                    float vx = g_cam_pos[0] - q[k].x, vy = g_cam_pos[1] - q[k].y, vz = g_cam_pos[2] - q[k].z;
                    float vlen = sqrtf(vx*vx + vy*vy + vz*vz) + 0.0001f;
                    vx /= vlen; vy /= vlen; vz /= vlen;
                    float hx = vx + g_sun_vec[0], hy = vy + g_sun_vec[1], hz = vz + g_sun_vec[2];
                    float hlen = sqrtf(hx*hx + hy*hy + hz*hz) + 0.0001f;
                    float ndoth = (nx*hx + ny*hy + nz*hz) / hlen;
                    if (ndoth > 0.88f) {
                        float spec = (ndoth - 0.88f) / 0.12f;
                        int add = (int)(spec * spec * 55.0f);
                        int cr = (base_col & 0xFF) + add; if (cr > 255) cr = 255;
                        int cg = ((base_col >> 8) & 0xFF) + add; if (cg > 255) cg = 255;
                        int cb = ((base_col >> 16) & 0xFF) + (add >> 1); if (cb > 255) cb = 255;
                        base_col = 0xFF000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
                    }
                }
                q[k].color = base_col;
            }
            verts[vi]=q[0]; verts[vi+1]=q[2]; verts[vi+2]=q[1];
            verts[vi+3]=q[1]; verts[vi+4]=q[2]; verts[vi+5]=q[3];
            vi += 6;
        }
    }
    sceGuTexImage(0, 256, 256, 256, tex);
    sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, grid * grid * 6, 0, verts);

    /* 2. Pass: Prozedurales Mikro-Detail-Terrain-Mapping im Tiefflug (Zoom 10-12) */
    if (g_cfg_micro && z >= 10 && g_micro_tex) {
        EarthVertex *mv = (EarthVertex *)sceGuGetMemory((size_t)(grid * grid * 6) * sizeof(EarthVertex));
        memcpy(mv, verts, (size_t)(grid * grid * 6) * sizeof(EarthVertex));
        for (int i = 0; i != grid * grid * 6; ++i) {
            mv[i].u *= 8.0f;
            mv[i].v *= 8.0f;
            mv[i].color = 0x55FFFFFFu;
        }
        sceGuEnable(GU_BLEND);
        sceGuTexMode(GU_PSM_4444, g_micro_m1 ? 1 : 0, 0, 1);
        sceGuTexImage(0, 256, 256, 256, g_micro_tex);
        if (g_micro_m1) sceGuTexImage(1, 128, 128, 128, g_micro_m1);
        sceGuTexFilter(g_micro_m1 ? GU_LINEAR_MIPMAP_LINEAR : GU_LINEAR, GU_LINEAR);
        sceGuTexWrap(GU_REPEAT, GU_REPEAT);
        sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, grid * grid * 6, 0, mv);
        sceGuTexWrap(GU_CLAMP, GU_CLAMP);
        sceGuTexFilter(GU_LINEAR, GU_LINEAR);
        sceGuTexMode(GU_PSM_5650, 0, 0, 1);
        sceGuDisable(GU_BLEND);
    }
}

static const uint8_t F8[96][8] = {
    {0,0,0,0,0,0,0,0},{0x18,0x18,0x18,0x18,0x18,0,0x18,0},{0x36,0x36,0,0,0,0,0,0},{0x36,0x7F,0x36,0x36,0x7F,0x36,0,0},
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0},{0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0},{0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0},{0x06,0x06,0x03,0,0,0,0,0},
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0},{0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0},{0x00,0x66,0x3C,0xFF,0x3C,0x66,0,0},{0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0,0},
    {0,0,0,0,0,0x0C,0x0C,0x06},{0,0,0,0x3F,0,0,0,0},{0,0,0,0,0,0x0C,0x0C,0},{0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0},
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0},{0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0},{0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0},{0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0},
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0},{0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0},{0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0},{0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0},
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0},{0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0x06},
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0},{0,0,0x3F,0,0,0x3F,0,0},{0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0},{0x1E,0x33,0x30,0x18,0x0C,0,0x0C,0},
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0},{0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0},{0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0},{0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0},
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0},{0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0},{0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0},{0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0},
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0},{0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0},{0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0},
    {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0},{0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0},{0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0},{0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0},
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0},{0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0},{0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0},{0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0},
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0},{0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0},{0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0},
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0},{0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0},{0x7F,0x61,0x31,0x18,0x0C,0x46,0x7F,0},{0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0},
    {0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0},{0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0},{0x08,0x1C,0x36,0x63,0,0,0,0},{0,0,0,0,0,0,0,0xFF},
    {0x0C,0x0C,0x18,0,0,0,0,0},{0,0,0x1E,0x30,0x3E,0x33,0x6E,0},{0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0},{0,0,0x1E,0x33,0x03,0x33,0x1E,0},
    {0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0},{0,0,0x1E,0x33,0x3F,0x03,0x1E,0},{0x1C,0x36,0x06,0x0F,0x06,0x06,0x0F,0},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x1F},
    {0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0},{0x0C,0,0x0E,0x0C,0x0C,0x0C,0x1E,0},{0x30,0,0x30,0x30,0x30,0x33,0x33,0x1E},{0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0},
    {0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0,0,0x33,0x7F,0x7F,0x6B,0x63,0},{0,0,0x1F,0x33,0x33,0x33,0x33,0},{0,0,0x1E,0x33,0x33,0x33,0x1E,0},
    {0,0,0x3B,0x66,0x66,0x3E,0x06,0x0F},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x78},{0,0,0x3B,0x6E,0x66,0x06,0x0F,0},{0,0,0x3E,0x03,0x1E,0x30,0x1F,0},
    {0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0},{0,0,0x33,0x33,0x33,0x33,0x6E,0},{0,0,0,0x33,0x33,0x1E,0x0C,0},{0,0,0x63,0x6B,0x7F,0x7F,0x36,0},
    {0,0,0x63,0x36,0x1C,0x36,0x63,0},{0,0,0x33,0x33,0x33,0x3E,0x30,0x1F},{0,0,0x3F,0x19,0x0C,0x26,0x3F,0},{0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0},
    {0x18,0x18,0x18,0,0x18,0x18,0x18,0},{0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0},{0x6E,0x3B,0,0,0,0,0,0},{0,0,0,0,0,0,0,0}
};

static uint16_t *g_fb16 = (uint16_t *)0x44000000;
static uint16_t rgb32_to_565(uint32_t c) {
    uint32_t r = c & 0xFF, g = (c >> 8) & 0xFF, b = (c >> 16) & 0xFF;
    return (uint16_t)(((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3));
}
static int g_shot_toast = 0;
static char g_shot_msg[48] = "";

static void save_psp_screenshot_bmp(uint16_t *fb16) {
    if (!fb16) return;
    sceIoMkdir("ms0:/PICTURE", 0777);
    char path[64];
    int idx = 1;
    for (; idx < 999; ++idx) {
        snprintf(path, sizeof(path), "ms0:/PICTURE/earth_%03d.bmp", idx);
        SceUID test = sceIoOpen(path, PSP_O_RDONLY, 0777);
        if (test < 0) break;
        sceIoClose(test);
    }
    SceUID fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;

    uint8_t hdr[54] = {
        'B','M', 0x36,0xFA,0x05,0x00, 0,0,0,0, 54,0,0,0,
        40,0,0,0, 0xE0,0x01,0,0, 0x10,0x01,0,0, 1,0, 24,0,
        0,0,0,0, 0x00,0xFA,0x05,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0
    };
    sceIoWrite(fd, hdr, 54);

    static uint8_t row_buf[480 * 3];
    for (int y = 271; y >= 0; --y) {
        uint16_t *src = fb16 + y * 512;
        for (int x = 0; x < 480; ++x) {
            uint16_t c = src[x];
            uint8_t r = (uint8_t)(((c & 0x001F) * 255) / 31);
            uint8_t g = (uint8_t)((((c >> 5) & 0x003F) * 255) / 63);
            uint8_t b = (uint8_t)((((c >> 11) & 0x001F) * 255) / 31);
            row_buf[x * 3 + 0] = b;
            row_buf[x * 3 + 1] = g;
            row_buf[x * 3 + 2] = r;
        }
        sceIoWrite(fd, row_buf, sizeof(row_buf));
    }
    sceIoClose(fd);
    snprintf(g_shot_msg, sizeof(g_shot_msg), "Screenshot: PICTURE/earth_%03d.bmp", idx);
    g_shot_toast = 110;
}

static void ui_rect(int x, int y, int w, int h, uint32_t col) {
    uint16_t c16 = rgb32_to_565(col);
    if (x + w > 480) w = 480 - x;
    if (y + h > 272) h = 272 - y;
    for (int py = y; py != y + h; ++py) {
        if (py >= 0) {
            uint16_t *row = g_fb16 + py * 512 + x;
            for (int px = 0; px != w; ++px) if (x + px >= 0) row[px] = c16;
        }
    }
}
static void ui_panel(int x, int y, int w, int h, uint32_t bg, uint32_t border) {
    ui_rect(x, y, w, h, border);
    ui_rect(x + 1, y + 1, w - 2, h - 2, bg);
}
static void ui_text(int x, int y, const char *s, uint32_t col) {
    uint16_t c16 = rgb32_to_565(col);
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c != 32 && !(c & 0xE0)) c = '?';
        const uint8_t *g = F8[c - 32];
        for (int r = 0; r != 8; ++r) {
            int py = y + r;
            if (py >= 0 && py < 272) {
                uint8_t bits = g[r];
                for (int ci = 0; ci != 8; ++ci) if ((bits >> ci) & 1) { int px = x + ci; if (px >= 0 && px < 480) g_fb16[py * 512 + px] = c16; }
            }
        }
        x += 7;
    }
}

static float calc_haversine_km(float lon1, float lat1, float lon2, float lat2) {
    float r1 = lat1 * (M_PI / 180.0f), r2 = lat2 * (M_PI / 180.0f);
    float dlat = (lat2 - lat1) * (M_PI / 180.0f), dlon = (lon2 - lon1) * (M_PI / 180.0f);
    float a = sinf(dlat * 0.5f)*sinf(dlat * 0.5f) + cosf(r1)*cosf(r2)*sinf(dlon * 0.5f)*sinf(dlon * 0.5f);
    return 6371.0f * 2.0f * atan2f(sqrtf(a), sqrtf(1.0f - a));
}

static int calc_bearing_deg(float lon1, float lat1, float lon2, float lat2) {
    float r1 = lat1 * (M_PI / 180.0f), r2 = lat2 * (M_PI / 180.0f);
    float dlon = (lon2 - lon1) * (M_PI / 180.0f);
    float y = sinf(dlon) * cosf(r2);
    float x = cosf(r1)*sinf(r2) - sinf(r1)*cosf(r2)*cosf(dlon);
    return (int)(atan2f(y, x) * (180.0f / M_PI) + 360.0f) % 360;
}

static float calc_rtc_sun_deg(void) {
    ScePspDateTime t;
    if (sceRtcGetCurrentClock(&t, 0) == 0) {
        float h = (float)t.hour + ((float)t.minute / 60.0f);
        return (12.0f - h) * 15.0f;
    }
    return -22.0f;
}

int main(void) {
    scePowerSetClockFrequency(333, 333, 166);
    int thid = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);

    float sun_deg = calc_rtc_sun_deg();
    load_settings_cfg();
    load_orbit_base();
    build_nextgen_textures();
    init_offline_pak();
    load_offline_vectors_and_gpx();
    rebuild_globe_mesh(sun_deg);
    xml_scan_folder();
    xml_load_file(0);

    sceGuInit();
                    sceGuStart(GU_DIRECT, g_gu_list);
    sceGuDrawBuffer(GU_PSM_5650, (void *)0x0, 512);
    sceGuDispBuffer(480, 272, (void *)0x44000, 512);
    sceGuDepthBuffer((void *)0x88000, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    ScePspIMatrix4 dither = { { -4, 0, -3, 1 }, { 2, -2, 3, -1 }, { -3, 1, -4, 0 }, { 3, -1, 2, -2 } };
    sceGuSetDither(&dither);
    sceGuEnable(GU_DITHER);
    sceGuSendCommandi(0x42, 0x8);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CCW);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish(); sceGuSync(0, 0);
    sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);

    float cam_lon = 12.825f, cam_lat = 48.214f, cam_dist = 2.45f, tilt_deg = 0.0f;
    float tgt_lon = 12.825f, tgt_lat = 48.214f, tgt_dist = 2.45f;
    int fly_active = 0;
    int ruler_state = 0;
    float r_lon_a = 12.825f, r_lat_a = 48.214f, r_lon_b = 12.922f, r_lat_b = 47.554f;
    int ui_mode = 0, top_tab = 0, sub_cur = 0, opt_cur = 0, place_cur = 0;
    void *fbp0 = (void *)0x0;
    m3_capture_view_pin("Haiming am Inn", 48.2140f, 12.8250f, 1.007f, 0.0f, 45.0f, 430);
    m3_capture_view_pin("Burg Burghausen", 48.1570f, 12.8310f, 1.007f, 25.0f, 52.0f, 420);
    m3_capture_view_pin("Watzmann 2713m", 47.5542f, 12.9222f, 1.012f, 180.0f, 58.0f, 2713);
    uint8_t *g_spad = (uint8_t *)0x00010000;
    memset(g_spad, 1, 64);
    uint64_t fps_last_tick = 0;
    sceRtcGetCurrentTick(&fps_last_tick);
    uint32_t fps_tick_res = sceRtcGetTickResolution();
    int fps_frames = 0, fps_now = 60;

    SceCtrlData pad; uint32_t prev = 0;
    while (!g_exit) {
        g_tiles_loaded_tick = 0;
        g_cloud_drift += 0.00012f; if (g_cloud_drift > 1.0f) g_cloud_drift -= 1.0f;
        g_water_phase += 0.08f;
        g_aurora_time += 0.045f;
        if (g_sun_timelapse) { g_cfg_rtc = 0; sun_deg += 0.85f; if (sun_deg >= 360.0f) sun_deg -= 360.0f; rebuild_globe_mesh(sun_deg); }
        sceCtrlSetSamplingCycle(0); sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        sceCtrlPeekBufferPositive(&pad, 1);
        uint32_t pr = pad.Buttons & ~prev; prev = pad.Buttons;

        if (fly_active) {
            cam_lon  += (tgt_lon  - cam_lon)  * 0.14f;
            cam_lat  += (tgt_lat  - cam_lat)  * 0.14f;
            cam_dist += (tgt_dist - cam_dist) * 0.12f;
            if (fabsf(tgt_lon - cam_lon) + fabsf(tgt_lat - cam_lat) + fabsf(tgt_dist - cam_dist) < 0.001f) {
                cam_lon = tgt_lon; cam_lat = tgt_lat; cam_dist = tgt_dist; fly_active = 0;
            }
        }

        if (g_m3_timelapse_ui && (g_sun_timelapse || (pr & PSP_CTRL_RIGHT))) { g_m3_year++; if (g_m3_year > 2026) g_m3_year = 1984; }
        if (g_m3_timelapse_ui && (pr & PSP_CTRL_LEFT)) { g_m3_year--; if (g_m3_year < 1984) g_m3_year = 2026; }

        if (g_m3_streetview) {
            int ax = (int)pad.Lx - 128;
            if (abs(ax) > 18) g_m3_sv_yaw += ((float)ax / 128.0f) * 2.5f;
            if (pad.Buttons & PSP_CTRL_LEFT)  g_m3_sv_yaw -= 2.2f;
            if (pad.Buttons & PSP_CTRL_RIGHT) g_m3_sv_yaw += 2.2f;
            if (g_m3_sv_yaw < 0.0f) g_m3_sv_yaw += 360.0f;
            if (g_m3_sv_yaw >= 360.0f) g_m3_sv_yaw -= 360.0f;
            if (pr & PSP_CTRL_UP) { cam_lat += 0.004f * cosf(g_m3_sv_yaw * 0.01745329f); cam_lon += 0.004f * sinf(g_m3_sv_yaw * 0.01745329f); }
            if (pr & PSP_CTRL_CIRCLE) g_m3_streetview = 0;
            prev = pad.Buttons;
            goto m3_render_start;
        }
                if (g_proj_slide_mode && g_proj_count > 0) {
            if (pr & (PSP_CTRL_RIGHT | PSP_CTRL_CROSS)) { g_proj_slide_idx = (g_proj_slide_idx + 1) % g_proj_count; }
            if (pr & PSP_CTRL_LEFT) { g_proj_slide_idx = (g_proj_slide_idx + g_proj_count - 1) % g_proj_count; }
            if (pr & (PSP_CTRL_RIGHT | PSP_CTRL_LEFT | PSP_CTRL_CROSS)) {
                tgt_lat = g_proj_pins[g_proj_slide_idx].lat; tgt_lon = g_proj_pins[g_proj_slide_idx].lon;
                tgt_dist = g_proj_pins[g_proj_slide_idx].dist; g_cam_heading = g_proj_pins[g_proj_slide_idx].heading;
                tilt_deg = g_proj_pins[g_proj_slide_idx].tilt; fly_active = 1;
            }
            if (pr & PSP_CTRL_CIRCLE) g_proj_slide_mode = 0;
        }
        if (g_meas_active) {
            if (pr & PSP_CTRL_CROSS && !g_meas_closed && g_meas_count < MAX_MEAS_PTS) {
                if (g_meas_count >= 3 && calc_haversine_km(cam_lon, cam_lat, g_meas_lon[0], g_meas_lat[0]) < (cam_dist - 1.0f) * 180.0f + 0.35f) g_meas_closed = 1;
                else { g_meas_lon[g_meas_count] = cam_lon; g_meas_lat[g_meas_count] = cam_lat; g_meas_count++; }
            }
            if (pr & PSP_CTRL_TRIANGLE) { if (g_meas_closed) g_meas_closed = 0; else if (g_meas_count > 0) g_meas_count--; }
            if (pr & PSP_CTRL_CIRCLE) { g_meas_active = 0; g_meas_count = 0; g_meas_closed = 0; }
        }
        if (pr & PSP_CTRL_SELECT) { g_m3_layers_open = 0; g_m3_account_open = 0; ui_mode = 0; g_m3_sheet_mode = (g_m3_sheet_mode + 1) % 4; g_m3_sheet_cur = 0; }
        if (pr & PSP_CTRL_START)  { g_m3_layers_open = 0; g_m3_sheet_mode = 0; ui_mode = 0; g_m3_account_open ^= 1; opt_cur = 0; }
        if ((pad.Buttons & PSP_CTRL_LTRIGGER) && (pr & PSP_CTRL_RTRIGGER)) { g_m3_account_open = 0; g_m3_sheet_mode = 0; ui_mode = 0; g_m3_layers_open ^= 1; sub_cur = 0; }
                if (g_m3_layers_open) {
            if (pr & PSP_CTRL_UP) sub_cur = (sub_cur + 8) % 9;
            if (pr & PSP_CTRL_DOWN) sub_cur = (sub_cur + 1) % 9;
            if (pr & PSP_CTRL_CIRCLE) g_m3_layers_open = 0;
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (sub_cur < 4) m3_apply_style_preset(sub_cur);
                else if (sub_cur == 4) { g_m3_style_preset = 3; g_cfg_buildings ^= 1; }
                else if (sub_cur == 5) { g_m3_style_preset = 3; g_cfg_clouds ^= 1; }
                else if (sub_cur == 6) { g_m3_style_preset = 3; g_cfg_grid ^= 1; }
                else if (sub_cur == 7) { g_m3_pegman_mode ^= 1; }
                else if (sub_cur == 8) { g_m3_timelapse_ui ^= 1; g_sun_timelapse = g_m3_timelapse_ui; }
            }
        } else if (g_m3_account_open) {
            if (pr & PSP_CTRL_UP) opt_cur = (opt_cur + 5) % 6;
            if (pr & PSP_CTRL_DOWN) opt_cur = (opt_cur + 1) % 6;
            if (pr & PSP_CTRL_CIRCLE) { save_settings_cfg(); g_m3_account_open = 0; }
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (opt_cur == 0) g_cfg_camspeed = (g_cfg_camspeed + 1) % 3;
                else if (opt_cur == 1) g_m3_imperial ^= 1;
                else if (opt_cur == 2) g_cfg_dms ^= 1;
                else if (opt_cur == 3) { g_cfg_rtc ^= 1; if (g_cfg_rtc) { sun_deg = calc_rtc_sun_deg(); rebuild_globe_mesh(sun_deg); } }
                else if (opt_cur == 4) { save_settings_cfg(); g_m3_account_open = 0; }
                else if (opt_cur == 5) g_exit = 1;
            }
        } else if (g_m3_sheet_mode > 0 && !g_meas_active && !g_proj_slide_mode) {
            if (pr & PSP_CTRL_LEFT)  { g_m3_sheet_mode = (g_m3_sheet_mode == 1) ? 3 : (g_m3_sheet_mode - 1); g_m3_sheet_cur = 0; }
            if (pr & PSP_CTRL_RIGHT) { g_m3_sheet_mode = (g_m3_sheet_mode == 3) ? 1 : (g_m3_sheet_mode + 1); g_m3_sheet_cur = 0; }
            if (pr & PSP_CTRL_UP)    g_m3_sheet_cur = (g_m3_sheet_cur + 3) % 4;
            if (pr & PSP_CTRL_DOWN)  g_m3_sheet_cur = (g_m3_sheet_cur + 1) % 4;
            if (pr & PSP_CTRL_CIRCLE) g_m3_sheet_mode = 0;
            if (pr & PSP_CTRL_CROSS) {
                if (g_m3_sheet_mode == 1) {
                    if (g_m3_sheet_cur == 0) { tgt_lat = G_DB_PLACES[g_m3_selected_idx].lat; tgt_lon = G_DB_PLACES[g_m3_selected_idx].lon; tgt_dist = G_DB_PLACES[g_m3_selected_idx].dist; fly_active = 1; g_m3_sheet_mode = 0; }
                    else if (g_m3_sheet_cur == 1) { m3_capture_view_pin(G_DB_PLACES[g_m3_selected_idx].name, cam_lat, cam_lon, cam_dist, g_cam_heading, tilt_deg, G_DB_PLACES[g_m3_selected_idx].elev_m); g_cfg_saved_msg = 90; }
                    else if (g_m3_sheet_cur == 2) { tilt_deg = (tilt_deg < 10.0f) ? 48.0f : 0.0f; g_m3_sheet_mode = 0; }
                    else if (g_m3_sheet_cur == 3) { g_m3_streetview = 1; g_m3_sv_yaw = g_cam_heading; g_m3_sheet_mode = 0; }
                } else if (g_m3_sheet_mode == 2) {
                    if (g_m3_sheet_cur == 0) { char pname[32]; snprintf(pname, sizeof(pname), "Pin #%d (%.2f,%.2f)", g_proj_count + 1, cam_lat, cam_lon); m3_capture_view_pin(pname, cam_lat, cam_lon, cam_dist, g_cam_heading, tilt_deg, estimate_elev_m(cam_lon, cam_lat)); g_cfg_saved_msg = 90; }
                    else if (g_m3_sheet_cur == 1 && g_proj_count > 0) { g_proj_slide_mode = 1; g_proj_slide_idx = 0; tgt_lat = g_proj_pins[0].lat; tgt_lon = g_proj_pins[0].lon; tgt_dist = g_proj_pins[0].dist; tilt_deg = g_proj_pins[0].tilt; fly_active = 1; g_m3_sheet_mode = 0; }
                    else if (g_m3_sheet_cur == 2) { m3_save_project_kml(); g_cfg_saved_msg = 90; }
                    else if (g_m3_sheet_cur == 3) { tgt_lon = 12.825f; tgt_lat = 48.214f; tgt_dist = 1.007f; fly_active = 1; g_m3_sheet_mode = 0; }
                } else if (g_m3_sheet_mode == 3) {
                    if (g_m3_sheet_cur == 0) { g_meas_active = 1; g_meas_count = 0; g_meas_closed = 0; g_m3_sheet_mode = 0; }
                    else if (g_m3_sheet_cur == 1) { static int dice = 7; dice = (dice * 17 + 13) % DB_PLACE_COUNT; g_m3_selected_idx = dice; tgt_lat = G_DB_PLACES[dice].lat; tgt_lon = G_DB_PLACES[dice].lon; tgt_dist = G_DB_PLACES[dice].dist; tilt_deg = 45.0f; fly_active = 1; g_m3_sheet_mode = 1; }
                    else if (g_m3_sheet_cur == 2) { g_flight_sim ^= 1; if (g_flight_sim) { tilt_deg = 48.0f; cam_dist = 1.03f; } g_m3_sheet_mode = 0; }
                    else if (g_m3_sheet_cur == 3) { g_m3_timelapse_ui ^= 1; g_sun_timelapse = g_m3_timelapse_ui; g_m3_sheet_mode = 0; }
                }
            }
        }

        if (ui_mode == 1) {
            if (pr & PSP_CTRL_LEFT)  { top_tab = (top_tab + 4) % 5; sub_cur = 0; }
            if (pr & PSP_CTRL_RIGHT) { top_tab = (top_tab + 1) % 5; sub_cur = 0; }
            if (pr & PSP_CTRL_UP)    sub_cur = (sub_cur + 3) % 4;
            if (pr & PSP_CTRL_DOWN)  sub_cur = (sub_cur + 1) % 4;
            if (pr & PSP_CTRL_CIRCLE) ui_mode = 0;
            if (pr & PSP_CTRL_CROSS) {
                if (top_tab == 0) {
                    if (sub_cur == 0) { tgt_lon = 12.825f; tgt_lat = 48.214f; tgt_dist = 1.007f; fly_active = 1; }
                    else if (sub_cur == 1) { tgt_lon = 11.0f; tgt_lat = 48.5f; tgt_dist = 2.45f; fly_active = 1; }
                    else if (sub_cur == 2) { tgt_lon = 12.875f; tgt_lat = 48.195f; tgt_dist = 1.012f; fly_active = 1; g_cfg_gpx = 1; }
                    else if (sub_cur == 3) g_exit = 1;
                    ui_mode = 0;
                } else if (top_tab == 1) {
                    if (sub_cur == 0) g_cfg_sidebar ^= 1;
                    else if (sub_cur == 1) g_cfg_labels ^= 1;
                    else if (sub_cur == 2) g_cfg_vectors ^= 1;
                    else if (sub_cur == 3) g_cfg_gpx ^= 1;
                } else if (top_tab == 2) {
                    ui_mode = 3; place_cur = 0;
                } else if (top_tab == 3) {
                    if (sub_cur == 0) { ruler_state = (ruler_state + 1) % 3; if (ruler_state == 1) { r_lon_a = cam_lon; r_lat_a = cam_lat; } else if (ruler_state == 2) { r_lon_b = cam_lon; r_lat_b = cam_lat; } }
                    else if (sub_cur == 1) { g_flight_sim ^= 1; if (g_flight_sim) { tilt_deg = 48.0f; cam_dist = 1.03f; } else tilt_deg = 0.0f; }
                    else if (sub_cur == 2) { g_cfg_sun ^= 1; rebuild_globe_mesh(sun_deg); }
                    else if (sub_cur == 3) { g_cfg_relief ^= 1; rebuild_globe_mesh(sun_deg); }
                    ui_mode = 0;
                } else if (top_tab == 4) {
                    ui_mode = 2; opt_cur = 0;
                }
            }
        } else if (ui_mode == 2) {
            if (pr & PSP_CTRL_LTRIGGER) { g_cfg_tab = (g_cfg_tab + 2) % 3; opt_cur = 0; }
            if (pr & PSP_CTRL_RTRIGGER) { g_cfg_tab = (g_cfg_tab + 1) % 3; opt_cur = 0; }
            if (pr & PSP_CTRL_UP)   opt_cur = (opt_cur + 5) % 6;
            if (pr & PSP_CTRL_DOWN) opt_cur = (opt_cur + 1) % 6;
            if (pr & PSP_CTRL_CIRCLE) { save_settings_cfg(); ui_mode = 0; }
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                if (g_cfg_tab == 0) {
                    if (opt_cur == 0)      { g_cfg_preset = (g_cfg_preset + 1) % 3; rebuild_globe_mesh(sun_deg); }
                    else if (opt_cur == 1) { g_cfg_sun ^= 1; rebuild_globe_mesh(sun_deg); }
                    else if (opt_cur == 2) { g_cfg_rtc ^= 1; if (g_cfg_rtc) { sun_deg = calc_rtc_sun_deg(); rebuild_globe_mesh(sun_deg); } }
                    else if (opt_cur == 3) g_cfg_lights ^= 1;
                    else if (opt_cur == 4) g_cfg_clouds ^= 1;
                    else if (opt_cur == 5) g_cfg_atmo ^= 1;
                } else if (g_cfg_tab == 1) {
                    if (opt_cur == 0)      { g_cfg_relief ^= 1; rebuild_globe_mesh(sun_deg); }
                    else if (opt_cur == 1) g_cfg_buildings ^= 1;
                    else if (opt_cur == 2) g_cfg_micro ^= 1;
                    else if (opt_cur == 3) g_cfg_vectors ^= 1;
                    else if (opt_cur == 4) g_cfg_gpx ^= 1;
                    else if (opt_cur == 5) g_cfg_labels ^= 1;
                } else {
                    if (opt_cur == 0)      g_cfg_camspeed = (g_cfg_camspeed + 1) % 3;
                    else if (opt_cur == 1) g_cfg_dms ^= 1;
                    else if (opt_cur == 2) g_cfg_sidebar ^= 1;
                    else if (opt_cur == 3) { g_cfg_rtc = 1; sun_deg = calc_rtc_sun_deg(); rebuild_globe_mesh(sun_deg); }
                    else if (opt_cur == 4) save_settings_cfg();
                    else if (opt_cur == 5) {
                        g_cfg_preset = 1; g_cfg_sun = 1; g_cfg_rtc = 1; g_cfg_relief = 1;
                        g_cfg_atmo = 1; g_cfg_labels = 1; g_cfg_vectors = 1; g_cfg_gpx = 1;
                        g_cfg_dms = 1; g_cfg_sidebar = 0; g_cfg_clouds = 1; g_cfg_lights = 1;
                        g_cfg_buildings = 1; g_cfg_micro = 1; g_cfg_camspeed = 1;
                        sun_deg = calc_rtc_sun_deg(); rebuild_globe_mesh(sun_deg); save_settings_cfg();
                    }
                }
            }
        } else if (ui_mode == 3) {
            if (pr & PSP_CTRL_UP)   place_cur = (place_cur + DB_PLACE_COUNT - 1) % DB_PLACE_COUNT;
            if (pr & PSP_CTRL_DOWN) place_cur = (place_cur + 1) % DB_PLACE_COUNT;
            if (pr & PSP_CTRL_LEFT)  place_cur = (place_cur + DB_PLACE_COUNT - 10) % DB_PLACE_COUNT;
            if (pr & PSP_CTRL_RIGHT) place_cur = (place_cur + 10) % DB_PLACE_COUNT;
            if (pr & PSP_CTRL_CIRCLE) ui_mode = 0;
            if (pr & PSP_CTRL_CROSS) {
                g_m3_selected_idx = place_cur;
                tgt_lat = G_DB_PLACES[place_cur].lat; tgt_lon = G_DB_PLACES[place_cur].lon; tgt_dist = G_DB_PLACES[place_cur].dist;
                fly_active = 1; ui_mode = 0; g_m3_sheet_mode = 1; g_m3_sheet_cur = 0;
            }
        } else if (!g_m3_layers_open && !g_m3_account_open && g_m3_sheet_mode == 0 && !g_proj_slide_mode) {
            float spd_mul = (g_cfg_camspeed == 0) ? 0.55f : ((g_cfg_camspeed == 2) ? 2.10f : 1.00f);
            float spd = (cam_dist - 1.0002f) * 1.35f * spd_mul;
            if (spd < 0.0005f) spd = 0.0005f;
            int ax = (int)pad.Lx - 128, ay = (int)pad.Ly - 128;

            if (g_flight_sim) {
                if (pr & PSP_CTRL_CIRCLE) { g_flight_sim = 0; tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_RTRIGGER) { g_flight_spd += 6.0f; if (g_flight_spd > 950.0f) g_flight_spd = 950.0f; }
                if (pad.Buttons & PSP_CTRL_LTRIGGER) { g_flight_spd -= 6.0f; if (g_flight_spd < 120.0f) g_flight_spd = 120.0f; }
                if (abs(ax) > 20) {
                    g_flight_hdg += ((float)ax / 128.0f) * 2.2f;
                    if (g_flight_hdg < 0.0f) g_flight_hdg += 360.0f;
                    if (g_flight_hdg >= 360.0f) g_flight_hdg -= 360.0f;
                }
                if (abs(ay) > 20) {
                    cam_dist += ((float)ay / 128.0f) * 0.00045f;
                    if (cam_dist < 1.0035f) cam_dist = 1.0035f;
                    if (cam_dist > 1.25f) cam_dist = 1.25f;
                    tilt_deg = 56.0f - (cam_dist - 1.0035f) * 140.0f;
                    if (tilt_deg < 18.0f) tilt_deg = 18.0f;
                }
                float h_rad = g_flight_hdg * 0.01745329f;
                float step = (g_flight_spd / 320.0f) * 0.012f;
                float cos_lat = cosf(cam_lat * 0.01745329f);
                if (cos_lat < 0.25f) cos_lat = 0.25f;
                cam_lat += cosf(h_rad) * step;
                cam_lon += (sinf(h_rad) * step) / cos_lat;
                if (cam_lat > 85.0f) cam_lat = 85.0f;
                if (cam_lat < -85.0f) cam_lat = -85.0f;
                if (cam_lon > 180.0f) cam_lon -= 360.0f;
                if (cam_lon < -180.0f) cam_lon += 360.0f;
            } else if (pad.Buttons & PSP_CTRL_LTRIGGER) {
                if (pad.Buttons & PSP_CTRL_UP)    { tilt_deg += 1.4f; if (tilt_deg > 64.0f) tilt_deg = 64.0f; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { tilt_deg -= 1.4f; if (tilt_deg < 0.0f) tilt_deg = 0.0f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { g_cfg_rtc = 0; sun_deg -= 3.5f; rebuild_globe_mesh(sun_deg); }
                if (pad.Buttons & PSP_CTRL_RIGHT) { g_cfg_rtc = 0; sun_deg += 3.5f; rebuild_globe_mesh(sun_deg); }
            } else {
                if (abs(ax) > 24) { fly_active = 0; cam_lon += ((float)ax / 128.0f) * spd * 1.8f; }
                if (abs(ay) > 24) { fly_active = 0; cam_lat -= ((float)ay / 128.0f) * spd * 1.8f; }
                if (pad.Buttons & PSP_CTRL_LEFT)  { fly_active = 0; cam_lon -= spd; }
                if (pad.Buttons & PSP_CTRL_RIGHT) { fly_active = 0; cam_lon += spd; }
                if (pad.Buttons & PSP_CTRL_UP)    { fly_active = 0; cam_lat += spd; }
                if (pad.Buttons & PSP_CTRL_DOWN)  { fly_active = 0; cam_lat -= spd; }
            }
            if (cam_lat > 85.0f) cam_lat = 85.0f;
            if (cam_lat < -85.0f) cam_lat = -85.0f;
            if (cam_lon > 180.0f) cam_lon -= 360.0f;
            if (cam_lon < -180.0f) cam_lon += 360.0f;

            if (pad.Buttons & PSP_CTRL_CROSS)  { fly_active = 0; cam_dist -= 0.045f * (cam_dist - 1.0002f); if (cam_dist < 1.0006f) cam_dist = 1.0006f; }
            if (pad.Buttons & PSP_CTRL_CIRCLE) { fly_active = 0; cam_dist += 0.045f * (cam_dist - 1.0002f); if (cam_dist > 4.20f) cam_dist = 4.20f; }
            if (pr & PSP_CTRL_TRIANGLE) { ui_mode = 3; }
            if (pr & PSP_CTRL_RTRIGGER) { g_cfg_sidebar ^= 1; }
            if (pr & PSP_CTRL_SQUARE) {
                ruler_state = (ruler_state + 1) % 3;
                if (ruler_state == 1) { r_lon_a = cam_lon; r_lat_a = cam_lat; }
                else if (ruler_state == 2) { r_lon_b = cam_lon; r_lat_b = cam_lat; }
            }
        }

        lonlat_to_xyz(cam_lon, cam_lat, cam_dist, &g_cam_pos[0], &g_cam_pos[1], &g_cam_pos[2]);

        float sky_blend = 0.0f;
        if (g_cfg_atmo && cam_dist < 1.15f && tilt_deg > 10.0f) {
            sky_blend = ((1.15f - cam_dist) / 0.14f) * ((tilt_deg - 10.0f) / 52.0f);
            if (sky_blend > 1.0f) sky_blend = 1.0f;
        }
        uint32_t sky_col = 0xFF0A0604u;
        if (sky_blend > 0.01f) {
            float sun_here = 1.0f;
            if (g_cfg_sun) {
                float cd[3]; lonlat_to_xyz(cam_lon, cam_lat, 1.0f, &cd[0], &cd[1], &cd[2]);
                float nd = cd[0]*g_sun_vec[0] + cd[1]*g_sun_vec[1] + cd[2]*g_sun_vec[2];
                sun_here = (nd > 0.05f) ? 1.0f : ((nd > -0.20f) ? ((nd + 0.20f) / 0.25f) : 0.18f);
            }
            uint8_t sr = (uint8_t)(10.0f + sky_blend * (95.0f * sun_here + (1.0f - sun_here) * 35.0f));
            uint8_t sg = (uint8_t)(6.0f  + sky_blend * (158.0f * sun_here + (1.0f - sun_here) * 18.0f));
            uint8_t sb = (uint8_t)(4.0f  + sky_blend * (235.0f * sun_here + (1.0f - sun_here) * 58.0f));
            sky_col = 0xFF000000u | ((uint32_t)sb << 16) | ((uint32_t)sg << 8) | (uint32_t)sr;
        }

        m3_render_start:
        sceGuStart(GU_DIRECT, g_gu_list);
        sceGuClearColor(sky_col); sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        if (sky_blend > 0.05f) {
            sceGuEnable(GU_FOG);
            sceGuFog(0.015f, 0.36f, sky_col);
        } else {
            sceGuDisable(GU_LINE_SMOOTH);
        /* Sonnen-Lens-Flare am Horizont */
        if (g_cfg_sun && g_cfg_atmo) {
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0x00FFFFFF);
            LineVertex *flare = (LineVertex *)sceGuGetMemory(18 * sizeof(LineVertex));
            float sx = g_sun_vec[0] * 6.5f, sy = g_sun_vec[1] * 6.5f, sz = g_sun_vec[2] * 6.5f;
            for (int k = 0; k != 18; ++k) {
                float a = ((float)k / 18.0f) * 2.0f * M_PI;
                float r = (k & 1) ? 0.45f : 0.08f;
                flare[k].color = (k & 1) ? 0x2266CCFFu : 0xCCAAEEFFu;
                flare[k].x = sx + cosf(a) * r; flare[k].y = sy + sinf(a) * r; flare[k].z = sz;
            }
            sceGumDrawArray(GU_TRIANGLE_FAN, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, flare);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
        }
        sceGuDisable(GU_BLEND);
        sceGuDisable(GU_FOG);
        }

        int vp_x = g_cfg_sidebar ? 124 : 0;
        int vp_w = g_cfg_sidebar ? 356 : 480;
        int vp_y = (ui_mode == 1) ? 16 : 0;
        int vp_h = (ui_mode == 1) ? 240 : 256;
        sceGuViewport(2048 - 240 + vp_x + (vp_w / 2), 2048 - 136 + vp_y + (vp_h / 2), vp_w, vp_h);
        sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
        sceGumPerspective(46.0f, (float)vp_w / (float)vp_h, 0.0004f, 25.0f);
        sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
        ScePspFVector3 eye = { 0.0f, 0.0f, cam_dist }, at = { 0.0f, 0.0f, 0.0f }, up = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &at, &up);
        sceGumRotateX(-tilt_deg * (M_PI / 180.0f));
        sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
        sceGumRotateX(cam_lat * (M_PI / 180.0f));
        sceGumRotateY(-cam_lon * (M_PI / 180.0f));

        if (sky_blend < 0.45f) {
        LineVertex *stars = (LineVertex *)sceGuGetMemory(240 * sizeof(LineVertex));
        for (int st = 0; st != 240; ++st) {
            float slon = (float)((st * 73) % 360) - 180.0f;
            float slat = (float)((st * 41) % 180) - 90.0f;
            stars[st].color = !(st & 1) ? 0xFFAAC4E8 : 0xFFFFFFFF;
            lonlat_to_xyz(slon, slat, 10.5f, &stars[st].x, &stars[st].y, &stars[st].z);
        }
        sceGumDrawArray(GU_POINTS, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 240, 0, stars);
        }

        if (g_cfg_atmo) {
            sceGuEnable(GU_BLEND);
            sceGumPushMatrix(); sceGumLoadIdentity();
            float rim_r = 1.0f / cosf(asinf(1.0f / cam_dist));
            if (rim_r > 1.04f) rim_r = 1.04f;
            LineVertex *halo = (LineVertex *)sceGuGetMemory(130 * sizeof(LineVertex));
            for (int k = 0; k != 65; ++k) {
                float ang = ((float)k / 64.0f) * 2.0f * M_PI;
                float ca = cosf(ang), sa = sinf(ang);
                halo[k*2].color   = 0xBBFFAE44; halo[k*2].x   = (rim_r * 0.985f) * ca; halo[k*2].y   = (rim_r * 0.985f) * sa; halo[k*2].z   = -0.02f;
                halo[k*2+1].color = 0x00FF5508; halo[k*2+1].x = (rim_r * 1.065f) * ca; halo[k*2+1].y = (rim_r * 1.065f) * sa; halo[k*2+1].z = -0.02f;
            }
            sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 130, 0, halo);
            sceGumPopMatrix();
            sceGuDisable(GU_BLEND);
        }

        float cam_dir[3];
        lonlat_to_xyz(cam_lon, cam_lat, 1.0f, &cam_dir[0], &cam_dir[1], &cam_dir[2]);
        float cull_cos = (cam_dist > 1.45f) ? -0.35f : ((cam_dist > 1.12f) ? 0.35f : 0.72f);

        if (g_has_hd_world) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuTexMode(GU_PSM_5650, 0, 0, 1);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
            sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            for (int s = 0; s != 32; ++s) {
                if (!g_world_tiles[s]) continue;
                float d = g_world_center[s][0]*cam_dir[0] + g_world_center[s][1]*cam_dir[1] + g_world_center[s][2]*cam_dir[2];
                if (d < cull_cos) continue;
                sceGuTexImage(0, 512, 512, 512, g_world_tiles[s]);
                sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, V_PER_SEC, 0, g_world_verts[s]);
            }

            if (g_pak_fd >= 0 && cam_dist < 1.95f) {
                sceGuDepthMask(GU_TRUE);
                int z_levels[4] = { 0, 0, 0, 0 };
                int z_cnt = 0;
                if (cam_dist < 1.95f) z_levels[z_cnt++] = (cam_dist < 1.45f) ? 6 : 5;
                if (cam_dist < 1.32f) z_levels[z_cnt++] = 8;
                if (cam_dist < 1.12f) z_levels[z_cnt++] = 10;
                if (cam_dist < 1.035f) z_levels[z_cnt++] = 12;

                float rlat = cam_lat * (M_PI / 180.0f);
                for (int zi = 0; zi != z_cnt; ++zi) {
                    int z = z_levels[zi];
                    int n = 1 << z;
                    int cx = (int)((cam_lon + 180.0f) / 360.0f * (float)n);
                    int cy = (int)((1.0f - logf(tanf(rlat) + 1.0f / cosf(rlat)) / M_PI) * 0.5f * (float)n);
                    int rad = (z <= 6) ? 2 : 1;
                    for (int dy = -rad; dy <= rad; ++dy) {
                        int ty = cy + dy;
                        if (ty < 0 || ty >= n) continue;
                        for (int dx = -rad; dx <= rad; ++dx) {
                            int tx = (cx + dx + n) % n;
                            uint16_t *tex = stream_tile_256(z, tx, ty);
                            if (tex) {
                                float z_lift = (z == 12) ? 0.0028f : ((z == 10) ? 0.0018f : ((z == 8) ? 0.0010f : 0.0005f));
                                draw_streamed_tile_3d(z, tx, ty, tex, z_lift);
                            }
                        }
                    }
                }
                sceGuDepthMask(GU_FALSE);
            }
            sceGuDisable(GU_TEXTURE_2D);
        }

        /* Pass A: 1024x512 NASA Night City Lights (Additiv auf der Nacht- & Daemmerungsseite) */
        if (g_cfg_sun && g_cfg_lights && g_lights_tex) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuEnable(GU_BLEND);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0x00FFFFFF);
            sceGuTexMode(GU_PSM_4444, 0, 0, 1);
            sceGuTexImage(0, 1024, 512, 1024, g_lights_tex);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
            sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            EarthVertex *lv = (EarthVertex *)sceGuGetMemory(16 * 32 * 6 * sizeof(EarthVertex));
            int li = 0;
            for (int r = 0; r != 16; ++r) {
                float la0 = 90.0f - (float)r * (180.0f / 16.0f), la1 = 90.0f - (float)(r + 1) * (180.0f / 16.0f);
                float v0 = (float)r / 16.0f, v1 = (float)(r + 1) / 16.0f;
                for (int c = 0; c != 32; ++c) {
                    float lo0 = -180.0f + (float)c * (360.0f / 32.0f), lo1 = -180.0f + (float)(c + 1) * (360.0f / 32.0f);
                    float u0 = (float)c / 32.0f, u1 = (float)(c + 1) / 32.0f;
                    float lons[4] = { lo0, lo1, lo0, lo1 }, lats[4] = { la0, la0, la1, la1 };
                    float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                    EarthVertex q[4];
                    for (int k = 0; k != 4; ++k) {
                        float nx, ny, nz;
                        lonlat_to_xyz(lons[k], lats[k], 1.0f, &nx, &ny, &nz);
                        float rad = get_relief_r(lons[k], lats[k]) + 0.0029f;
                        q[k].x = nx * rad; q[k].y = ny * rad; q[k].z = nz * rad;
                        q[k].u = us[k]; q[k].v = vs[k];
                        float nd = nx*g_sun_vec[0] + ny*g_sun_vec[1] + nz*g_sun_vec[2];
                        int na = (nd < 0.05f) ? (int)((0.05f - nd) * 420.0f) : 0;
                        if (na > 235) na = 235;
                        q[k].color = ((uint32_t)na << 24) | 0x0055BBFFu;
                    }
                    lv[li]=q[0]; lv[li+1]=q[2]; lv[li+2]=q[1];
                    lv[li+3]=q[1]; lv[li+4]=q[2]; lv[li+5]=q[3];
                    li += 6;
                }
            }
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 16 * 32 * 6, 0, lv);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
            sceGuDisable(GU_BLEND);
            sceGuDisable(GU_TEXTURE_2D);
        }

        /* Pass A3: Blinn-Phong Specular Ocean Sun-Glint (Echtzeit-Sonnenreflexion auf den Meeren) */
        if (g_cfg_sun && cam_dist > 1.04f) {
            float hx = g_sun_vec[0] + cam_dir[0];
            float hy = g_sun_vec[1] + cam_dir[1];
            float hz = g_sun_vec[2] + cam_dir[2];
            float hlen = sqrtf(hx*hx + hy*hy + hz*hz);
            if (hlen > 0.001f) {
                hx /= hlen; hy /= hlen; hz /= hlen;
                float sun_cam = g_sun_vec[0]*cam_dir[0] + g_sun_vec[1]*cam_dir[1] + g_sun_vec[2]*cam_dir[2];
                if (sun_cam > -0.35f) {
                    sceGuEnable(GU_BLEND);
                    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0x00FFFFFF);
                    LineVertex *gv = (LineVertex *)sceGuGetMemory(18 * sizeof(LineVertex));
                    gv[0].x = hx * 1.0035f; gv[0].y = hy * 1.0035f; gv[0].z = hz * 1.0035f;
                    gv[0].color = 0x58B8E6FFu; /* Warmes Sonnen-Glanzzentrum */
                    float ux = -hy, uy = hx, uz = 0.0f;
                    float ulen = sqrtf(ux*ux + uy*uy);
                    if (ulen < 0.001f) { ux = 1.0f; uy = 0.0f; ulen = 1.0f; }
                    ux /= ulen; uy /= ulen;
                    float vx = hy*uz - hz*uy, vy = hz*ux - hx*uz, vz = hx*uy - hy*ux;
                    for (int k = 0; k <= 16; ++k) {
                        float ang = (float)k * (2.0f * (float)M_PI / 16.0f);
                        float ca = cosf(ang) * 0.24f, sa = sinf(ang) * 0.24f;
                        float px = hx + ux*ca + vx*sa, py = hy + uy*ca + vy*sa, pz = hz + uz*ca + vz*sa;
                        float plen = sqrtf(px*px + py*py + pz*pz);
                        gv[k + 1].x = (px / plen) * 1.0035f;
                        gv[k + 1].y = (py / plen) * 1.0035f;
                        gv[k + 1].z = (pz / plen) * 1.0035f;
                        gv[k + 1].color = 0x0088CCFFu;
                    }
                    sceGumDrawArray(GU_TRIANGLE_FAN, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 18, 0, gv);
                    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
                    sceGuDisable(GU_BLEND);
                }
            }
        }

        /* Pass A2: Polarlichter (Aurora Borealis & Australis auf der Nachtseite im Orbit) */
        if (g_cfg_sun && g_cfg_atmo && cam_dist > 1.08f) {
            sceGuEnable(GU_BLEND);
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0x00FFFFFF);
            for (int pole = 0; pole < 2; ++pole) {
                float base_lat = (pole == 0) ? 67.5f : -68.5f;
                LineVertex *av = (LineVertex *)sceGuGetMemory(66 * sizeof(LineVertex));
                for (int s_i = 0; s_i <= 32; ++s_i) {
                    float lon = -180.0f + (float)s_i * (360.0f / 32.0f);
                    float wave = sinf(lon * 0.14f + g_aurora_time + (float)pole * 2.1f) * 2.2f;
                    float lat0 = base_lat + wave - 1.8f;
                    float lat1 = base_lat + wave + 2.6f;
                    float nx, ny, nz;
                    lonlat_to_xyz(lon, base_lat, 1.0f, &nx, &ny, &nz);
                    float nd = nx*g_sun_vec[0] + ny*g_sun_vec[1] + nz*g_sun_vec[2];
                    int aa = (nd < 0.02f) ? (int)((0.02f - nd) * 210.0f) : 0;
                    if (aa > 135) aa = 135;
                    av[s_i*2].color = ((uint32_t)aa << 24) | 0x0066FF44u;
                    lonlat_to_xyz(lon, lat0, 1.0055f, &av[s_i*2].x, &av[s_i*2].y, &av[s_i*2].z);
                    av[s_i*2+1].color = 0x00AAFF22u;
                    lonlat_to_xyz(lon, lat1, 1.0125f, &av[s_i*2+1].x, &av[s_i*2+1].y, &av[s_i*2+1].z);
                }
                sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 66, 0, av);
            }
            sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
            sceGuDisable(GU_BLEND);
        }

        /* Pass B: Parallax Wolken-Bodenschatten direkt auf der Erdoberflaeche */
        if (g_cfg_atmo && g_cfg_clouds && g_cloud_tex && cam_dist > 1.015f) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuEnable(GU_BLEND);
            sceGuTexMode(GU_PSM_4444, 0, 0, 1);
            sceGuTexImage(0, 256, 128, 256, g_cloud_tex);
            sceGuTexWrap(GU_REPEAT, GU_CLAMP);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
            int s_alpha = (cam_dist > 1.15f) ? 0x48 : (int)(((cam_dist - 1.015f) / 0.135f) * 72.0f);
            uint32_t s_col = ((uint32_t)s_alpha << 24) | 0x00100C08u;
            EarthVertex *sv = (EarthVertex *)sceGuGetMemory(16 * 32 * 6 * sizeof(EarthVertex));
            int si = 0;
            for (int r = 0; r != 16; ++r) {
                float la0 = 90.0f - (float)r * (180.0f / 16.0f), la1 = 90.0f - (float)(r + 1) * (180.0f / 16.0f);
                float v0 = ((float)r / 16.0f) + 0.008f, v1 = ((float)(r + 1) / 16.0f) + 0.008f;
                for (int c = 0; c != 32; ++c) {
                    float lo0 = -180.0f + (float)c * (360.0f / 32.0f), lo1 = -180.0f + (float)(c + 1) * (360.0f / 32.0f);
                    float u0 = ((float)c / 32.0f) + g_cloud_drift - 0.008f, u1 = ((float)(c + 1) / 32.0f) + g_cloud_drift - 0.008f;
                    float lons[4] = { lo0, lo1, lo0, lo1 }, lats[4] = { la0, la0, la1, la1 };
                    float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                    EarthVertex q[4];
                    for (int k = 0; k != 4; ++k) {
                        lonlat_to_xyz(lons[k], lats[k], 1.0030f, &q[k].x, &q[k].y, &q[k].z);
                        q[k].u = us[k]; q[k].v = vs[k]; q[k].color = s_col;
                    }
                    sv[si]=q[0]; sv[si+1]=q[2]; sv[si+2]=q[1];
                    sv[si+3]=q[1]; sv[si+4]=q[2]; sv[si+5]=q[3];
                    si += 6;
                }
            }
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 16 * 32 * 6, 0, sv);
            sceGuTexWrap(GU_CLAMP, GU_CLAMP);
            sceGuDisable(GU_BLEND);
            sceGuDisable(GU_TEXTURE_2D);
        }

        /* Dynamische 3D-Wolkenschicht mit bewegtem Jetstream (ab 50 km Sichthoehe) */
        if (g_cfg_atmo && g_cfg_clouds && g_cloud_tex && cam_dist > 1.012f) {
            sceGuEnable(GU_TEXTURE_2D);
            sceGuEnable(GU_BLEND);
            sceGuTexMode(GU_PSM_4444, 0, 0, 1);
            sceGuTexImage(0, 256, 128, 256, g_cloud_tex);
            sceGuTexWrap(GU_REPEAT, GU_CLAMP);
            sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
            sceGuTexFilter(GU_LINEAR, GU_LINEAR);
            int c_alpha = (cam_dist > 1.15f) ? 0x99 : (int)(((cam_dist - 1.012f) / 0.138f) * 153.0f);
            uint32_t c_col = ((uint32_t)c_alpha << 24) | 0x00FFFFFFu;
            EarthVertex *cv = (EarthVertex *)sceGuGetMemory(16 * 32 * 6 * sizeof(EarthVertex));
            int ci = 0;
            for (int r = 0; r != 16; ++r) {
                float la0 = 90.0f - (float)r * (180.0f / 16.0f), la1 = 90.0f - (float)(r + 1) * (180.0f / 16.0f);
                float v0 = (float)r / 16.0f, v1 = (float)(r + 1) / 16.0f;
                for (int c = 0; c != 32; ++c) {
                    float lo0 = -180.0f + (float)c * (360.0f / 32.0f), lo1 = -180.0f + (float)(c + 1) * (360.0f / 32.0f);
                    float u0 = ((float)c / 32.0f) + g_cloud_drift, u1 = ((float)(c + 1) / 32.0f) + g_cloud_drift;
                    float lons[4] = { lo0, lo1, lo0, lo1 }, lats[4] = { la0, la0, la1, la1 };
                    float us[4] = { u0, u1, u0, u1 }, vs[4] = { v0, v0, v1, v1 };
                    EarthVertex q[4];
                    for (int k = 0; k != 4; ++k) {
                        lonlat_to_xyz(lons[k], lats[k], 1.0075f, &q[k].x, &q[k].y, &q[k].z);
                        q[k].u = us[k]; q[k].v = vs[k]; q[k].color = c_col;
                    }
                    cv[ci]=q[0]; cv[ci+1]=q[2]; cv[ci+2]=q[1];
                    cv[ci+3]=q[1]; cv[ci+4]=q[2]; cv[ci+5]=q[3];
                    ci += 6;
                }
            }
            sceGumDrawArray(GU_TRIANGLES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 16 * 32 * 6, 0, cv);
            sceGuTexWrap(GU_CLAMP, GU_CLAMP);
            sceGuDisable(GU_BLEND);
            sceGuDisable(GU_TEXTURE_2D);
        }

        /* Extrudierte 3D-Gebaeudebloecke & Wahrzeichen im Tiefflug */
        render_nextgen_landmarks(cam_dist);

        /* Hardware-Kantenglaettung (Subpixel-Antialiasing) fuer Autobahnen, Fluesse & GPX */
        sceGuEnable(GU_LINE_SMOOTH);
        sceGuEnable(GU_BLEND);
        if (g_cfg_vectors) {
            for (int v = 0; v != g_vec_count; ++v) {
                int cnt = g_vecs[v].count;
                if (cnt < 2) continue;
                if (g_vecs[v].ptype == 2) {
                    /* Schimmerndes 3D-Wasserband (Inn, Salzach, Donau, Isar, Alz, Rhein) */
                    float w_half = (cam_dist < 1.05f) ? 0.0022f : 0.0055f;
                    LineVertex *wv = (LineVertex *)sceGuGetMemory((size_t)(cnt * 2) * sizeof(LineVertex));
                    for (int k = 0; k != cnt; ++k) {
                        float shim = 0.78f + 0.22f * sinf(g_water_phase + (float)k * 1.3f);
                        uint8_t cr = (uint8_t)(48.0f * shim);
                        uint8_t cg = (uint8_t)(195.0f * shim);
                        uint8_t cb = (uint8_t)(255.0f * shim);
                        uint32_t wcol = 0xEE000000u | ((uint32_t)cb << 16) | ((uint32_t)cg << 8) | (uint32_t)cr;
                        float rad = get_relief_r(g_vecs[v].lon[k], g_vecs[v].lat[k]) + 0.0031f;
                        wv[k*2].color = wcol;
                        lonlat_to_xyz(g_vecs[v].lon[k] - w_half, g_vecs[v].lat[k], rad, &wv[k*2].x, &wv[k*2].y, &wv[k*2].z);
                        wv[k*2+1].color = wcol;
                        lonlat_to_xyz(g_vecs[v].lon[k] + w_half, g_vecs[v].lat[k], rad, &wv[k*2+1].x, &wv[k*2+1].y, &wv[k*2+1].z);
                    }
                    sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, cnt * 2, 0, wv);
                } else {
                    uint32_t col = (g_vecs[v].ptype == 1) ? 0xFF2288FFu : 0xFF00E5FFu;
                    LineVertex *lv = (LineVertex *)sceGuGetMemory((size_t)cnt * sizeof(LineVertex));
                    for (int k = 0; k != cnt; ++k) {
                        float rad = get_relief_r(g_vecs[v].lon[k], g_vecs[v].lat[k]) + 0.0033f;
                        lv[k].color = col;
                        lonlat_to_xyz(g_vecs[v].lon[k], g_vecs[v].lat[k], rad, &lv[k].x, &lv[k].y, &lv[k].z);
                    }
                    sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, cnt, 0, lv);
                }
            }
        }

        if (g_cfg_gpx && g_gpx_count > 1) {
            LineVertex *gv = (LineVertex *)sceGuGetMemory((size_t)g_gpx_count * sizeof(LineVertex));
            for (int k = 0; k != g_gpx_count; ++k) {
                float rad = get_relief_r(g_gpx_lon[k], g_gpx_lat[k]) + 0.0036f;
                gv[k].color = 0xFF44FF66u;
                lonlat_to_xyz(g_gpx_lon[k], g_gpx_lat[k], rad, &gv[k].x, &gv[k].y, &gv[k].z);
            }
            sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, g_gpx_count, 0, gv);
        }

        if (g_meas_active && g_meas_count > 0) {
            int total_v = g_meas_count + 1;
            LineVertex *mv = (LineVertex *)sceGuGetMemory((size_t)total_v * sizeof(LineVertex));
            for (int k = 0; k < g_meas_count; ++k) {
                float rad = get_relief_r(g_meas_lon[k], g_meas_lat[k]) + 0.0042f;
                mv[k].color = g_meas_closed ? 0xFF44FF88u : 0xFF8AB4F8u;
                lonlat_to_xyz(g_meas_lon[k], g_meas_lat[k], rad, &mv[k].x, &mv[k].y, &mv[k].z);
            }
            float last_lo = g_meas_closed ? g_meas_lon[0] : cam_lon;
            float last_la = g_meas_closed ? g_meas_lat[0] : cam_lat;
            float last_rad = get_relief_r(last_lo, last_la) + 0.0042f;
            mv[g_meas_count].color = g_meas_closed ? 0xFF44FF88u : 0xFF00E5FFu;
            lonlat_to_xyz(last_lo, last_la, last_rad, &mv[g_meas_count].x, &mv[g_meas_count].y, &mv[g_meas_count].z);
            sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, total_v, 0, mv);
        }
        if (ruler_state > 0) {
            float end_lon = (ruler_state == 1) ? cam_lon : r_lon_b;
            float end_lat = (ruler_state == 1) ? cam_lat : r_lat_b;
            LineVertex *rl = (LineVertex *)sceGuGetMemory(17 * sizeof(LineVertex));
            for (int k = 0; k != 17; ++k) {
                float t = (float)k / 16.0f;
                float lo = r_lon_a + t * (end_lon - r_lon_a);
                float la = r_lat_a + t * (end_lat - r_lat_a);
                float rad = get_relief_r(lo, la) + 0.0040f;
                rl[k].color = 0xFF00FFFFu;
                lonlat_to_xyz(lo, la, rad, &rl[k].x, &rl[k].y, &rl[k].z);
            }
            sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 17, 0, rl);
        }

        if (g_cfg_grid) {
            for (int gl = -60; gl != 90; gl += 30) {
                LineVertex *gv = (LineVertex *)sceGuGetMemory(37 * sizeof(LineVertex));
                for (int i = 0; i != 37; ++i) {
                    gv[i].color = 0x5588AACC;
                    lonlat_to_xyz(-180.0f + (float)i * 10.0f, (float)gl, 1.003f, &gv[i].x, &gv[i].y, &gv[i].z);
                }
                sceGumDrawArray(GU_LINE_STRIP, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 37, 0, gv);
            }
        }
        sceGuDisable(GU_FOG);
        sceGuFinish(); sceGuSync(0, 0);

        g_fb16 = (uint16_t *)(0x44000000u + (uint32_t)fbp0);

        int mid_x = vp_x + (vp_w / 2), mid_y = vp_y + (vp_h / 2);
        ui_rect(mid_x - 4, mid_y, 9, 1, 0xAAFFFFFF);
        ui_rect(mid_x, mid_y - 4, 1, 9, 0xAAFFFFFF);

        if (ruler_state > 0) {
            float end_lon = (ruler_state == 1) ? cam_lon : r_lon_b;
            float end_lat = (ruler_state == 1) ? cam_lat : r_lat_b;
            float dist_km = calc_haversine_km(r_lon_a, r_lat_a, end_lon, end_lat);
            int brg = calc_bearing_deg(r_lon_a, r_lat_a, end_lon, end_lat);
            int dh = estimate_elev_m(end_lon, end_lat) - estimate_elev_m(r_lon_a, r_lat_a);
            ui_panel(vp_x + 8, vp_y + 8, 250, 26, 0xFF182230, 0xFF00FFFF);
            char r1[48], r2[48];
            snprintf(r1, sizeof(r1), "Lineal: %.2f km | Kurs: %03d deg", dist_km, brg);
            snprintf(r2, sizeof(r2), "Hoehendiff: %+d m | [Quadrat] %s", dh, (ruler_state == 1) ? "Punkt B" : "Aus");
            ui_text(vp_x + 14, vp_y + 12, r1, 0xFF00FFFF);
            ui_text(vp_x + 14, vp_y + 22, r2, 0xFFDDDDDD);
        }

        if (g_cfg_labels) {
            for (int i = 0; i != DB_PLACE_COUNT; ++i) {
                if (cam_dist > (G_DB_PLACES[i].dist + 0.45f) && i != 0 && i != 10 && i != 22 && i != 32) continue;
                float rlo = (G_DB_PLACES[i].lon - cam_lon) * (M_PI / 180.0f);
                float rla = G_DB_PLACES[i].lat * (M_PI / 180.0f), cla = cam_lat * (M_PI / 180.0f);
                float x1 = cosf(rla) * sinf(rlo);
                float y1 = sinf(rla) * cosf(cla) - cosf(rla) * cosf(rlo) * sinf(cla);
                float z1 = sinf(rla) * sinf(cla) + cosf(rla) * cosf(rlo) * cosf(cla);
                if (z1 > 0.15f) {
                    float tr = tilt_deg * (M_PI / 180.0f);
                    float y2 = y1 * cosf(tr) + z1 * sinf(tr);
                    float z2 = cam_dist - (-y1 * sinf(tr) + z1 * cosf(tr));
                    if (z2 > 0.002f) {
                        float f = 1.0f / tanf(23.0f * (M_PI / 180.0f));
                        float asp = (float)vp_w / (float)vp_h;
                        int sx2 = vp_x + (vp_w / 2) + (int)((x1 * f / (asp * z2)) * (vp_w * 0.5f));
                        int sy2 = vp_y + (vp_h / 2) - (int)((y2 * f / z2) * (vp_h * 0.5f));
                        if (sx2 > vp_x && sx2 < 468 && sy2 > (vp_y + 2) && sy2 < 248) {
                            ui_rect(sx2 - 1, sy2 - 1, 3, 3, 0xFF00FFFF);
                            ui_text(sx2 + 4, sy2 - 3, G_DB_PLACES[i].name, 0xFFFFFFFF);
                        }
                    }
                }
            }
        }

        if (g_cfg_saved_msg > 0) g_cfg_saved_msg--;
        uint32_t m3_surf = 0xEB24201Fu, m3_surf2 = 0xF22E2A28u, m3_blue = 0xFFF8B48Au, m3_txt = 0xFFE3E3E3u, m3_sub = 0xFFC5C7C4u;

        if (g_m3_streetview) {
            ui_rect(0, 0, 480, 142, 0xFF885533u); ui_rect(0, 142, 480, 130, 0xFF3A3632u);
            ui_panel(218, 214, 44, 18, 0xCCFFFFFFu, m3_blue); ui_text(229, 219, "^ VOR", 0xFF111111u);
            ui_panel(8, 8, 134, 18, m3_surf, m3_blue); ui_text(14, 13, "<- 360 Street View [O]", m3_txt);
            char sv_info[48]; snprintf(sv_info, sizeof(sv_info), "%s | %03d deg", G_DB_PLACES[g_m3_selected_idx].name, (int)g_m3_sv_yaw);
            ui_panel(250, 8, 222, 18, m3_surf, m3_sub); ui_text(256, 13, sv_info, m3_txt);
            ui_text(135, 254, "[Stick/L/R] 360 Rundumblick  [Hoch] Weiter  [O] Zurueck", m3_txt);
        } else {
            ui_panel(10, 6, 460, 18, m3_surf, 0xFF42454Au);
            ui_rect(15, 9, 12, 12, m3_blue); ui_text(18, 11, "G", 0xFF1A1C1Eu);
            char shint[64]; snprintf(shint, sizeof(shint), "In Google Earth suchen: %.24s [Tri]", G_DB_PLACES[g_m3_selected_idx].name);
            ui_text(33, 11, shint, m3_sub);
            ui_rect(444, 8, 22, 14, m3_blue); ui_text(448, 11, "MG", 0xFF1A1C1Eu);

            ui_panel(424, 28, 46, 16, g_m3_layers_open ? m3_blue : m3_surf, m3_blue);
            ui_text(429, 32, "Ebenen", g_m3_layers_open ? 0xFF1A1C1Eu : m3_txt);

            int nav_y = (g_m3_sheet_mode > 0) ? 116 : 162;
            char cmp_s[16]; snprintf(cmp_s, sizeof(cmp_s), "N %03d", (int)(g_flight_sim ? g_flight_hdg : g_cam_heading));
            ui_panel(424, nav_y, 46, 15, m3_surf, 0xFF42454Au); ui_text(429, nav_y + 4, cmp_s, m3_blue);
            ui_panel(424, nav_y + 18, 46, 15, (tilt_deg > 5.0f) ? m3_blue : m3_surf, 0xFF42454Au);
            ui_text(437, nav_y + 22, (tilt_deg > 5.0f) ? "3D" : "2D", (tilt_deg > 5.0f) ? 0xFF1A1C1Eu : m3_txt);
            ui_panel(424, nav_y + 36, 46, 15, m3_surf, 0xFF42454Au); ui_text(432, nav_y + 40, "Home", m3_txt);
            ui_panel(424, nav_y + 54, 46, 15, g_m3_pegman_mode ? m3_blue : m3_surf, 0xFF42454Au);
            ui_text(432, nav_y + 58, "360", g_m3_pegman_mode ? 0xFF1A1C1Eu : m3_txt);

            int alt_m = (int)((cam_dist - 1.0f) * 6371000.0f);
            char bstat[64];
            fps_frames++;
            uint64_t now_tk = 0; sceRtcGetCurrentTick(&now_tk);
            if (fps_tick_res > 0 && (now_tk - fps_last_tick) >= fps_tick_res) {
                fps_now = fps_frames; fps_frames = 0; fps_last_tick = now_tk;
            }
            if (g_m3_imperial) snprintf(bstat, sizeof(bstat), "%d FPS | %d ft | %.3f,%.3f | GE+VFPU", fps_now, (int)(alt_m * 3.28084f), cam_lat, cam_lon);
            else               snprintf(bstat, sizeof(bstat), "%d FPS | %d m | %.2f,%.2f | PAK:%lu", fps_now, alt_m, cam_lat, cam_lon, (unsigned long)g_pak_count);
            ui_rect(8, 256, 344, 12, 0xAA101214u); ui_text(12, 258, bstat, m3_sub);
        }
                if (g_meas_active) {
            float total_km = 0.0f;
            for (int i = 0; i + 1 < g_meas_count; ++i) total_km += calc_haversine_km(g_meas_lon[i], g_meas_lat[i], g_meas_lon[i+1], g_meas_lat[i+1]);
            if (g_meas_count > 0 && !g_meas_closed) total_km += calc_haversine_km(g_meas_lon[g_meas_count-1], g_meas_lat[g_meas_count-1], cam_lon, cam_lat);
            if (g_meas_closed && g_meas_count >= 3) total_km += calc_haversine_km(g_meas_lon[g_meas_count-1], g_meas_lat[g_meas_count-1], g_meas_lon[0], g_meas_lat[0]);
            ui_panel(10, 28, 326, 32, m3_surf2, m3_blue);
            char m1[64];
            if (g_meas_closed) { float a_km2 = m3_calc_polygon_area_km2(); snprintf(m1, sizeof(m1), "Polygon Umfang: %.2f km | Flaeche: %.2f km2 (%.0f ha)", total_km, a_km2, a_km2 * 100.0f); }
            else snprintf(m1, sizeof(m1), "Entfernung: %.2f km (%.2f mi) | Punkte: %d", total_km, total_km * 0.621371f, g_meas_count);
            ui_text(16, 32, m1, m3_blue); ui_text(16, 44, "[X] Punkt setzen  [Tri] Rueckgaengig  [O] Fertig", m3_txt);
        }
        if (g_m3_timelapse_ui && !g_m3_streetview) {
            ui_panel(10, 224, 406, 28, m3_surf2, m3_blue);
            char tls[64]; snprintf(tls, sizeof(tls), "TIMELAPSE %d  [L/R] Jahr  [Vi-Eck] Play/Pause", g_m3_year);
            ui_text(18, 228, tls, m3_txt); ui_rect(18, 241, 388, 4, 0xFF42454Au);
            int sx = 18 + ((g_m3_year - 1984) * 380) / 42;
            ui_rect(18, 241, sx - 18, 4, m3_blue); ui_rect(sx - 3, 238, 6, 10, 0xFFFFFFFFu);
        }
        if (g_proj_slide_mode && g_proj_count > 0) {
            ui_panel(10, 216, 406, 36, m3_surf2, m3_blue);
            char slt[64]; snprintf(slt, sizeof(slt), "Praesentation (%d/%d): %s", g_proj_slide_idx + 1, g_proj_count, g_proj_pins[g_proj_slide_idx].name);
            ui_text(18, 221, slt, m3_blue); ui_text(18, 235, "[Links] Zurueck  [Rechts/X] Naechste Folie  [O] Beenden", m3_txt);
        }
        if (g_m3_layers_open) {
            ui_panel(180, 46, 290, 148, m3_surf2, m3_blue);
            ui_text(190, 52, "Kartenstil & Ebenen (Android M3)", m3_blue);
            const char *li[9] = { "Preset: Uebersichtlich (Pur)", "Preset: Erkunden (Grenzen/Orte)", "Preset: Alles (3D/GPX/Wolken)", "Preset: Benutzerdefiniert", "3D-Gebaeude & Burgen", "Animierte 3D-Wolken", "Gitternetzlinien (Lat/Lon)", "Pegman 360-Fotosphaeren", "Historische Bilder (Timelapse)" };
            for (int r = 0; r < 9; ++r) {
                int ry = 66 + r * 13;
                if (r == sub_cur) ui_rect(184, ry - 1, 282, 11, 0xFF3A4454u);
                int act = (r < 4 && g_m3_style_preset == r) || (r == 4 && g_cfg_buildings) || (r == 5 && g_cfg_clouds) || (r == 6 && g_cfg_grid) || (r == 7 && g_m3_pegman_mode) || (r == 8 && g_m3_timelapse_ui);
                ui_text(190, ry, li[r], (r == sub_cur) ? m3_blue : m3_txt);
                ui_text(436, ry, act ? "[AN]" : "", act ? 0xFF66FF88u : m3_sub);
            }
        }
        if (g_m3_account_open) {
            ui_panel(70, 32, 340, 142, m3_surf2, m3_blue);
            ui_text(82, 39, "Konto: Maxi Goetz (Lokales Offline-Profil)", m3_blue);
            const char *al[6] = { "Fluganimationen (Speed)", "Masseinheiten", "Koordinatenformat", "Echtzeit-Sonne (RTC)", "Einstellungen speichern", "App beenden" };
            const char *sn[3] = { "Sanft", "Normal", "Schnell" };
            char av[6][24];
            snprintf(av[0], 24, "%s", sn[g_cfg_camspeed % 3]); snprintf(av[1], 24, "%s", g_m3_imperial ? "Fuss / Meilen" : "Meter / km");
            snprintf(av[2], 24, "%s", g_cfg_dms ? "DMS" : "Dezimal"); snprintf(av[3], 24, "%s", g_cfg_rtc ? "Aktiv" : "Manuell");
            snprintf(av[4], 24, "%s", g_cfg_saved_msg > 0 ? "Gespeichert!" : "[X]"); snprintf(av[5], 24, "[X]");
            for (int r = 0; r < 6; ++r) {
                int ry = 58 + r * 16;
                if (r == opt_cur) ui_rect(76, ry - 2, 328, 13, 0xFF3A4454u);
                ui_text(84, ry, al[r], (r == opt_cur) ? m3_blue : m3_txt); ui_text(312, ry, av[r], (r == opt_cur) ? 0xFFFFFFFFu : m3_sub);
            }
            ui_text(84, 158, "Google Earth Android M3 v29.0 (GE-Shader + VFPU + SPAD)", m3_sub);
        }
        if (g_m3_sheet_mode > 0 && !g_meas_active && !g_proj_slide_mode) {
            ui_panel(10, 174, 406, 78, m3_surf2, m3_blue);
            const char *st[3] = { "Orts-Infokarte", "Projekte & KML", "Entdecken & Tools" };
            for (int t = 0; t < 3; ++t) { int sx = 18 + t * 132; if (g_m3_sheet_mode == t + 1) ui_rect(sx - 4, 177, 124, 13, m3_blue); ui_text(sx, 180, st[t], (g_m3_sheet_mode == t + 1) ? 0xFF1A1C1Eu : m3_sub); }
            if (g_m3_sheet_mode == 1) {
                const OfflinePlace *pl = &G_DB_PLACES[g_m3_selected_idx];
                char hd[64], ur[64]; snprintf(hd, sizeof(hd), "%s (%s | %d m)", pl->name, pl->cat, pl->elev_m); snprintf(ur, sizeof(ur), "@%.3f,%.3f,%da,%.0fh,%.0ft", pl->lat, pl->lon, pl->elev_m, g_cam_heading, tilt_deg);
                ui_text(18, 195, hd, 0xFFFFFFFFu); ui_text(18, 206, ur, m3_sub);
                const char *ac[4] = { "Hinfliegen", "Pin speichern", "3D/2D Kippen", "360 View" };
                for (int a = 0; a < 4; ++a) { int axp = 18 + a * 98; if (g_m3_sheet_cur == a) ui_rect(axp - 3, 222, 92, 14, m3_blue); ui_text(axp, 225, ac[a], (g_m3_sheet_cur == a) ? 0xFF1A1C1Eu : m3_txt); }
            } else if (g_m3_sheet_mode == 2) {
                char pi[64]; snprintf(pi, sizeof(pi), "Projekt: %d Pins (ms0:/EARTH/projekt_m3.kml)", g_proj_count); ui_text(18, 195, pi, 0xFFFFFFFFu);
                const char *pa[4] = { "+ Ansicht erfassen", "Praesentation", "KML Export", "Home (Haiming)" };
                for (int a = 0; a < 4; ++a) { int axp = 18 + a * 98; if (g_m3_sheet_cur == a) ui_rect(axp - 3, 222, 92, 14, m3_blue); ui_text(axp, 225, pa[a], (g_m3_sheet_cur == a) ? 0xFF1A1C1Eu : m3_txt); }
            } else if (g_m3_sheet_mode == 3) {
                ui_text(18, 195, "Voyager & Werkzeuge: Lineal/Polygon, Zufall, Cockpit-Flug, Timelapse", 0xFFFFFFFFu);
                const char *ea[4] = { "Lineal / Flaeche", "Auf gut Glueck", "Flugsimulator", "Timelapse 1984" };
                for (int a = 0; a < 4; ++a) { int axp = 18 + a * 98; if (g_m3_sheet_cur == a) ui_rect(axp - 3, 222, 92, 14, m3_blue); ui_text(axp, 225, ea[a], (g_m3_sheet_cur == a) ? 0xFF1A1C1Eu : m3_txt); }
            }
        }
        if (g_flight_sim && ui_mode == 0) {
            uint32_t hg = 0xFF44FF66u; int ro = (int)(((float)((int)pad.Lx - 128) / 128.0f) * 18.0f);
            ui_rect(175, 136 - ro / 2, 48, 1, hg); ui_rect(257, 136 + ro / 2, 48, 1, hg);
            char hs[28], ss[28], as[28]; int am = (int)((cam_dist - 1.0f) * 6371000.0f);
            snprintf(hs, sizeof(hs), "HDG %03d DEG", (int)g_flight_hdg); snprintf(ss, sizeof(ss), "SPD %d KT", (int)g_flight_spd); snprintf(as, sizeof(as), "ALT %d M", am);
            ui_rect(196, 28, 88, 13, 0xAA08180Cu); ui_text(204, 31, hs, hg);
            ui_rect(12, 128, 84, 14, 0xAA08180Cu); ui_text(16, 131, ss, hg);
            ui_rect(384, 128, 84, 14, 0xAA08180Cu); ui_text(390, 131, as, hg);
        }
        if (ui_mode == 2) {
            ui_panel(30, 26, 420, 212, 0xFF141B26, 0xFF4A90E2);
            ui_rect(31, 27, 418, 18, 0xFF224B82);
            ui_text(40, 32, "GOOGLE EARTH PRO 2026 - EINSTELLUNGEN", 0xFFFFFFFF);
            if (g_cfg_saved_msg > 0) ui_text(320, 32, "[GESPEICHERT!]", 0xFF55FF88);

            /* 3 Kategorie-Reiter */
            const char *ctabs[3] = { "[L] Grafik & Licht", "Welt & Ebenen", "System & Steuerung [R]" };
            int cx_pos[3] = { 36, 184, 294 };
            for (int t = 0; t != 3; ++t) {
                int tw = (int)strlen(ctabs[t]) * 7 + 8;
                ui_rect(cx_pos[t], 49, tw, 15, (g_cfg_tab == t) ? 0xFF3A7BD5 : 0xFF1E293B);
                ui_text(cx_pos[t] + 4, 53, ctabs[t], (g_cfg_tab == t) ? 0xFFFFFFFF : 0xFF94A3B8);
            }
            ui_rect(36, 65, 408, 1, 0xFF3A7BD5);

            const char *labels[3][6] = {
                { "Farb- & Kontrast-Preset", "Echtzeit Tag/Nacht-Sonne", "Sonnenstand-Steuerung", "NASA Nacht-Stadtlichter", "3D-Wolken & Bodenschatten", "Atmosphaere & Himmel-Fog" },
                { "3D-Gebirgs-Relief (SRTM)", "3D-Gebaeude & Burgen", "Mikro-Terrain-Detail (256)", "Autobahnen & Fluesse", "GPX-Wandertrack (Inn)", "3D-Orts- & Gipfelnamen" },
                { "Kamera- & Zoom-Speed", "Koordinaten-Anzeige", "Seitenleiste links", "Sonne auf Jetzt (RTC)", "Einstellungen speichern", "Standardwerte laden" }
            };
            const char *pnames[3] = { "60 FPS", "Photoreal", "Vivid Pro" };
            const char *snames[3] = { "Sanft (0.5x)", "Normal (1.0x)", "Schnell (2.1x)" };
            const char *vals[3][6] = {
                { pnames[g_cfg_preset], g_cfg_sun ? "AN" : "AUS", g_cfg_rtc ? "PSP-Uhr" : "Manuell", g_cfg_lights ? "AN" : "AUS", g_cfg_clouds ? "AN" : "AUS", g_cfg_atmo ? "AN" : "AUS" },
                { g_cfg_relief ? "AN" : "AUS", g_cfg_buildings ? "AN" : "AUS", g_cfg_micro ? "AN" : "AUS", g_cfg_vectors ? "AN" : "AUS", g_cfg_gpx ? "AN" : "AUS", g_cfg_labels ? "AN" : "AUS" },
                { snames[g_cfg_camspeed], g_cfg_dms ? "Grad/Min/Sek" : "Dezimal", g_cfg_sidebar ? "Ein" : "Aus", "Ausfuehren", "Jetzt sichern", "Zuruecksetzen" }
            };

            for (int r = 0; r != 6; ++r) {
                int ry = 74 + r * 22;
                if (r == opt_cur) {
                    ui_rect(38, ry - 3, 404, 18, 0xFF233858);
                    ui_rect(38, ry - 3, 3, 18, 0xFF38BDF8);
                }
                ui_text(48, ry + 2, labels[g_cfg_tab][r], (r == opt_cur) ? 0xFFFFFFFF : 0xFFCBD5E1);

                const char *vstr = vals[g_cfg_tab][r];
                int vw = (int)strlen(vstr) * 7 + 12;
                int vx = 436 - vw;
                uint32_t badge_bg = (strcmp(vstr, "AUS") == 0 || strcmp(vstr, "Aus") == 0) ? 0xFF3B2328 : 0xFF1B4332;
                uint32_t badge_fg = (strcmp(vstr, "AUS") == 0 || strcmp(vstr, "Aus") == 0) ? 0xFFF87171 : 0xFF4ADE80;
                ui_rect(vx, ry - 1, vw, 14, badge_bg);
                ui_text(vx + 6, ry + 2, vstr, badge_fg);
            }

            ui_rect(31, 216, 418, 21, 0xFF0F172A);
            ui_text(40, 223, "[L/R] Reiter  [Hoch/Runter] Punkt  [X/Links/Rechts] Aendern  [O] Speichern", 0xFF94A3B8);
        }

        if (ui_mode == 3) {
            ui_panel(44, 24, 392, 222, 0xFFF4F6FA, 0xFF3366AA);
            ui_rect(45, 25, 390, 14, 0xFF3366AA);
            char hdr_db[64];
            snprintf(hdr_db, sizeof(hdr_db), "Offline-Reiseziele (%d/%d) - Kategorie: %s", place_cur + 1, DB_PLACE_COUNT, G_DB_PLACES[place_cur].cat);
            ui_text(52, 28, hdr_db, 0xFFFFFFFF);
            int page_start = (place_cur / 11) * 11;
            for (int r = 0; r != 11 && page_start + r < DB_PLACE_COUNT; ++r) {
                int idx = page_start + r;
                int py = 44 + r * 16;
                if (idx == place_cur) ui_rect(50, py - 2, 380, 13, 0xFFCFE4FF);
                char line[64];
                snprintf(line, sizeof(line), "%-25s %4dm  %.2fN %.2fE", G_DB_PLACES[idx].name, G_DB_PLACES[idx].elev_m, G_DB_PLACES[idx].lat, G_DB_PLACES[idx].lon);
                ui_text(54, py, line, (idx == place_cur) ? 0xFF003388 : 0xFF111111);
            }
            ui_text(52, 228, "[Hoch/Runter] Ort   [Links/Rechts] Seite   [X] Hinfliegen   [O] Zurueck", 0xFF444444);
        }

        ui_rect(0, 256, 480, 16, 0xFF14100C);
        float sight_km = (cam_dist - 1.0f) * 6371.0f;
        char sbar[72];
        if (g_cfg_dms) {
            int lad = (int)fabsf(cam_lat), lam = (int)((fabsf(cam_lat) - lad) * 60.0f);
            float las = ((fabsf(cam_lat) - lad) * 60.0f - lam) * 60.0f;
            int lod = (int)fabsf(cam_lon), lom = (int)((fabsf(cam_lon) - lod) * 60.0f);
            float los = ((fabsf(cam_lon) - lod) * 60.0f - lom) * 60.0f;
            snprintf(sbar, sizeof(sbar), "%d deg %02d'%04.1f\"%c %d deg %02d'%04.1f\"%c | Sicht %.1fkm | [Quad]Lineal",
                     lad, lam, las, cam_lat >= 0 ? 'N' : 'S', lod, lom, los, cam_lon >= 0 ? 'O' : 'W', sight_km);
        } else {
            snprintf(sbar, sizeof(sbar), "%.4fN %.4fE | Sicht %.1fkm | PAK:%lu | [Quad]Lineal [Tri]Orte", cam_lat, cam_lon, sight_km, (unsigned long)g_pak_count);
        }
        ui_text(6, 260, sbar, 0xFFDDDDDD);

        if (pr & PSP_CTRL_NOTE) save_psp_screenshot_bmp(g_fb16);
        if (g_shot_toast > 0) {
            g_shot_toast--;
            ui_panel(118, 124, 244, 22, 0xEE182434u, 0xFF44FF88u);
            ui_text(126, 131, g_shot_msg, 0xFF44FF88u);
        }
        sceKernelDcacheWritebackInvalidateAll();
        sceDisplayWaitVblankStart();
        fbp0 = sceGuSwapBuffers();
    }

    for (int i = 0; i != 32; ++i) if (g_world_tiles[i]) free(g_world_tiles[i]);
    for (int i = 0; i != LRU_SLOTS; ++i) if (g_lru[i].tex) free(g_lru[i].tex);
    if (g_pak_index) free(g_pak_index);
    if (g_pak_fd >= 0) sceIoClose(g_pak_fd);
    sceGuTerm(); sceKernelExitGame(); return 0;
}
