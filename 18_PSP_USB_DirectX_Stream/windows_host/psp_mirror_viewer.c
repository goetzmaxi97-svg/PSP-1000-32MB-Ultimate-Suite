#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

#define PSP_W 480
#define PSP_H 272
#define FRAME_BYTES (PSP_W * PSP_H * 2)

#pragma pack(push, 1)
typedef struct { uint32_t magic, frame_id, payload_sz, pfmt; } MirrorHdr;
#pragma pack(pop)

static uint32_t g_bgra[PSP_W * PSP_H];
static uint32_t g_last_fid = 0;
static HANDLE g_hMir = INVALID_HANDLE_VALUE;

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (msg == WM_KEYDOWN && wp == VK_F12) {
        /* Screenshot als BMP speichern */
        BITMAPFILEHEADER bfh = { 0x4D42, sizeof(bfh) + sizeof(BITMAPINFOHEADER) + PSP_W * PSP_H * 4, 0, 0, sizeof(bfh) + sizeof(BITMAPINFOHEADER) };
        BITMAPINFOHEADER bih = { sizeof(bih), PSP_W, -PSP_H, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
        char fn[64];
        sprintf(fn, "psp_screenshot_%u.bmp", g_last_fid);
        FILE *f = fopen(fn, "wb");
        if (f) { fwrite(&bfh, 1, sizeof(bfh), f); fwrite(&bih, 1, sizeof(bih), f); fwrite(g_bgra, 1, sizeof(g_bgra), f); fclose(f); }
        SetWindowTextA(hwnd, "PSP-1001 Live Mirror - Screenshot gespeichert!");
    }
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        BITMAPINFO bmi; ZeroMemory(&bmi, sizeof(bmi));
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = PSP_W;
        bmi.bmiHeader.biHeight = -PSP_H;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        SetStretchBltMode(hdc, HALFTONE);
        StretchDIBits(hdc, 0, 0, rc.right, rc.bottom, 0, 0, PSP_W, PSP_H, g_bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show) {
    (void)hPrev; (void)cmd;
    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "PspMirrorWnd";
    RegisterClassA(&wc);

    RECT wr = { 0, 0, PSP_W * 2, PSP_H * 2 };
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowA("PspMirrorWnd", "PSP-1001 Live USB Screen Mirror (960x544 | [F12] Screenshot)",
                              WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                              wr.right - wr.left, wr.bottom - wr.top, NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, show);

    g_hMir = CreateFileA("psp_mirror.bin", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

    static uint8_t pkt[sizeof(MirrorHdr) + FRAME_BYTES];
    MirrorHdr *hdr = (MirrorHdr *)pkt;
    const uint16_t *rgb565 = (const uint16_t *)(pkt + sizeof(MirrorHdr));

    MSG msg;
    while (1) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if (g_hMir != INVALID_HANDLE_VALUE) {
            DWORD br = 0;
            SetFilePointer(g_hMir, 0, NULL, FILE_BEGIN);
            if (ReadFile(g_hMir, pkt, sizeof(pkt), &br, NULL) && br == sizeof(pkt) &&
                hdr->magic == 0x504D4952u && hdr->frame_id != g_last_fid) {
                g_last_fid = hdr->frame_id;
                for (int i = 0; i < PSP_W * PSP_H; ++i) {
                    uint16_t c = rgb565[i];
                    uint32_t r = (c & 0x1Fu) << 3;
                    uint32_t g = ((c >> 5) & 0x3Fu) << 2;
                    uint32_t b = ((c >> 11) & 0x1Fu) << 3;
                    g_bgra[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        Sleep(12);
    }
    return 0;
}
