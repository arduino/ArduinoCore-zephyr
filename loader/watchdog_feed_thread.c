/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#if CONFIG_WATCHDOG_KEEPALIVE_MS > 0
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/logging/log.h>
#if defined(CONFIG_LOADER_TRIAL_WINDOW_MS) && (CONFIG_LOADER_TRIAL_WINDOW_MS > 0)
#include <zephyr/sys/reboot.h>
#include <zephyr/logging/log_ctrl.h>
#include "mcuboot_confirm.h"
#endif
LOG_MODULE_REGISTER(watchdog_feeding);

/* Only compiled if sysbuild made MCUboot start the watchdog */

static const struct device *const wdt_dev = DEVICE_DT_GET(DT_ALIAS(watchdog0));
static int wdt_channel_id;

static void watchdog_feed_thread(void *p1, void *p2, void *p3) {
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	if (!device_is_ready(wdt_dev)) {
		LOG_ERR("Watchdog device not ready");
		return;
	}

	struct wdt_timeout_cfg wdt_config = {
		.window = {.min = 0,
				   /* Use the exact timing synchronized with MCUboot */
				   .max = CONFIG_WATCHDOG_KEEPALIVE_MS},
		.callback = NULL,
		.flags = WDT_FLAG_RESET_SOC};

	/*
	 * Register the software channel in the application's RAM.
	 * We purposefully DO NOT call wdt_setup() here because
	 * MCUboot already started the hardware timer.
	 */
	wdt_channel_id = wdt_install_timeout(wdt_dev, &wdt_config);
	if (wdt_channel_id < 0) {
		LOG_ERR("Watchdog install error: %d", wdt_channel_id);
		return;
	}

	/* Automatically calculate a safe feed interval */
	uint32_t feed_interval = CONFIG_WATCHDOG_KEEPALIVE_MS / 4;

#if defined(CONFIG_LOADER_TRIAL_WINDOW_MS) && (CONFIG_LOADER_TRIAL_WINDOW_MS > 0)
	/* A test image (MCUboot swap modes) must call ota_confirm() in time, or
	 * MCUboot swaps the previous image back on the reboot. */
	const int64_t deadline = k_uptime_get() + CONFIG_LOADER_TRIAL_WINDOW_MS;

	/* A trailer read error leaves the window: never reboot what may not revert. */
	while (mcuboot_test_image() > 0) {
		if (k_uptime_get() >= deadline) {
			LOG_WRN("Test image not confirmed, reverting");
			LOG_PANIC();
			sys_reboot(SYS_REBOOT_WARM);
		}
		wdt_feed(wdt_dev, wdt_channel_id);
		k_msleep(MIN(feed_interval, 1000U));
	}
#endif

	while (1) {
		wdt_feed(wdt_dev, wdt_channel_id);
		k_msleep(feed_interval);
	}
}

/* The trial window also reads the image state and may reboot. */
#if defined(CONFIG_LOADER_TRIAL_WINDOW_MS) && (CONFIG_LOADER_TRIAL_WINDOW_MS > 0)
#define WDT_THREAD_STACK_SIZE 1024
#else
#define WDT_THREAD_STACK_SIZE 512
#endif

/*
 * Statically allocate and start the thread at boot with the highest
 * application priority, so a busy sketch does not starve it.
 */
K_THREAD_DEFINE(wdt_thread_id, WDT_THREAD_STACK_SIZE, watchdog_feed_thread, NULL, NULL, NULL,
				K_HIGHEST_APPLICATION_THREAD_PRIO, 0, 0);

#endif /* CONFIG_WATCHDOG_KEEPALIVE_MS */
