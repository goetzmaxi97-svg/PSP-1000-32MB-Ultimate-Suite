#ifndef EARTH_XML_H
#define EARTH_XML_H

#include <pspiofilemgr.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_XML_FILES   16
#define MAX_XML_SHAPES  64
#define MAX_SHAPE_PTS   128
#define MAX_PLACEMARKS  40

typedef struct { float x, y, z; } GeoPt;

typedef struct {
    char name[24];
    int is_closed, is_svg_2d, num_pts;
    uint32_t color;
    GeoPt pts[MAX_SHAPE_PTS];
} XmlShape;

typedef struct {
    char name[24];
    float lon, lat, alt;
} XmlPlacemark;

typedef struct {
    char files[MAX_XML_FILES][48];
    int file_count, cur_file, shape_count, pm_count;
    XmlShape shapes[MAX_XML_SHAPES];
    XmlPlacemark pms[MAX_PLACEMARKS];
} EarthXmlDoc;

static EarthXmlDoc g_xml_doc;

static void xml_create_sample_if_empty(void) {
    sceIoMkdir("ms0:/EARTH", 0777);
    SceUID dfd = sceIoDopen("ms0:/EARTH");
    int found = 0;
    if (dfd >= 0) {
        SceIoDirent ent; memset(&ent, 0, sizeof(ent));
        while (sceIoDread(dfd, &ent) > 0) {
            if (strstr(ent.d_name, ".xml") || strstr(ent.d_name, ".kml") || strstr(ent.d_name, ".svg") ||
                strstr(ent.d_name, ".XML") || strstr(ent.d_name, ".KML") || strstr(ent.d_name, ".SVG")) {
                found = 1; break;
            }
            memset(&ent, 0, sizeof(ent));
        }
        sceIoDclose(dfd);
    }
    if (!found) {
        const char *sample =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<kml><Document><name>Europa_3D_2026.xml</name>\n"
            "  <Placemark><name>Bukarest</name><Point><coordinates>26.10,44.42,1200</coordinates></Point></Placemark>\n"
            "  <Placemark><name>Muenchen</name><Point><coordinates>11.58,48.13,1500</coordinates></Point></Placemark>\n"
            "  <Placemark><name>Wien</name><Point><coordinates>16.37,48.20,1100</coordinates></Point></Placemark>\n"
            "  <Placemark><name>Rom</name><Point><coordinates>12.49,41.90,900</coordinates></Point></Placemark>\n"
            "  <Placemark><name>London</name><Point><coordinates>-0.12,51.50,1400</coordinates></Point></Placemark>\n"
            "  <Placemark><name>Trans-Europa-3D</name><LineString><coordinates>\n"
            "    -0.12,51.50,800 2.35,48.85,900 8.54,47.37,1400 11.58,48.13,1500 16.37,48.20,1100 26.10,44.42,1200\n"
            "  </coordinates></LineString></Placemark>\n"
            "</Document></kml>\n";
        SceUID fd = sceIoOpen("ms0:/EARTH/Europa_3D_2026.xml", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0) { sceIoWrite(fd, sample, strlen(sample)); sceIoClose(fd); }
    }
}

static void xml_scan_folder(void) {
    xml_create_sample_if_empty();
    g_xml_doc.file_count = 0;
    SceUID dfd = sceIoDopen("ms0:/EARTH");
    if (dfd < 0) return;
    SceIoDirent ent; memset(&ent, 0, sizeof(ent));
    while (sceIoDread(dfd, &ent) > 0 && g_xml_doc.file_count < MAX_XML_FILES) {
        if (ent.d_name[0] == '.') { memset(&ent, 0, sizeof(ent)); continue; }
        if (strstr(ent.d_name, ".xml") || strstr(ent.d_name, ".kml") || strstr(ent.d_name, ".svg") ||
            strstr(ent.d_name, ".XML") || strstr(ent.d_name, ".KML") || strstr(ent.d_name, ".SVG")) {
            strncpy(g_xml_doc.files[g_xml_doc.file_count], ent.d_name, 47);
            g_xml_doc.files[g_xml_doc.file_count][47] = 0;
            g_xml_doc.file_count++;
        }
        memset(&ent, 0, sizeof(ent));
    }
    sceIoDclose(dfd);
}

static void parse_coord_list(const char *p, const char *end, XmlShape *sh, int is_2d) {
    sh->num_pts = 0; sh->is_svg_2d = is_2d;
    while (p < end && sh->num_pts < MAX_SHAPE_PTS) {
        while (p < end && !isdigit((unsigned char)*p) && *p != '-' && *p != '.') p++;
        if (p >= end) break;
        char *n1 = NULL, *n2 = NULL, *n3 = NULL;
        float v1 = strtof(p, &n1);
        if (!n1 || n1 == p) break;
        p = n1;
        while (p < end && (*p == ',' || isspace((unsigned char)*p))) p++;
        float v2 = strtof(p, &n2);
        if (!n2 || n2 == p) break;
        p = n2;
        float v3 = 0.0f;
        if (p < end && *p == ',') {
            p++;
            v3 = strtof(p, &n3);
            if (n3) p = n3;
        }
        sh->pts[sh->num_pts].x = v1;
        sh->pts[sh->num_pts].y = v2;
        sh->pts[sh->num_pts].z = v3;
        sh->num_pts++;
    }
}

static void xml_load_file(int idx) {
    g_xml_doc.shape_count = 0; g_xml_doc.pm_count = 0;
    if (g_xml_doc.file_count <= 0) return;
    if (idx < 0) idx = g_xml_doc.file_count - 1;
    if (idx >= g_xml_doc.file_count) idx = 0;
    g_xml_doc.cur_file = idx;

    char path[96]; snprintf(path, sizeof(path), "ms0:/EARTH/%.47s", g_xml_doc.files[idx]);
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0) return;
    static char buf[65536];
    int r = sceIoRead(fd, buf, sizeof(buf) - 1); sceIoClose(fd);
    if (r <= 0) return;
    buf[r] = 0;

    const uint32_t pal[5] = { 0xFF38F0FF, 0xFF55FF66, 0xFFFFB838, 0xFFFF55BB, 0xFF66FFFF };
    const char *cur = buf;
    while ((cur = strstr(cur, "<coordinates>")) != NULL && g_xml_doc.shape_count < MAX_XML_SHAPES) {
        const char *cs = cur + 13, *ce = strstr(cs, "</coordinates>");
        if (!ce) break;
        XmlShape *sh = &g_xml_doc.shapes[g_xml_doc.shape_count];
        memset(sh, 0, sizeof(*sh));
        sh->color = pal[g_xml_doc.shape_count % 5];
        parse_coord_list(cs, ce, sh, 0);
        if (sh->num_pts == 1 && g_xml_doc.pm_count < MAX_PLACEMARKS) {
            XmlPlacemark *pm = &g_xml_doc.pms[g_xml_doc.pm_count];
            snprintf(pm->name, sizeof(pm->name), "Pin_%d", g_xml_doc.pm_count + 1);
            const char *sc = cs - 13;
            for (int k = 0; k < 140 && sc > buf; ++k, --sc) {
                if (strncmp(sc, "<name>", 6) == 0) {
                    const char *ne = strstr(sc + 6, "</name>");
                    if (ne && (ne - (sc + 6)) < 23) {
                        int ln = (int)(ne - (sc + 6));
                        memcpy(pm->name, sc + 6, ln); pm->name[ln] = 0;
                    }
                    break;
                }
            }
            pm->lon = sh->pts[0].x; pm->lat = sh->pts[0].y; pm->alt = sh->pts[0].z;
            g_xml_doc.pm_count++;
        } else if (sh->num_pts >= 2) {
            g_xml_doc.shape_count++;
        }
        cur = ce + 14;
    }
    cur = buf;
    while ((cur = strstr(cur, "points=\"")) != NULL && g_xml_doc.shape_count < MAX_XML_SHAPES) {
        const char *ps = cur + 8, *pe = strchr(ps, '"');
        if (!pe) break;
        XmlShape *sh = &g_xml_doc.shapes[g_xml_doc.shape_count];
        memset(sh, 0, sizeof(*sh));
        sh->color = pal[g_xml_doc.shape_count % 5];
        parse_coord_list(ps, pe, sh, 1);
        if (sh->num_pts >= 2) g_xml_doc.shape_count++;
        cur = pe + 1;
    }
}
#endif
