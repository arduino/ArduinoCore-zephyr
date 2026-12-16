/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Stored where RZI's AT+PWORD stores it: rzi/pword, a 17 byte buffer padded
 * with NULs.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/llext/symbol.h>
#include <zephyr/logging/log.h>

#include <rzi/at/at.h>
#include <rzi/err.h>
#include <rzi/storage/storage.h>

#include <rak/pword.h>

LOG_MODULE_DECLARE(rak_settings);

#define PWORD_NS      "rzi"
#define PWORD_KEY     "pword"
#define PWORD_SIZE    17
#define PWORD_DEFAULT "00000000"

int rak_pword_get(char *buf, size_t size) {
	char stored[PWORD_SIZE];

	if (size <= RAK_PWORD_MAX_LEN) {
		return -EINVAL;
	}

	int rc = rzi_storage_read(PWORD_NS, PWORD_KEY, stored, sizeof(stored));
	if (rc != 0 && rc != -RZI_ERR_NOT_FOUND) {
		LOG_ERR("Failed to load %s/%s: %s", PWORD_NS, PWORD_KEY, rzi_err_str(rc));
	}

	stored[RAK_PWORD_MAX_LEN] = '\0';
	strcpy(buf, rc == 0 && stored[0] != '\0' ? stored : PWORD_DEFAULT);

	return 0;
}

int rak_pword_set(const char *pword) {
	char stored[PWORD_SIZE] = {0};
	size_t len = pword != NULL ? strlen(pword) : 0;

	if (len == 0 || len > RAK_PWORD_MAX_LEN) {
		return -EINVAL;
	}

	for (size_t i = 0; i < len; i++) {
		unsigned char c = (unsigned char)pword[i];

		/* AT+PWORD cannot send a '?' */
		if (c < 0x20 || c > 0x7e || c == '?') {
			return -EINVAL;
		}
	}

	memcpy(stored, pword, len);

	int rc = rzi_storage_write(PWORD_NS, PWORD_KEY, stored, sizeof(stored));
	if (rc != 0) {
		LOG_ERR("Failed to save %s/%s: %s", PWORD_NS, PWORD_KEY, rzi_err_str(rc));
		return -EIO;
	}

	rc = rzi_at_set_password(pword);
	if (rc != 0) {
		LOG_ERR("Failed to apply the AT password: %s", rzi_err_str(rc));
		return -EINVAL;
	}

	return 0;
}

int rak_pword_reset(void) {
	int rc = rzi_storage_delete(PWORD_NS, PWORD_KEY);

	if (rc != 0 && rc != -RZI_ERR_NOT_FOUND) {
		LOG_ERR("Failed to delete %s/%s: %s", PWORD_NS, PWORD_KEY, rzi_err_str(rc));
		return -EIO;
	}

	rc = rzi_at_set_password(PWORD_DEFAULT);

	return rc == 0 ? 0 : -EIO;
}

void rak_pword_lock(bool locked) {
	rzi_at_set_locked(locked);
}

EXPORT_SYMBOL(rak_pword_get);
EXPORT_SYMBOL(rak_pword_set);
EXPORT_SYMBOL(rak_pword_lock);
