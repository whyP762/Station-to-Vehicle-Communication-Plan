#ifndef WIN32_BACKEND_H
#define WIN32_BACKEND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Logical screen size: must match the target 1.44" ST7735 TFT. */
#define SIM_WIDTH   128
#define SIM_HEIGHT  128

/*
 * Initialize LVGL display driver and (unless headless != 0) create the Win32 window.
 * Returns 0 on success.
 */
int win32_backend_init(int headless);

/* Pump Win32 messages; call once per main loop iteration. */
void win32_backend_poll(void);

/* Non-zero after the user closes the window. */
int win32_backend_should_close(void);

/* Milliseconds since backend init (monotonic). */
uint32_t win32_backend_millis(void);

/* Sleep helper so main.c does not need to include windows.h. */
void win32_backend_delay_ms(uint32_t ms);

/* Save the current 128x128 rendered frame as a 32-bit BMP file. Returns 0 on success. */
int win32_backend_save_bmp(const char *path);

void win32_backend_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* WIN32_BACKEND_H */
