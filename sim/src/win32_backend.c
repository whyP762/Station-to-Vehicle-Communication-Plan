/*
 * Minimal Win32 GDI backend for LVGL v8 (128x128 RGB565 display).
 *
 * LVGL renders into a 128x128 lv_color_t (RGB565) buffer; flush_cb converts
 * the damaged area to 32-bit RGB and StretchDIBits() scales it into a window.
 * No SDL2 dependency is required.
 */
#include "win32_backend.h"

#include "lvgl.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdio.h>
#include <string.h>

#define SIM_SCALE   4
#define SIM_WIN_W   (SIM_WIDTH * SIM_SCALE)
#define SIM_WIN_H   (SIM_HEIGHT * SIM_SCALE)

static HWND      g_hwnd      = NULL;
static int       g_headless  = 0;
static int       g_closing   = 0;
static uint32_t  g_start_ms  = 0;

static uint32_t  g_pixels[SIM_WIDTH * SIM_HEIGHT]; /* 0x00RRGGBB, top-down */
static BITMAPINFO g_bmi;

static lv_color_t        g_draw_buf_mem[SIM_WIDTH * SIM_HEIGHT];
static lv_disp_draw_buf_t g_draw_buf;
static lv_disp_drv_t      g_disp_drv;

/* Pointer input state (mouse over the scaled window). */
static int g_mouse_x = 0;
static int g_mouse_y = 0;
static int g_mouse_pressed = 0;
static int g_client_w = SIM_WIN_W;
static int g_client_h = SIM_WIN_H;

static uint32_t rgb565_to_rgb888(uint16_t v)
{
    uint32_t r = (uint32_t)((v >> 11) & 0x1Fu);
    uint32_t g = (uint32_t)((v >> 5) & 0x3Fu);
    uint32_t b = (uint32_t)(v & 0x1Fu);

    r = (r * 527u + 23u) >> 6;
    g = (g * 259u + 33u) >> 6;
    b = (b * 527u + 23u) >> 6;

    return (r << 16) | (g << 8) | b;
}

static void flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    int32_t x, y;

    for (y = area->y1; y <= area->y2; y++) {
        if (y < 0 || y >= SIM_HEIGHT) {
            color_p += (area->x2 - area->x1 + 1);
            continue;
        }
        for (x = area->x1; x <= area->x2; x++) {
            if (x >= 0 && x < SIM_WIDTH) {
                g_pixels[y * SIM_WIDTH + x] = rgb565_to_rgb888(color_p->full);
            }
            color_p++;
        }
    }

    if (!g_headless && g_hwnd) {
        InvalidateRect(g_hwnd, NULL, FALSE);
    }

    lv_disp_flush_ready(drv);
}

static void pointer_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    (void)drv;
    data->point.x = (lv_coord_t)g_mouse_x;
    data->point.y = (lv_coord_t)g_mouse_y;
    data->state = g_mouse_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void update_mouse_pos(HWND hwnd, LPARAM lp)
{
    RECT rc;
    int cx = (int)(short)LOWORD(lp);
    int cy = (int)(short)HIWORD(lp);

    if (!GetClientRect(hwnd, &rc)) {
        return;
    }
    g_client_w = rc.right - rc.left;
    g_client_h = rc.bottom - rc.top;
    if (g_client_w <= 0) g_client_w = 1;
    if (g_client_h <= 0) g_client_h = 1;

    g_mouse_x = (cx * SIM_WIDTH) / g_client_w;
    g_mouse_y = (cy * SIM_HEIGHT) / g_client_h;
    if (g_mouse_x < 0) g_mouse_x = 0;
    if (g_mouse_x >= SIM_WIDTH) g_mouse_x = SIM_WIDTH - 1;
    if (g_mouse_y < 0) g_mouse_y = 0;
    if (g_mouse_y >= SIM_HEIGHT) g_mouse_y = SIM_HEIGHT - 1;
}

static void paint_window(HDC hdc)
{
    RECT rc;
    HBRUSH black;

    if (!g_hwnd) {
        return;
    }
    GetClientRect(g_hwnd, &rc);
    black = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(hdc, &rc, black);
    DeleteObject(black);

    if (rc.right > rc.left && rc.bottom > rc.top) {
        SetStretchBltMode(hdc, COLORONCOLOR);
        StretchDIBits(hdc,
                      0, 0, rc.right - rc.left, rc.bottom - rc.top,
                      0, 0, SIM_WIDTH, SIM_HEIGHT,
                      g_pixels, &g_bmi, DIB_RGB_COLORS, SRCCOPY);
    }
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CLOSE:
        g_closing = 1;
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        g_closing = 1;
        PostQuitMessage(0);
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_window(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_LBUTTONDOWN:
        SetCapture(hwnd);
        g_mouse_pressed = 1;
        update_mouse_pos(hwnd, lp);
        return 0;

    case WM_LBUTTONUP:
        ReleaseCapture();
        g_mouse_pressed = 0;
        update_mouse_pos(hwnd, lp);
        return 0;

    case WM_MOUSEMOVE:
        update_mouse_pos(hwnd, lp);
        return 0;

    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            PostMessage(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;

    default:
        break;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

static int create_window(void)
{
    WNDCLASSA wc;
    RECT rc;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

    memset(&wc, 0, sizeof(wc));
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = wnd_proc;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = "LVGLSimWindow";

    if (!RegisterClassA(&wc)) {
        fprintf(stderr, "RegisterClassA failed\n");
        return -1;
    }

    rc.left = 0;
    rc.top = 0;
    rc.right = SIM_WIN_W;
    rc.bottom = SIM_WIN_H;
    AdjustWindowRect(&rc, style, FALSE);

    g_hwnd = CreateWindowA(wc.lpszClassName, "LVGL PC Simulator (128x128, ESC to quit)",
                           style, CW_USEDEFAULT, CW_USEDEFAULT,
                           rc.right - rc.left, rc.bottom - rc.top,
                           NULL, NULL, wc.hInstance, NULL);
    if (!g_hwnd) {
        fprintf(stderr, "CreateWindowA failed\n");
        return -1;
    }

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    return 0;
}

static void init_bmi(void)
{
    memset(&g_bmi, 0, sizeof(g_bmi));
    g_bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    g_bmi.bmiHeader.biWidth       = SIM_WIDTH;
    g_bmi.bmiHeader.biHeight      = -SIM_HEIGHT; /* top-down */
    g_bmi.bmiHeader.biPlanes      = 1;
    g_bmi.bmiHeader.biBitCount    = 32;
    g_bmi.bmiHeader.biCompression = BI_RGB;
}

int win32_backend_init(int headless)
{
    static lv_indev_drv_t indev_drv;

    g_headless = headless ? 1 : 0;
    g_start_ms = (uint32_t)GetTickCount64();
    init_bmi();

    if (!g_headless) {
        if (create_window() != 0) {
            return -1;
        }
    }

    lv_disp_draw_buf_init(&g_draw_buf, g_draw_buf_mem, NULL,
                          SIM_WIDTH * SIM_HEIGHT);

    lv_disp_drv_init(&g_disp_drv);
    g_disp_drv.hor_res  = SIM_WIDTH;
    g_disp_drv.ver_res  = SIM_HEIGHT;
    g_disp_drv.flush_cb = flush_cb;
    g_disp_drv.draw_buf = &g_draw_buf;
    lv_disp_drv_register(&g_disp_drv);

    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = pointer_read_cb;
    lv_indev_drv_register(&indev_drv);

    return 0;
}

void win32_backend_poll(void)
{
    MSG msg;

    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_closing = 1;
        } else {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
}

int win32_backend_should_close(void)
{
    return g_closing;
}

uint32_t win32_backend_millis(void)
{
    return (uint32_t)((uint64_t)GetTickCount64() - (uint64_t)g_start_ms);
}

void win32_backend_delay_ms(uint32_t ms)
{
    Sleep(ms);
}

int win32_backend_save_bmp(const char *path)
{
    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER ih;
    FILE *fp;
    int y;
    const uint32_t row_bytes = SIM_WIDTH * 4u;
    const uint32_t img_bytes = row_bytes * SIM_HEIGHT;

    if (!path || !path[0]) {
        return -1;
    }

    fp = fopen(path, "wb");
    if (!fp) {
        return -1;
    }

    memset(&fh, 0, sizeof(fh));
    memset(&ih, 0, sizeof(ih));

    fh.bfType    = 0x4D42; /* "BM" */
    fh.bfOffBits = (DWORD)(sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER));
    fh.bfSize    = fh.bfOffBits + img_bytes;

    ih.biSize        = sizeof(BITMAPINFOHEADER);
    ih.biWidth       = SIM_WIDTH;
    ih.biHeight      = SIM_HEIGHT;
    ih.biPlanes      = 1;
    ih.biBitCount    = 32;
    ih.biCompression = BI_RGB;
    ih.biSizeImage   = img_bytes;

    if (fwrite(&fh, sizeof(fh), 1, fp) != 1 ||
        fwrite(&ih, sizeof(ih), 1, fp) != 1) {
        fclose(fp);
        return -1;
    }

    /* BMP stores rows bottom-up. */
    for (y = SIM_HEIGHT - 1; y >= 0; y--) {
        if (fwrite(&g_pixels[y * SIM_WIDTH], row_bytes, 1, fp) != 1) {
            fclose(fp);
            return -1;
        }
    }

    fclose(fp);
    return 0;
}

void win32_backend_deinit(void)
{
    if (g_hwnd) {
        DestroyWindow(g_hwnd);
        g_hwnd = NULL;
    }
}
