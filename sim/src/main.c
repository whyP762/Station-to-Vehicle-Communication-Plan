/*
 * LVGL PC simulator entry point.
 *
 * Renders a 128x128 mock of the bus-station 8-line UI using the same logical
 * resolution as the target 1.44" ST7735 TFT. The UI text is ASCII because the
 * default LVGL fonts do not contain Chinese glyphs; add a custom CJK font
 * later when the real UI text is defined.
 */
#include "lvgl.h"
#include "win32_backend.h"

#include <stdio.h>
#include <string.h>

static lv_obj_t *g_line2_label;
static lv_obj_t *g_line8_label;
static int g_time_sec = 0;
static int g_count = 0;

static lv_obj_t *make_label(lv_obj_t *parent, int x, int y, const char *text, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    return label;
}

static void ui_timer_cb(lv_timer_t *timer)
{
    char buf[32];

    (void)timer;

    g_time_sec++;
    if (g_time_sec >= 3600) {
        g_time_sec = 0;
    }

    /* Simulate a waiting passenger being counted occasionally. */
    if ((g_time_sec % 3) == 0) {
        g_count = (g_count + 1) % 100;
    }

    lv_snprintf(buf, sizeof(buf), "E101 D0 C:%02d", g_count);
    lv_label_set_text(g_line2_label, buf);

    lv_snprintf(buf, sizeof(buf), "Time: %02d:%02d:%02d",
                g_time_sec / 3600, (g_time_sec / 60) % 60, g_time_sec % 60);
    lv_label_set_text(g_line8_label, buf);
}

static void create_ui(void)
{
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    /* 8 lines x 15px; Montserrat 12 line height fits inside 128px. */
    make_label(scr, 2, 2,   "BUS STATION",     0xFFFFFF);
    g_line2_label = make_label(scr, 2, 17, "E101 D0 C:00", 0xFFFF00);

    make_label(scr, 2, 32,  "TD1:00 TD2:00",   0xFFFFFF);
    make_label(scr, 2, 47,  "TD3:00 TD4:00",   0xFFFFFF);
    make_label(scr, 2, 62,  "TD5:00 TD6:00",   0xFFFFFF);
    make_label(scr, 2, 77,  "TD7:00 TD8:00",   0xFFFFFF);
    make_label(scr, 2, 92,  "TD9:00 ID:0",     0xFFFFFF);

    g_line8_label = make_label(scr, 2, 107, "Time: 00:00:00", 0xC0C0C0);

    lv_timer_create(ui_timer_cb, 1000, NULL);
}

int main(int argc, char **argv)
{
    int headless = 0;
    const char *screenshot_path = NULL;
    int i;
    uint32_t last_ms;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0) {
            headless = 1;
        } else if (strcmp(argv[i], "--screenshot") == 0 && (i + 1) < argc) {
            headless = 1;
            screenshot_path = argv[++i];
        }
    }

    lv_init();

    if (win32_backend_init(headless) != 0) {
        fprintf(stderr, "Failed to initialize Win32 backend\n");
        return 1;
    }

    create_ui();
    last_ms = win32_backend_millis();

    if (headless) {
        /* ~1.5 seconds of simulated time so the timer callback updates labels. */
        for (i = 0; i < 100; i++) {
            uint32_t now = win32_backend_millis();
            lv_tick_inc(now - last_ms);
            last_ms = now;
            lv_timer_handler();
            win32_backend_delay_ms(16);
        }
        lv_refr_now(lv_disp_get_default());

        if (screenshot_path) {
            if (win32_backend_save_bmp(screenshot_path) != 0) {
                fprintf(stderr, "Failed to save screenshot: %s\n", screenshot_path);
                win32_backend_deinit();
                return 1;
            }
            printf("Saved %s (%dx%d)\n", screenshot_path, SIM_WIDTH, SIM_HEIGHT);
        }
    } else {
        while (!win32_backend_should_close()) {
            uint32_t now = win32_backend_millis();
            lv_tick_inc(now - last_ms);
            last_ms = now;

            lv_timer_handler();
            win32_backend_poll();
            win32_backend_delay_ms(5);
        }
    }

    win32_backend_deinit();
    return 0;
}
