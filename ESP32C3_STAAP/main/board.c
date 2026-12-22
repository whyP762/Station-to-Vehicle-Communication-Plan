#include "board.h"
#include "app_config.h"

static bool s_led_level = false;

void board_init(void)
{
    const gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << BOARD_LED_D4_PIN) | (1ULL << BOARD_LED_D5_PIN),
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
    };

    ESP_ERROR_CHECK(gpio_config(&io_conf));
    ESP_ERROR_CHECK(gpio_set_level(BOARD_LED_D4_PIN, 0));
    ESP_ERROR_CHECK(gpio_set_level(BOARD_LED_D5_PIN, 0));
}

void board_led_toggle(void)
{
    s_led_level = !s_led_level;
    gpio_set_level(BOARD_LED_D4_PIN, s_led_level);
}
