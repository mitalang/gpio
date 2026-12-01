// esp32/mita_gpio_idf.c — ESP-IDF GPIO backend for the mitalang/gpio package.
//
// This file is copied into the generated ESP-IDF project's main/ directory
// and added to idf_component_register(SRCS ...):
//
//   scripts/esp32-install.sh build
//
// The MITA runtime omits mita_ffi_int/mita_ffi_str when MITA_ESP_IDF is
// defined, so this component supplies them and dispatches the `mite` names
// used by esp32.mita to driver/gpio.h.
//
// Limitation: this component owns mita_ffi_int for the firmware. Other
// `mite` calls are not available until the core grows an FFI registry.

#include "mita_runtime.h"

#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdint.h>
#include <string.h>

#ifndef MITA_GPIO_PIN_LIMIT
#define MITA_GPIO_PIN_LIMIT 64
#endif

static uint8_t gpio_exported[MITA_GPIO_PIN_LIMIT];
static uint8_t gpio_active_low[MITA_GPIO_PIN_LIMIT];
static char gpio_edge[MITA_GPIO_PIN_LIMIT][8];

static const char *text_of(mita_value value) {
    if (value.tag != MITA_TAG_STRING && value.tag != MITA_TAG_SYMBOL) {
        return 0;
    }
    return ((const struct mita_string *)(intptr_t)value.payload)->data;
}

static int pin_arg(mita_value *args, int64_t argc, int index, int *pin) {
    if (index >= argc || args[index].tag != MITA_TAG_INT) {
        return 0;
    }
    int64_t value = args[index].payload;
    if (value < 0 || value >= MITA_GPIO_PIN_LIMIT) {
        return 0;
    }
    *pin = (int)value;
    return 1;
}

static int int_arg(mita_value *args, int64_t argc, int index, int64_t *value) {
    if (index >= argc || args[index].tag != MITA_TAG_INT) {
        return 0;
    }
    *value = args[index].payload;
    return 1;
}

static const char *text_arg(mita_value *args, int64_t argc, int index) {
    if (index >= argc) {
        return 0;
    }
    return text_of(args[index]);
}

static int64_t gpio_export_pin(int pin) {
    if (!gpio_exported[pin]) {
        gpio_config_t config = {0};
        config.pin_bit_mask = 1ULL << pin;
        config.mode = GPIO_MODE_INPUT;
        config.pull_up_en = GPIO_PULLUP_DISABLE;
        config.pull_down_en = GPIO_PULLDOWN_DISABLE;
        config.intr_type = GPIO_INTR_DISABLE;
        if (gpio_config(&config) != ESP_OK) {
            return -1;
        }
        gpio_exported[pin] = 1;
        gpio_active_low[pin] = 0;
        strcpy(gpio_edge[pin], "none");
    }
    return 1;
}

static int64_t gpio_unexport_pin(int pin) {
    if (gpio_exported[pin]) {
        if (gpio_reset_pin((gpio_num_t)pin) != ESP_OK) {
            return -1;
        }
        gpio_exported[pin] = 0;
        gpio_active_low[pin] = 0;
        strcpy(gpio_edge[pin], "none");
    }
    return 1;
}

static int64_t gpio_set_direction_pin(int pin, const char *direction) {
    if (!gpio_exported[pin] || direction == 0) {
        return -1;
    }
    if (strcmp(direction, "in") == 0) {
        if (gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT) != ESP_OK) {
            return -1;
        }
        return 1;
    }
    if (strcmp(direction, "out") == 0) {
        if (gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT) != ESP_OK) {
            return -1;
        }
        return 1;
    }
    return -1;
}

static int64_t gpio_set_active_low_pin(int pin, int64_t flag) {
    if (!gpio_exported[pin]) {
        return -1;
    }
    gpio_active_low[pin] = flag ? 1 : 0;
    return 1;
}

static int64_t gpio_set_edge_pin(int pin, const char *edge) {
    if (!gpio_exported[pin] || edge == 0) {
        return -1;
    }
    if (strcmp(edge, "none") != 0 && strcmp(edge, "rising") != 0 &&
        strcmp(edge, "falling") != 0 && strcmp(edge, "both") != 0) {
        return -1;
    }
    strncpy(gpio_edge[pin], edge, sizeof(gpio_edge[pin]) - 1);
    gpio_edge[pin][sizeof(gpio_edge[pin]) - 1] = '\0';
    return 1;
}

static int64_t gpio_read_pin(int pin) {
    if (!gpio_exported[pin]) {
        return -1;
    }
    int level = gpio_get_level((gpio_num_t)pin);
    if (gpio_active_low[pin]) {
        level = !level;
    }
    return level ? 1 : 0;
}

static int64_t gpio_write_pin(int pin, int64_t value) {
    if (!gpio_exported[pin]) {
        return -1;
    }
    int level = value ? 1 : 0;
    if (gpio_active_low[pin]) {
        level = !level;
    }
    if (gpio_set_level((gpio_num_t)pin, (uint32_t)level) != ESP_OK) {
        return -1;
    }
    return value ? 1 : 0;
}

static int64_t gpio_delay_ms(int64_t ms) {
    if (ms < 0) {
        return -1;
    }
    if (ms > 0) {
        vTaskDelay(pdMS_TO_TICKS((uint32_t)ms));
    }
    return ms;
}

mita_value mita_ffi_int(mita_value lib, mita_value name, mita_value *args,
                        int64_t argc) {
    (void)lib;
    const char *function = text_of(name);
    if (function == 0) {
        return mita_int(-1);
    }

    int pin = 0;
    if (strcmp(function, "gpio_export") == 0) {
        if (!pin_arg(args, argc, 0, &pin)) {
            return mita_int(-1);
        }
        return mita_int(gpio_export_pin(pin));
    }
    if (strcmp(function, "gpio_unexport") == 0) {
        if (!pin_arg(args, argc, 0, &pin)) {
            return mita_int(-1);
        }
        return mita_int(gpio_unexport_pin(pin));
    }
    if (strcmp(function, "gpio_exported") == 0) {
        if (!pin_arg(args, argc, 0, &pin)) {
            return mita_int(-1);
        }
        return mita_int(gpio_exported[pin] ? 1 : 0);
    }
    if (strcmp(function, "gpio_direction") == 0) {
        if (!pin_arg(args, argc, 0, &pin)) {
            return mita_int(-1);
        }
        return mita_int(gpio_set_direction_pin(pin, text_arg(args, argc, 1)));
    }
    if (strcmp(function, "gpio_active_low") == 0) {
        int64_t flag = 0;
        if (!pin_arg(args, argc, 0, &pin) ||
            !int_arg(args, argc, 1, &flag)) {
            return mita_int(-1);
        }
        return mita_int(gpio_set_active_low_pin(pin, flag));
    }
    if (strcmp(function, "gpio_edge") == 0) {
        if (!pin_arg(args, argc, 0, &pin)) {
            return mita_int(-1);
        }
        return mita_int(gpio_set_edge_pin(pin, text_arg(args, argc, 1)));
    }
    if (strcmp(function, "gpio_read") == 0) {
        if (!pin_arg(args, argc, 0, &pin)) {
            return mita_int(-1);
        }
        return mita_int(gpio_read_pin(pin));
    }
    if (strcmp(function, "gpio_write") == 0) {
        int64_t value = 0;
        if (!pin_arg(args, argc, 0, &pin) ||
            !int_arg(args, argc, 1, &value)) {
            return mita_int(-1);
        }
        return mita_int(gpio_write_pin(pin, value));
    }
    if (strcmp(function, "gpio_delay") == 0) {
        int64_t ms = 0;
        if (!int_arg(args, argc, 0, &ms)) {
            return mita_int(-1);
        }
        return mita_int(gpio_delay_ms(ms));
    }

    return mita_int(-1);
}

mita_value mita_ffi_str(mita_value lib, mita_value name, mita_value *args,
                        int64_t argc) {
    (void)lib;
    (void)name;
    (void)args;
    (void)argc;
    return mita_nil();
}
