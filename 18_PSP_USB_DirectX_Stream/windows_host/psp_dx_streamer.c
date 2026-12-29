#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

#define PSP_W 480
#define PSP_H 272
#define UDP_PORT 19018
#define ROWS_PER_PKT 2
#define PKT_PIXELS (PSP_W * ROWS_PER_PKT)

#pragma pack(push, 1)
typedef struct {
    uint32_t magic;      /* 0x36354458 = "XD56" */
    uint16_t frame_id;
    uint16_t start_row;
    uint16_t row_count;
    uint16_t pad;
    uint16_t pixels[PKT_PIXELS];
} UdpSlicePkt;
#pragma pack(pop)

int main(void) {
    SetConsoleTitleA("PSP-1001 Windows DirectX/Desktop Live Streamer (UDP 60 FPS)");
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    char psp_ip[64] = { 0 };
    FILE *ipf = fopen("psp_ip.txt", "r");
    if (ipf) { fgets(psp_ip, sizeof(psp_ip), ipf); fclose(ipf); }
    for (int i = 0; psp_ip[i]; ++i) if (psp_ip[i] == '\r' || psp_ip[i] == '\n') psp_ip[i] = 0;

    printf("=============================================================\n");
    printf("  PSP-1001 Windows DirectX / Desktop Live Streamer (RGB565)\n");
    printf("=============================================================\n");
    if (psp_ip[0]) {
        printf("Gespeicherte PSP-IP: %s (Enter behalten oder neue IP eingeben): ", psp_ip);
    } else {
        printf("Bitte die auf der PSP angezeigte IP-Adresse eingeben (z.B. 192.168.178.42): ");
    }
    char inp[64] = { 0 };
    if (fgets(inp, sizeof(inp), stdin)) {
        for (int i = 0; inp[i]; ++i) if (inp[i] == '\r' || inp[i] == '\n') inp[i] = 0;
        if (inp[0]) strcpy(psp_ip, inp);
    }
    ipf = fopen("psp_ip.txt", "w");
    if (ipf) { fprintf(ipf, "%s\n", psp_ip); fclose(ipf); }

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(UDP_PORT);
    dst.sin_addr.s_addr = inet_addr(psp_ip);

    int scr_w = GetSystemMetrics(SM_CXSCREEN);
    int scr_h = GetSystemMetrics(SM_CYSCREEN);
    HDC hdcScreen = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);

    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = PSP_W;
    bmi.bmiHeader.biHeight      = -PSP_H;
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    uint32_t *bgra = NULL;
    HBITMAP hbm = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, (void **)&bgra, NULL, 0);
    SelectObject(hdcMem, hbm);
    SetStretchBltMode(hdcMem, HALFTONE);

    static uint16_t fb565[PSP_W * PSP_H];
    UdpSlicePkt pkt;
    pkt.magic = 0x36354458u;
    pkt.pad = 0;

    printf("\n[STREAMING] Sende Desktop (%dx%d -> 480x272 RGB565) an %s:%d ...\n", scr_w, scr_h, psp_ip, UDP_PORT);
    uint16_t fid = 1;
    while (1) {
        StretchBlt(hdcMem, 0, 0, PSP_W, PSP_H, hdcScreen, 0, 0, scr_w, scr_h, SRCCOPY);
        for (int i = 0; i < PSP_W * PSP_H; ++i) {
            uint32_t px = bgra[i];
            uint16_t r = (uint16_t)((px >> 19) & 0x1F);
            uint16_t g = (uint16_t)((px >> 10) & 0x3F);
            uint16_t b = (uint16_t)((px >> 3)  & 0x1F);
            fb565[i] = (uint16_t)((b << 11) | (g << 5) | r);
        }
        pkt.frame_id = fid++;
        for (int y = 0; y < PSP_H; y += ROWS_PER_PKT) {
            pkt.start_row = (uint16_t)y;
            pkt.row_count = ROWS_PER_PKT;
            memcpy(pkt.pixels, &fb565[y * PSP_W], PKT_PIXELS * 2);
            sendto(sock, (const char *)&pkt, sizeof(pkt), 0, (struct sockaddr *)&dst, sizeof(dst));
        }
        if ((fid % 30) == 0) {
            printf("\r[LIVE] Frame #%u -> %s (480x272 BGR565)   ", fid, psp_ip);
            fflush(stdout);
        }
        Sleep(25);
    }
    return 0;
}
