/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Double tap of the reset button into MCUboot's USB DFU or serial recovery,
 * built into MCUboot only. The first reset arms a cookie in retained RAM and
 * keeps it armed for DOUBLE_TAP_WINDOW_MS; a reset inside that window finds it
 * and sets the retention boot mode, which dfu_boot_mode.c turns into USB DFU
 * and MCUboot itself (CONFIG_BOOT_SERIAL_BOOT_MODE) into serial recovery.
 *
 * The cookie is the "double_tap_ret" retention area of the board, at the start
 * of its retained-RAM device, next to the zephyr,boot-mode area.
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/drivers/retained_mem.h>
#include <zephyr/retention/bootmode.h>
#include <soc.h>

#define DOUBLE_TAP_WINDOW_MS 500
#define DOUBLE_TAP_NODE      DT_NODELABEL(double_tap_ret)
#define DOUBLE_TAP_OFFSET    DT_REG_ADDR(DOUBLE_TAP_NODE)

static const uint8_t double_tap_armed[] = {0x44, 0x54, 0x41, 0x50}; /* "DTAP" */
static const uint8_t double_tap_clear[sizeof(double_tap_armed)];

static const struct device *const retained_ram = DEVICE_DT_GET(DT_PARENT(DOUBLE_TAP_NODE));
static bool tapped;

/*
 * Everything between the reset and the moment the cookie is armed is a dead
 * zone where a second tap goes unnoticed, and on some SoCs clock bring-up alone
 * takes hundreds of milliseconds. So arm before it, through the retained-RAM
 * driver (CONFIG_RETAINED_MEM_INIT_PRIORITY=0).
 */
static int double_tap_arm(void) {
	uint8_t value[sizeof(double_tap_armed)];

	(void)retained_mem_read(retained_ram, DOUBLE_TAP_OFFSET, value, sizeof(value));
	tapped = (memcmp(value, double_tap_armed, sizeof(value)) == 0);
	(void)retained_mem_write(retained_ram, DOUBLE_TAP_OFFSET,
							 tapped ? double_tap_clear : double_tap_armed, sizeof(value));

	return 0;
}

/* Right after the retained-RAM driver, see ARDUINO_MCUBOOT_DOUBLE_TAP_INIT_PRIORITY. */
SYS_INIT(double_tap_arm, PRE_KERNEL_1, CONFIG_ARDUINO_MCUBOOT_DOUBLE_TAP_INIT_PRIORITY);
BUILD_ASSERT(CONFIG_RETAINED_MEM_INIT_PRIORITY < CONFIG_ARDUINO_MCUBOOT_DOUBLE_TAP_INIT_PRIORITY,
			 "double_tap_arm() must come after the retained-RAM driver");
BUILD_ASSERT(DT_REG_SIZE(DOUBLE_TAP_NODE) == sizeof(double_tap_armed),
			 "the double_tap_ret retention area must hold the cookie");

/*
 * Only a reset-button press can start a double tap: software and watchdog
 * resets (uploads, OTA, sys_reboot) skip the window, and so does a reset whose
 * cause cannot be read.
 */
static bool reset_by_button(void) {
#if defined(CONFIG_SOC_FAMILY_MICROCHIP_PIC32CK_SG_GC)
	/* hwinfo has no RSTC node on PIC32CK, and its bit map is not PIC32CK's. */
	return (RSTC_REGS->RSTC_RCAUSE & RSTC_RCAUSE_EXT_Msk) != 0;
#elif defined(CONFIG_HWINFO)
	uint32_t cause;

	/* STM32 also flags the reset pin for software, watchdog and power-on
	 * resets: those come with their own cause bit, so exclude them. The
	 * flags add up across resets until cleared, so clear them here. */
	const uint32_t not_button =
		RESET_SOFTWARE | RESET_WATCHDOG | RESET_POR | RESET_BROWNOUT | RESET_LOW_POWER_WAKE;

	if (hwinfo_get_reset_cause(&cause) != 0) {
		return false;
	}
	(void)hwinfo_clear_reset_cause();

	return (cause & RESET_PIN) != 0 && (cause & not_button) == 0;
#else
	return true;
#endif
}

/* Before main(), which is where MCUboot reads (and clears) the boot mode. */
static int double_tap_check(void) {
	bool button = reset_by_button();

	if (tapped && button) {
		(void)bootmode_set(BOOT_MODE_TYPE_BOOTLOADER);
	} else {
		/* Hold the window open so a second tap finds the cookie armed. */
		if (button) {
			k_msleep(DOUBLE_TAP_WINDOW_MS);
		}
		(void)retained_mem_write(retained_ram, DOUBLE_TAP_OFFSET, double_tap_clear,
								 sizeof(double_tap_clear));
	}

	return 0;
}

SYS_INIT(double_tap_check, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
