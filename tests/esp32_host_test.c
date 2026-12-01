// tests/esp32_host_test.c — host-side test for esp32/mita_gpio_idf.c.
//
// Compile with tests/run-esp32-host.sh. The real mita_runtime.c is built with
// -DMITA_ESP_IDF so it does not define mita_ffi_int; the component does.

#include "mita_runtime.h"

#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int levels[GPIO_NUM_MAX];
static int directions[GPIO_NUM_MAX];
static int resets[GPIO_NUM_MAX];
static uint32_t delay_ticks;

esp_err_t gpio_config(const gpio_config_t *config) {
    for (int pin = 0; pin < GPIO_NUM_MAX; pin++) {
        if (config->pin_bit_mask & (1ULL << pin)) {
            directions[pin] = config->mode;
            levels[pin] = 0;
        }
    }
    return ESP_OK;
}

esp_err_t gpio_set_direction(gpio_num_t pin, gpio_mode_t mode) {
    if (pin < 0 || pin >= GPIO_NUM_MAX) {
        return -1;
    }
    directions[pin] = mode;
    return ESP_OK;
}

esp_err_t gpio_set_level(gpio_num_t pin, uint32_t level) {
    if (pin < 0 || pin >= GPIO_NUM_MAX) {
        return -1;
    }
    levels[pin] = level ? 1 : 0;
    return ESP_OK;
}

int gpio_get_level(gpio_num_t pin) {
    if (pin < 0 || pin >= GPIO_NUM_MAX) {
        return -1;
    }
    return levels[pin];
}

esp_err_t gpio_reset_pin(gpio_num_t pin) {
    if (pin < 0 || pin >= GPIO_NUM_MAX) {
        return -1;
    }
    resets[pin]++;
    levels[pin] = 0;
    directions[pin] = GPIO_MODE_INPUT;
    return ESP_OK;
}

void vTaskDelay(uint32_t ticks) {
    delay_ticks += ticks;
}

static mita_value text(const char *value) {
    return mita_string(value, (int64_t)strlen(value));
}

static mita_value call(const char *name, int argc, mita_value *args) {
    return mita_ffi_int(text("mita-gpio"), text(name), args, argc);
}

static mita_value call0(const char *name) {
    return call(name, 0, 0);
}

static mita_value call1(const char *name, mita_value a) {
    mita_value args[1] = {a};
    return call(name, 1, args);
}

static mita_value call2(const char *name, mita_value a, mita_value b) {
    mita_value args[2] = {a, b};
    return call(name, 2, args);
}

static int64_t result(mita_value value) {
    assert(value.tag == MITA_TAG_INT);
    return value.payload;
}

int main(void) {
    assert(result(call1("gpio_export", mita_int(4))) == 1);
    assert(result(call1("gpio_exported", mita_int(4))) == 1);
    assert(directions[4] == GPIO_MODE_INPUT);

    assert(result(call2("gpio_direction", mita_int(4), text("out"))) == 1);
    assert(directions[4] == GPIO_MODE_OUTPUT);

    assert(result(call1("gpio_read", mita_int(4))) == 0);
    assert(result(call2("gpio_write", mita_int(4), mita_int(1))) == 1);
    assert(levels[4] == 1);
    assert(result(call1("gpio_read", mita_int(4))) == 1);

    assert(result(call2("gpio_active_low", mita_int(4), mita_int(1))) == 1);
    assert(result(call1("gpio_read", mita_int(4))) == 0);
    assert(result(call2("gpio_write", mita_int(4), mita_int(0))) == 0);
    assert(levels[4] == 1);

    assert(result(call2("gpio_edge", mita_int(4), text("both"))) == 1);
    assert(result(call2("gpio_edge", mita_int(4), text("sometimes"))) == -1);
    assert(result(call2("gpio_direction", mita_int(4), text("sideways"))) == -1);
    assert(result(call2("gpio_write", mita_int(4), text("high"))) == -1);
    assert(result(call1("gpio_delay", mita_int(5))) == 5);
    assert(delay_ticks == 5);

    assert(result(call1("gpio_export", mita_int(999))) == -1);
    assert(result(call1("gpio_read", mita_int(999))) == -1);
    assert(result(call0("unknown")) == -1);

    assert(result(call1("gpio_unexport", mita_int(4))) == 1);
    assert(resets[4] == 1);
    assert(result(call1("gpio_exported", mita_int(4))) == 0);
    assert(result(call1("gpio_read", mita_int(4))) == -1);

    printf("esp32 host test passed\n");
    return 0;
}
