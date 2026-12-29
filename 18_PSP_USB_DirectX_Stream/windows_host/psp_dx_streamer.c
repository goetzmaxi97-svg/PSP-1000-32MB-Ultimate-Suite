#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

#define PSP_W 480
#define PSP_H 272
#define FRAME_BYTES (PSP_W * PSP_H * 2)

#pragma pack(push, 1)
typedef struct {
    uint32_t magic;      /* 0x36354458 = "XD56" */
    uint32_t frame_id;
    uint32_t payload_sz;
    uint32_t flags;
} StreamFrameHdr;
#pragma pack(pop)

int main(void) {
    SetConsoleTitleA("PSP-1001 Windows DirectX/Desktop USB Streamer (60 FPS)");
    printf("=============================================================\n");
    printf("  PSP-1001 Windows DirectX / Desktop USB Streamer (RGB565)\n");
    printf("  Streame primaeren Bildschirm -> 480x272 auf psp_frame.bin\n");
    printf("  Beenden mit Strg+C\n");
    printf("=============================================================\n\n");

    int scr_w = GetSystemMetrics(SM_CXSCREEN);
    int scr_h = GetSystemMetrics(SM_CYSCREEN);

    HDC hdcScreen = GetDC(NULL);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);

    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = PSP_W;
    bmi.bmiHeader.biHeight      = -PSP_H; /* Top-Down */
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    uint32_t *bgra = NULL;
    HBITMAP hbm = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, (void **)&bgra, NULL, 0);
    SelectObject(hdcMem, hbm);
    SetStretchBltMode(hdcMem, HALFTONE);

    static uint8_t packet[sizeof(StreamFrameHdr) + FRAME_BYTES];
    StreamFrameHdr *hdr = (StreamFrameHdr *)packet;
    uint16_t *rgb565 = (uint16_t *)(packet + sizeof(StreamFrameHdr));

    hdr->magic      = 0x36354458u;
    hdr->payload_sz = FRAME_BYTES;
    hdr->flags      = 0;

    uint32_t frame_id = 1;
    while (1) {
        StretchBlt(hdcMem, 0, 0, PSP_W, PSP_H, hdcScreen, 0, 0, scr_w, scr_h, SRCCOPY);

        for (int i = 0; i < PSP_W * PSP_H; ++i) {
            uint32_t px = bgra[i];
            uint16_t r = (uint16_t)((px >> 19) & 0x1F);
            uint16_t g = (uint16_t)((px >> 10) & 0x3F);
            uint16_t b = (uint16_t)((px >> 3)  & 0x1F);
            rgb565[i] = (uint16_t)((b << 11) | (g << 5) | r); /* PSP GU_PSM_5650 (BGR565) */
        }

        hdr->frame_id = frame_id++;
        FILE *f = fopen("psp_frame.tmp", "wb");
        if (f) {
            fwrite(packet, 1, sizeof(packet), f);
            fclose(f);
            MoveFileExA("psp_frame.tmp", "psp_frame.bin", MOVEFILE_REPLACE_EXISTING);
        }

        if ((frame_id % 60) == 0) {
            printf("\r[LIVE] Frame #%u gestreamt (%dx%d -> 480x272 BGR565)   ", frame_id, scr_w, scr_h);
            fflush(stdout);
        }
        Sleep(16);
    }
    return 0;
}
