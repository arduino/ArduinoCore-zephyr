/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/pm/device.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/sys/util.h>

#include <rak/sleep.h>

#define MAX_WAKEUP_CALLBACKS 16

#define ZEPHYR_USER DT_PATH(zephyr_user)

#define USER_DEVICE(node_id, prop, idx) DEVICE_DT_GET(DT_PHANDLE_BY_IDX(node_id, prop, idx)),

#define PROP_DEVICES(prop)                                                                         \
	COND_CODE_1(DT_NODE_HAS_PROP(ZEPHYR_USER, prop),                                               \
				(DT_FOREACH_PROP_ELEM(ZEPHYR_USER, prop, USER_DEVICE)), ())

#define USER_DEVICES(...) FOR_EACH (PROP_DEVICES, (), __VA_ARGS__)

static const struct device *const devices[] = {
	USER_DEVICES(serials, i2cs, spis, io_channels, pwms)};

static K_SEM_DEFINE(wakeup_sem, 0, 1);
static struct gpio_callback wakeup_pin_callback;
static const struct device *wakeup_port;
static gpio_pin_t wakeup_pin;
static rak_sleep_callback_t wakeup_callbacks[MAX_WAKEUP_CALLBACKS];

static void wakeup_pin_isr(const struct device *port, struct gpio_callback *cb,
						   gpio_port_pins_t pins) {
	k_sem_give(&wakeup_sem);
}

static void wait_for_wakeup(int64_t ms) {
	k_sem_reset(&wakeup_sem);
	k_sem_take(&wakeup_sem, ms < 0 ? K_FOREVER : K_MSEC(ms));
}

static void run_wakeup_callbacks(void) {
	for (size_t i = 0; i < ARRAY_SIZE(wakeup_callbacks) && wakeup_callbacks[i] != NULL; i++) {
		wakeup_callbacks[i]();
	}
}

void rak_sleep(int64_t ms) {
	if (k_is_in_isr()) {
		return;
	}

	wait_for_wakeup(ms);
	run_wakeup_callbacks();
}

void rak_sleep_all(int64_t ms) {
	bool suspended[ARRAY_SIZE(devices)];

	if (k_is_in_isr()) {
		return;
	}

	for (size_t i = 0; i < ARRAY_SIZE(devices); i++) {
		suspended[i] = device_is_ready(devices[i]) && !pm_device_runtime_is_enabled(devices[i]) &&
					   pm_device_action_run(devices[i], PM_DEVICE_ACTION_SUSPEND) == 0;
	}

	wait_for_wakeup(ms);

	for (size_t i = 0; i < ARRAY_SIZE(devices); i++) {
		if (suspended[i]) {
			(void)pm_device_action_run(devices[i], PM_DEVICE_ACTION_RESUME);
		}
	}

	run_wakeup_callbacks();
}

int rak_sleep_set_wakeup_pin(const struct device *port, gpio_pin_t pin, bool rising) {
	int ret;

	if (wakeup_port != NULL) {
		gpio_pin_interrupt_configure(wakeup_port, wakeup_pin, GPIO_INT_DISABLE);
		gpio_remove_callback(wakeup_port, &wakeup_pin_callback);
		wakeup_port = NULL;
	}

	ret = gpio_pin_configure(port, pin, GPIO_INPUT | (rising ? GPIO_PULL_DOWN : GPIO_PULL_UP));
	if (ret != 0) {
		return ret;
	}

	gpio_init_callback(&wakeup_pin_callback, wakeup_pin_isr, BIT(pin));
	ret = gpio_add_callback(port, &wakeup_pin_callback);
	if (ret != 0) {
		return ret;
	}

	ret = gpio_pin_interrupt_configure(port, pin,
									   rising ? GPIO_INT_EDGE_RISING : GPIO_INT_EDGE_FALLING);
	if (ret != 0) {
		gpio_remove_callback(port, &wakeup_pin_callback);
		return ret;
	}

	wakeup_port = port;
	wakeup_pin = pin;

	return 0;
}

int rak_sleep_register_wakeup_callback(rak_sleep_callback_t callback) {
	if (callback == NULL) {
		return -EINVAL;
	}

	for (size_t i = 0; i < ARRAY_SIZE(wakeup_callbacks); i++) {
		if (wakeup_callbacks[i] == callback) {
			return 0;
		}

		if (wakeup_callbacks[i] == NULL) {
			wakeup_callbacks[i] = callback;
			return 0;
		}
	}

	return -ENOMEM;
}

EXPORT_SYMBOL(rak_sleep);
EXPORT_SYMBOL(rak_sleep_all);
EXPORT_SYMBOL(rak_sleep_set_wakeup_pin);
EXPORT_SYMBOL(rak_sleep_register_wakeup_callback);
