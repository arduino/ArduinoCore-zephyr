/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/sys/util.h>

#include <rzi/err.h>
#include <rzi/lorawan/lorawan.h>
#include <rzi/storage/storage.h>

#include <rak/pword.h>
#include <rak/settings.h>
#include <rak/system.h>

LOG_MODULE_DECLARE(rak_settings);

#define LORAWAN_BUSY_RETRIES 10

void rak_system_reboot(void) {
	sys_reboot(SYS_REBOOT_COLD);
}

/* The keys that RZI's AT commands store, except the password (pword.c) */
static int clear_at_settings(void) {
	static const char *const keys[] = {"alias", "sn", "lpm", "network_mode"};
	int ret = 0;

	for (size_t i = 0; i < ARRAY_SIZE(keys); i++) {
		int rc = rzi_storage_delete("rzi", keys[i]);
		if (rc != 0 && rc != -RZI_ERR_NOT_FOUND) {
			LOG_ERR("Failed to delete rzi/%s: %s", keys[i], rzi_err_str(rc));
			ret = -EIO;
		}
	}

	return ret;
}

static int clear_lorawan_settings(void) {
	int rc = 0;

	/*
	 * RZI keeps the settings while it joins, and cannot leave during a join
	 * attempt or while an uplink is pending.
	 */
	for (int i = 0; i < LORAWAN_BUSY_RETRIES; i++) {
		int leave_rc = rzi_lorawan_leave();

		rc = rzi_lorawan_clear_settings();
		if (leave_rc != -RZI_ERR_BUSY && rc != -RZI_ERR_BUSY) {
			break;
		}

		k_sleep(K_SECONDS(1));
	}

	if (rc != 0) {
		LOG_ERR("Failed to clear the LoRaWAN settings: %s", rzi_err_str(rc));
		return -EIO;
	}

	return 0;
}

int rak_system_restore_default(void) {
	int ret = 0;

	if (rak_setting_reset_all() != 0) {
		ret = -EIO;
	}

	if (rak_pword_reset() != 0) {
		ret = -EIO;
	}

	if (clear_at_settings() != 0) {
		ret = -EIO;
	}

	if (IS_ENABLED(CONFIG_RZI_LORAWAN) && clear_lorawan_settings() != 0) {
		ret = -EIO;
	}

	return ret;
}

EXPORT_SYMBOL(rak_system_reboot);
EXPORT_SYMBOL(rak_system_restore_default);
