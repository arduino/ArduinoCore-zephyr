/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/llext/symbol.h>
#include <zephyr/logging/log.h>

#include <rzi/at/at.h>
#include <rzi/err.h>

#include <rak/at.h>
#include <rak/pword.h>

LOG_MODULE_DECLARE(rak_settings);

int rak_at_start(rak_at_write_t write, void *user_data) {
	static bool started;
	const struct rzi_at_io io = {.write = write, .user_data = user_data};
	char pword[RAK_PWORD_MAX_LEN + 1];

	if (started) {
		return 0;
	}

	rak_pword_get(pword, sizeof(pword));
	int rc = rzi_at_set_password(pword);
	if (rc != 0) {
		/* Not fatal: RZI keeps its default password. */
		LOG_ERR("Failed to apply the AT password: %s", rzi_err_str(rc));
	}

	rc = rzi_at_init(&io);
	if (rc != 0) {
		LOG_ERR("Failed to start the AT service: %s", rzi_err_str(rc));
		return -EIO;
	}

	started = true;

	return 0;
}

int rak_at_receive(const uint8_t *data, size_t size) {
	return rzi_at_receive(data, size) == 0 ? 0 : -EIO;
}

EXPORT_SYMBOL(rak_at_start);
EXPORT_SYMBOL(rak_at_receive);
