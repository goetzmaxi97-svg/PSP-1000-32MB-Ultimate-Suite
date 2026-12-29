#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

#define PSP_W 480
#define PSP_H 272
#define UDP_PORT 19018

#pragma pack(push, 1)
typedef struct {
    uint32_t magic;
    uint16_t frame_id;
    uint16_t row;
    uint32_t pixels[PSP_W];
} UdpRow8888Pkt;
#pragma pack(pop)

int main(void) {
    SetConsoleTitleA("PSP-1001 Windows DirectX Live Streamer (TrueColor RGBA8888)");
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    char psp_ip[64] = { 0 };
    FILE *ipf = fopen("psp_ip.txt", "r");
    if (ipf) { fgets(psp_ip, sizeof(psp_ip), ipf); fclose(ipf); }
    for (int i = 0; psp_ip[i]; ++i) if (psp_ip[i] == '\r' || psp_ip[i] == '\n') psp_ip[i] = 0;

    printf("=============================================================\n");
    printf("  PSP-1001 Windows DirectX Live Streamer (TrueColor 32-Bit)\n");
    printf("=============================================================\n");
    if (psp_ip[0]) printf("Gespeicherte PSP-IP: %s (Enter behalten oder neue IP): ", psp_ip);
    else           printf("Bitte die auf der PSP angezeigte IP-Adresse eingeben: ");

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

    UdpRow8888Pkt pkt;
    pkt.magic = 0x38384458u;
    uint16_t fid = 1;

    printf("\n[STREAMING] Sende 480x272 TrueColor an %s:%d ...\n", psp_ip, UDP_PORT);
    while (1) {
        StretchBlt(hdcMem, 0, 0, PSP_W, PSP_H, hdcScreen, 0, 0, scr_w, scr_h, SRCCOPY);
        pkt.frame_id = fid++;
        for (int y = 0; y < PSP_H; ++y) {
            pkt.row = (uint16_t)y;
            const uint32_t *src = &bgra[y * PSP_W];
            for (int x = 0; x < PSP_W; ++x) {
                uint32_t p = src[x];
                uint32_t r = (p >> 16) & 0xFFu;
                uint32_t g = (p >> 8)  & 0xFFu;
                uint32_t b = p & 0xFFu;
                pkt.pixels[x] = 0xFF000000u | (b << 16) | (g << 8) | r;
            }
            sendto(sock, (const char *)&pkt, sizeof(pkt), 0, (struct sockaddr *)&dst, sizeof(dst));
        }
        if ((fid % 20) == 0) {
            printf("\r[LIVE] Frame #%u -> %s (480x272 TrueColor)   ", fid, psp_ip);
            fflush(stdout);
        }
        Sleep(30);
    }
    return 0;
}
