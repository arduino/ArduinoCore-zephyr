/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/llext/symbol.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <rzi/at/at.h>
#include <rzi/err.h>

#include <rak/at.h>
#include <rak/pword.h>
#include <rak/settings.h>

LOG_MODULE_DECLARE(rak_settings);

static int handle_ardver(const struct rzi_at_request *request, void *user_data) {
	char version[RAK_SETTING_MAX_LEN + 1];

	ARG_UNUSED(request);
	ARG_UNUSED(user_data);

	rak_setting_get(RAK_SETTING_FIRMWARE_VERSION, version, sizeof(version));

	return rzi_at_respond_value(RZI_AT_VALUE("ARDVER", "%s"), version);
}

/* Added to RZI's own commands; RZI refuses a name that it already has */
static const struct rzi_at_command commands[] = {
	{
		.name = "ARDVER",
		.help = "get the Arduino firmware version",
		.allowed_operations = RZI_AT_ALLOW_READ,
		.handler = handle_ardver,
	},
};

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

	rc = rzi_at_init(&io, commands, ARRAY_SIZE(commands));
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
