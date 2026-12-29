#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

#define PSP_W 480
#define PSP_H 272
#define FRAME_BYTES (PSP_W * PSP_H * 2)

#pragma pack(push, 1)
typedef struct { uint32_t magic, frame_id, payload_sz, flags; } StreamFrameHdr;
#pragma pack(pop)

int main(void) {
    SetConsoleTitleA("PSP-1001 USB DirectX Live Streamer (60 FPS Lock-Free)");
    printf("=============================================================\n");
    printf("  PSP-1001 USB DirectX Live Streamer (60 FPS Lock-Free)\n");
    printf("=============================================================\n\n");

    int scr_w = GetSystemMetrics(SM_CXSCREEN), scr_h = GetSystemMetrics(SM_CYSCREEN);
    HDC hdcScreen = GetDC(NULL), hdcMem = CreateCompatibleDC(hdcScreen);
    BITMAPINFO bmi; ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = PSP_W; bmi.bmiHeader.biHeight = -PSP_H;
    bmi.bmiHeader.biPlanes = 1; bmi.bmiHeader.biBitCount = 32; bmi.bmiHeader.biCompression = BI_RGB;

    uint32_t *bgra = NULL;
    HBITMAP hbm = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, (void **)&bgra, NULL, 0);
    SelectObject(hdcMem, hbm); SetStretchBltMode(hdcMem, HALFTONE);

    static uint8_t packet[sizeof(StreamFrameHdr) + FRAME_BYTES];
    StreamFrameHdr *hdr = (StreamFrameHdr *)packet;
    uint16_t *rgb565 = (uint16_t *)(packet + sizeof(StreamFrameHdr));
    hdr->magic = 0x36354458u; hdr->payload_sz = FRAME_BYTES; hdr->flags = 0;

    HANDLE hFile = CreateFileA("psp_frame.bin", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

    uint32_t fid = 1;
    while (1) {
        StretchBlt(hdcMem, 0, 0, PSP_W, PSP_H, hdcScreen, 0, 0, scr_w, scr_h, SRCCOPY);
        for (int i = 0; i < PSP_W * PSP_H; ++i) {
            uint32_t px = bgra[i];
            rgb565[i] = (uint16_t)((((px >> 3) & 0x1F) << 11) | (((px >> 10) & 0x3F) << 5) | ((px >> 19) & 0x1F));
        }
        hdr->frame_id = fid++;
        if (hFile != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
            WriteFile(hFile, packet, sizeof(packet), &written, NULL);
        }
        if ((fid % 60) == 0) { printf("\r[USB LIVE] Frame #%u gestreamt (%dx%d -> 480x272)   ", fid, scr_w, scr_h); fflush(stdout); }
        Sleep(16);
    }
    return 0;
}
