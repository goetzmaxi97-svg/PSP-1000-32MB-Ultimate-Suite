#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

#define PSP_W 480
#define PSP_H 272
#define FRAME_BYTES (PSP_W * PSP_H * 2)

#define PSP_CTRL_SELECT   0x000001u
#define PSP_CTRL_UP       0x000010u
#define PSP_CTRL_RIGHT    0x000020u
#define PSP_CTRL_DOWN     0x000040u
#define PSP_CTRL_LEFT     0x000080u
#define PSP_CTRL_LTRIGGER 0x000100u
#define PSP_CTRL_RTRIGGER 0x000200u
#define PSP_CTRL_TRIANGLE 0x001000u
#define PSP_CTRL_CIRCLE   0x002000u
#define PSP_CTRL_CROSS    0x004000u
#define PSP_CTRL_SQUARE   0x008000u

#pragma pack(push, 1)
typedef struct { uint32_t magic, frame_id, payload_sz, flags; } StreamFrameHdr;
typedef struct { uint32_t magic, buttons; uint8_t lx, ly; uint16_t seq; } PspInputPkt;
#pragma pack(pop)

static void send_key(WORD vk, int down) {
    INPUT in;
    ZeroMemory(&in, sizeof(in));
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &in, sizeof(INPUT));
}

static void send_mouse_btn(DWORD flag) {
    INPUT in;
    ZeroMemory(&in, sizeof(in));
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = flag;
    SendInput(1, &in, sizeof(INPUT));
}

static void process_psp_input(HANDLE hInp, uint32_t *prev_btn, uint16_t *prev_seq) {
    if (hInp == INVALID_HANDLE_VALUE) return;
    PspInputPkt pkt;
    DWORD br = 0;
    SetFilePointer(hInp, 0, NULL, FILE_BEGIN);
    if (!ReadFile(hInp, &pkt, sizeof(pkt), &br, NULL) || br != sizeof(pkt) || pkt.magic != 0x50494E50u) return;

    /* Analog-Stick -> Fluessige Mausbewegung mit Deadzone (18) */
    int dx = (int)pkt.lx - 128;
    int dy = (int)pkt.ly - 128;
    if (dx > -18 && dx < 18) dx = 0;
    if (dy > -18 && dy < 18) dy = 0;
    if (dx != 0 || dy != 0) {
        INPUT m;
        ZeroMemory(&m, sizeof(m));
        m.type = INPUT_MOUSE;
        m.mi.dx = (dx * abs(dx)) / 420;
        m.mi.dy = (dy * abs(dy)) / 420;
        m.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &m, sizeof(INPUT));
    }

    if (pkt.seq == *prev_seq && pkt.buttons == *prev_btn) return;
    *prev_seq = pkt.seq;
    uint32_t b = pkt.buttons;
    uint32_t pb = *prev_btn;

    /* X = Linksklick, O = Rechtsklick */
    if ((b & PSP_CTRL_CROSS) && !(pb & PSP_CTRL_CROSS))   send_mouse_btn(MOUSEEVENTF_LEFTDOWN);
    if (!(b & PSP_CTRL_CROSS) && (pb & PSP_CTRL_CROSS))   send_mouse_btn(MOUSEEVENTF_LEFTUP);
    if ((b & PSP_CTRL_CIRCLE) && !(pb & PSP_CTRL_CIRCLE)) send_mouse_btn(MOUSEEVENTF_RIGHTDOWN);
    if (!(b & PSP_CTRL_CIRCLE) && (pb & PSP_CTRL_CIRCLE)) send_mouse_btn(MOUSEEVENTF_RIGHTUP);

    /* D-Pad -> Pfeiltasten */
    const struct { uint32_t mask; WORD vk; } keys[] = {
        { PSP_CTRL_UP,       VK_UP },
        { PSP_CTRL_DOWN,     VK_DOWN },
        { PSP_CTRL_LEFT,     VK_LEFT },
        { PSP_CTRL_RIGHT,    VK_RIGHT },
        { PSP_CTRL_SQUARE,   VK_SPACE },
        { PSP_CTRL_TRIANGLE, VK_ESCAPE },
        { PSP_CTRL_LTRIGGER, VK_SHIFT },
        { PSP_CTRL_RTRIGGER, VK_RETURN }
    };
    for (int i = 0; i < 8; ++i) {
        if ((b & keys[i].mask) && !(pb & keys[i].mask)) send_key(keys[i].vk, 1);
        if (!(b & keys[i].mask) && (pb & keys[i].mask)) send_key(keys[i].vk, 0);
    }

    /* SELECT = Alt + Tab */
    if ((b & PSP_CTRL_SELECT) && !(pb & PSP_CTRL_SELECT)) {
        send_key(VK_MENU, 1); send_key(VK_TAB, 1); send_key(VK_TAB, 0); send_key(VK_MENU, 0);
    }

    *prev_btn = b;
}

int main(void) {
    SetConsoleTitleA("PSP-1001 USB DirectX Streamer + Controller Bridge (60 FPS)");
    printf("=============================================================\n");
    printf("  PSP-1001 USB DirectX Streamer + Controller Bridge (60 FPS)\n");
    printf("  Analog-Stick = Maus | X = Links | O = Rechts | D-Pad = Pfeile\n");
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

    HANDLE hVid = CreateFileA("psp_frame.bin", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    HANDLE hInp = CreateFileA("psp_input.bin", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

    uint32_t fid = 1, prev_btn = 0;
    uint16_t prev_seq = 0;

    while (1) {
        StretchBlt(hdcMem, 0, 0, PSP_W, PSP_H, hdcScreen, 0, 0, scr_w, scr_h, SRCCOPY);
        for (int i = 0; i < PSP_W * PSP_H; ++i) {
            uint32_t px = bgra[i];
            rgb565[i] = (uint16_t)((((px >> 3) & 0x1F) << 11) | (((px >> 10) & 0x3F) << 5) | ((px >> 19) & 0x1F));
        }
        hdr->frame_id = fid++;
        if (hVid != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            SetFilePointer(hVid, 0, NULL, FILE_BEGIN);
            WriteFile(hVid, packet, sizeof(packet), &written, NULL);
        }

        process_psp_input(hInp, &prev_btn, &prev_seq);

        if ((fid % 60) == 0) {
            printf("\r[LIVE + INPUT] Frame #%u | Buttons=0x%06X   ", fid, prev_btn);
            fflush(stdout);
        }
        Sleep(16);
    }
    return 0;
}
