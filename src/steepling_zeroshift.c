// SPDX-License-Identifier: MIT
#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zeroshift/profile.h>
#include <zmk/activity.h>
#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/events/position_state_changed.h>

LOG_MODULE_REGISTER(steepling, CONFIG_ZMK_LOG_LEVEL);

#define MODE_BALL 1
#define MODE_PAD 2

static uint8_t boot_mode;
static uint8_t started_mode;
static int save_retries;
static int ready_retries;
static int32_t suppress_position = -1;

static int start_device(uint8_t mode) {
    const struct device *bus;
    const struct device *sensor;
    int err;

    if (started_mode == mode) {
        return 0;
    }
    if (started_mode != 0) {
        return -EBUSY;
    }
    bus = DEVICE_DT_GET(DT_NODELABEL(spi0));
    sensor = DEVICE_DT_GET(DT_NODELABEL(trackball));
    if (mode == MODE_PAD) {
        bus = DEVICE_DT_GET(DT_NODELABEL(spi1));
        sensor = DEVICE_DT_GET(DT_NODELABEL(glidepoint));
    }
    err = device_init(bus);
    if (err != 0 && err != -EALREADY) {
        return err;
    }
    err = device_init(sensor);
    if (err != 0 && err != -EALREADY) {
        return err;
    }
    started_mode = mode;
    return 0;
}

static void save_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(save_work, save_work_handler);

static void save_work_handler(struct k_work *work) {
    struct zeroshift_state state;
    uint8_t target = boot_mode != 0 ? boot_mode : started_mode;
    int err = zeroshift_profile(NULL, &state);

    if (err == -EAGAIN) {
        /* パッド初期化が長い場合がある */
        if (++ready_retries > 600) {
            LOG_ERR("zeroshift not ready, give up");
            return;
        }
        k_work_schedule(&save_work, K_MSEC(100));
        return;
    }
    if (err != 0) {
        LOG_ERR("zeroshift read failed: %d", err);
        return;
    }
    if (target == 0) {
        target = MODE_BALL;
    }
    LOG_INF("mode boot=%u saved=%u active=%u target=%u", boot_mode,
            state.saved[0], state.active[0], target);
    err = start_device(target);
    if (err != 0) {
        LOG_ERR("mode %u start failed: %d", target, err);
        return;
    }
    if (state.saved[0] == target) {
        LOG_INF("mode %u already saved", target);
        return;
    }
    err = zeroshift_profile(&target, &state);
    if (err != 0) {
        LOG_ERR("zeroshift save mode %u failed: %d (retry %d)", target, err,
                save_retries);
        if (++save_retries <= 10) {
            k_work_schedule(&save_work, K_MSEC(500));
        }
        return;
    }
    save_retries = 0;
    LOG_INF("mode %u saved", target);
}

static void status_work_handler(struct k_work *work) {
    struct zeroshift_state state;
    int err = zeroshift_profile(NULL, &state);

    if (err != 0) {
        LOG_INF("status boot=%u started=%u read err=%d", boot_mode,
                started_mode, err);
        return;
    }
    LOG_INF("status boot=%u saved=%u active=%u started=%u", boot_mode,
            state.saved[0], state.active[0], started_mode);
}

static K_WORK_DELAYABLE_DEFINE(status_work, status_work_handler);

bool zeroshift_mode_supported(size_t slot, uint8_t mode) {
    return slot == 0 && (mode == MODE_BALL || mode == MODE_PAD);
}

int zeroshift_start_mode(size_t slot, uint8_t mode) {
    uint8_t target = boot_mode != 0 ? boot_mode : mode;
    int err;

    if (slot != 0) {
        return -EINVAL;
    }
    LOG_INF("start_mode slot=%u saved=%u boot=%u target=%u", (unsigned)slot,
            mode, boot_mode, target);
    err = start_device(target);
    if (err == 0 && target != mode) {
        k_work_schedule(&save_work, K_MSEC(100));
    }
    return err;
}

static void suppress_expiry_handler(struct k_work *work) {
    suppress_position = -1;
}

static K_WORK_DELAYABLE_DEFINE(suppress_expiry, suppress_expiry_handler);

/* 起動時に押していたキーを離すまで握り潰す */
static int on_position(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev =
        as_zmk_position_state_changed(eh);

    if (ev == NULL || suppress_position < 0 ||
        ev->position != (uint32_t)suppress_position) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    if (!ev->state) {
        suppress_position = -1;
    }
    return ZMK_EV_EVENT_HANDLED;
}

ZMK_LISTENER(aaa_steepling_boot, on_position);
ZMK_SUBSCRIPTION(aaa_steepling_boot, zmk_position_state_changed);

/* B: row3/col5, P: row5/col3 */
static bool key_pressed(const struct device *col_port, gpio_pin_t col,
                        const struct device *row_port, gpio_pin_t row) {
    int value;

    gpio_pin_set(col_port, col, 1);
    k_busy_wait(50);
    value = gpio_pin_get(row_port, row);
    gpio_pin_set(col_port, col, 0);
    return value > 0;
}

static int boot_key_scan(void) {
    const struct device *gpio0 = DEVICE_DT_GET(DT_NODELABEL(gpio0));
    const struct device *gpio1 = DEVICE_DT_GET(DT_NODELABEL(gpio1));
    uint8_t candidate = 0;
    int held_ms = 0;

    if (!device_is_ready(gpio0) || !device_is_ready(gpio1)) {
        return 0;
    }
    /* cols: P0.15 P0.19 P1.1 P0.9 P0.10 P1.3 P1.12 */
    gpio_pin_configure(gpio0, 15, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpio0, 19, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpio1, 1, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpio0, 9, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpio0, 10, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpio1, 3, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpio1, 12, GPIO_OUTPUT_LOW);
    gpio_pin_configure(gpio0, 29, GPIO_INPUT | GPIO_PULL_DOWN);
    gpio_pin_configure(gpio0, 5, GPIO_INPUT | GPIO_PULL_DOWN);

    while (held_ms < 1000) {
        bool b = key_pressed(gpio1, 3, gpio0, 29);
        bool p = key_pressed(gpio0, 9, gpio0, 5);
        uint8_t now = b && !p ? MODE_BALL : p && !b ? MODE_PAD : 0;

        if (now == 0) {
            return 0;
        }
        if (candidate == 0) {
            candidate = now;
        } else if (candidate != now) {
            return 0;
        }
        k_msleep(10);
        held_ms += 10;
    }
    boot_mode = candidate;
    suppress_position = candidate == MODE_BALL ? 32 : 14;
    LOG_INF("boot key mode=%u", candidate);
    return 0;
}

SYS_INIT(boot_key_scan, POST_KERNEL, 50);

static int schedule_save(void) {
    k_work_schedule(&save_work, K_MSEC(500));
    k_work_schedule(&status_work, K_SECONDS(15));
    if (suppress_position >= 0) {
        k_work_schedule(&suppress_expiry, K_SECONDS(15));
    }
    return 0;
}

SYS_INIT(schedule_save, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int on_activity(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);
    const struct device *gpio1 = DEVICE_DT_GET(DT_NODELABEL(gpio1));

    if (ev != NULL && ev->state == ZMK_ACTIVITY_SLEEP) {
        /* IRQ P1.7でsystem OFFから復帰する */
        gpio_pin_configure(gpio1, 7, GPIO_INPUT | GPIO_PULL_DOWN);
        gpio_pin_interrupt_configure(gpio1, 7, GPIO_INT_LEVEL_ACTIVE | GPIO_INT_WAKEUP);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(steepling_activity, on_activity);
ZMK_SUBSCRIPTION(steepling_activity, zmk_activity_state_changed);
