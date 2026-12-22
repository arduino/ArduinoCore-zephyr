/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * USB DFU on a retention boot mode request, on top of upstream MCUboot hooks.
 *
 * The loader's 1200-bps touch and the board's double tap set the bootloader
 * boot mode. MCUboot then waits in USB DFU without a timeout, feeding the
 * watchdog (upstream boot_usb_dfu_wait()), and installs the download in the
 * same boot. Without a bootable image MCUboot reboots into the same mode.
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/retention/bootmode.h>
#include <zephyr/sys/reboot.h>

#include "bootutil/bootutil.h"
#include "bootutil/bootutil_public.h"
#include "bootutil/bootutil_log.h"
#include "bootutil/boot_hooks.h"
#include "bootutil/fault_injection_hardening.h"
#include "sysflash/sysflash.h"
#include "bootutil/mcuboot_status.h"
#include "usbd_dfu.h"
#include "../../cores/arduino/zephyr_sketch_header.h"

BOOT_LOG_MODULE_DECLARE(mcuboot);

/*
 * Read the request and clear it when it is for MCUboot. It is cleared even
 * when boot_go_hook() skips DFU for a pending update: that swap must run, and a
 * request left set would send a later, unrelated reset into DFU.
 */
static bool dfu_requested(void) {
	bool requested = bootmode_check(BOOT_MODE_TYPE_BOOTLOADER) == 1;

	/* Other values (the loader's own DFU mode) are for the image. */
	if (requested && bootmode_clear() != 0) {
		BOOT_LOG_ERR("Unable to clear boot mode");
	}

	return requested;
}

#if defined(CONFIG_ARDUINO_MCUBOOT_DFU_FADE_LED)
#include <zephyr/drivers/pwm.h>

#define FADE_DELAY_MS 10
#define FADE_STEPS    50

static const struct pwm_dt_spec fade_led = PWM_DT_SPEC_GET(DT_ALIAS(mcuboot_fade_led0));
static K_THREAD_STACK_DEFINE(fade_led_stack, 1024);
static struct k_thread fade_led_thread;
static atomic_t fade_led_running;

static void fade_led_loop(void *p1, void *p2, void *p3) {
	const uint32_t step = fade_led.period / FADE_STEPS;
	uint32_t pulse = 0;
	bool rising = true;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (atomic_get(&fade_led_running)) {
		if (pwm_set_pulse_dt(&fade_led, pulse) < 0) {
			break;
		}
		if (rising) {
			pulse += step;
			if (pulse >= fade_led.period) {
				pulse = fade_led.period;
				rising = false;
			}
		} else {
			pulse = pulse > step ? pulse - step : 0;
			rising = pulse == 0;
		}
		k_msleep(FADE_DELAY_MS);
	}

	(void)pwm_set_pulse_dt(&fade_led, 0);
}

static void fade_led_start(void) {
	if (!pwm_is_ready_dt(&fade_led)) {
		BOOT_LOG_ERR("PWM device %s is not ready", fade_led.dev->name);
		return;
	}
	atomic_set(&fade_led_running, 1);
	k_thread_create(&fade_led_thread, fade_led_stack, K_THREAD_STACK_SIZEOF(fade_led_stack),
					fade_led_loop, NULL, NULL, NULL, 1, 0, K_NO_WAIT);
}

static void fade_led_stop(void) {
	if (atomic_clear(&fade_led_running)) {
		k_thread_join(&fade_led_thread, K_FOREVER);
	}
}
#else
static inline void fade_led_start(void) {
}

static inline void fade_led_stop(void) {
}
#endif

/*
 * An image in its trial (copy_done set, image_ok unset) is reverted on the
 * next boot. When slot1 no longer holds the image to revert to (an upload into
 * it failed during the trial), the revert fails at every boot and the image
 * stays unconfirmed, so the loader's trial window would reboot it forever:
 * confirm it instead, as there is nothing else to boot.
 */
static bool revert_due;

static bool primary_in_trial(void) {
	struct boot_swap_state state;

	return boot_read_swap_state_by_id(FLASH_AREA_IMAGE_PRIMARY(0), &state) == 0 &&
		   state.magic == BOOT_MAGIC_GOOD && state.copy_done == BOOT_FLAG_SET &&
		   state.image_ok != BOOT_FLAG_SET;
}

/*
 * The loader's DFU was requested (1200-bps touch or DFU DETACH, from the loader
 * or the sketch) while an OTA update is in its trial: keep that image instead
 * of swapping the previous one back first, so the upload runs as it does
 * outside the trial. The trial window then only ever applies to the boot right
 * after an OTA swap. MCUboot's own DFU (double tap) needs nothing: it runs
 * before boot_go(), and the revert follows only if nothing was downloaded.
 * The request is left in place for the loader.
 */
static void keep_trial_image_for_loader_dfu(void) {
	/* Never with a swap pending or interrupted: that one must run. */
	if (bootmode_check(LOADER_DFU_BOOT_MODE) != 1 || !primary_in_trial() ||
		boot_check_for_updates()) {
		return;
	}
	BOOT_LOG_INF("Loader DFU requested, keeping the image in its trial");
	if (boot_set_confirmed() != 0) {
		BOOT_LOG_ERR("Unable to confirm the image");
	}
}

/* Right before boot_go(): a new test image swapped in is in its trial too. */
static void check_revert_due(void) {
	revert_due = primary_in_trial() && boot_swap_type() != BOOT_SWAP_TYPE_TEST;
}

fih_ret boot_go_hook(struct boot_rsp *rsp) {
	int rc;

	ARG_UNUSED(rsp);

	if (dfu_requested()) {
		/* Like upstream's GPIO entrance: never touch an interrupted swap. */
		if (boot_check_for_updates()) {
			BOOT_LOG_INF("Update in progress, USB DFU skipped");
			check_revert_due();
			FIH_RET(FIH_BOOT_HOOK_REGULAR);
		}
		BOOT_LOG_INF("Boot mode requests USB DFU");
		fade_led_start();
		rc = boot_usb_dfu_enable();
		if (rc != 0) {
			BOOT_LOG_ERR("Cannot enable USB: %d", rc);
		} else {
			boot_usb_dfu_wait(K_FOREVER);
		}
		fade_led_stop();
	}

	/* boot_go() installs the download, if any. */
	keep_trial_image_for_loader_dfu();
	check_revert_due();
	FIH_RET(FIH_BOOT_HOOK_REGULAR);
}

void mcuboot_status_change(mcuboot_status_type_t status) {
	if (status == MCUBOOT_STATUS_BOOTABLE_IMAGE_FOUND && revert_due && primary_in_trial()) {
		BOOT_LOG_WRN("Revert failed, confirming the image");
		if (boot_set_confirmed() != 0) {
			BOOT_LOG_ERR("Unable to confirm the image");
		}
	}

	/* Enter DFU through boot_go_hook(), which installs the download in the
	 * same boot (upstream NO_APPLICATION panics after it).
	 */
	if (status == MCUBOOT_STATUS_NO_BOOTABLE_IMAGE_FOUND &&
		bootmode_set(BOOT_MODE_TYPE_BOOTLOADER) == 0) {
		sys_reboot(SYS_REBOOT_WARM);
	}
}
