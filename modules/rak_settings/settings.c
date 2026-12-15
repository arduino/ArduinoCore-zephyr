/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * NS_RZI holds the values RZI's AT commands also store, with RZI's key and
 * length.
 * NS_ARDUINO holds the values RUI's API stores, with RUI's key and length.
 *
 * A key is part of the flash format: once released, never rename or reuse it.
 */

#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include <zephyr/llext/symbol.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>
#include <zephyr/version.h>

#include <rzi/err.h>
#include <rzi/storage/storage.h>
#include <rzi/version.h>

#include <rak/settings.h>

LOG_MODULE_REGISTER(rak_settings, LOG_LEVEL_ERR);

#define NS_RZI     "rzi"
#define NS_ARDUINO "arduino"

/* Stored as a max_len + 1 byte buffer padded with NULs, the format RZI's AT commands use */
struct stored_string {
	const char *ns;
	const char *key;
	size_t max_len;
	const char *fallback;
};

static const struct stored_string firmware_version = {
	NS_ARDUINO, "firmware_ver", 32, "ARDUINO_ZEPHYR_" KERNEL_VERSION_STRING "_" CONFIG_BOARD};
static const struct stored_string cli_version = {NS_ARDUINO, "cliver", 32, RZI_VERSION_STRING};
static const struct stored_string model_id = {NS_ARDUINO, "hwmodel", 32, CONFIG_BOARD};

/* Overridden by lorawan_info.c when RZI has a LoRaWAN stack */
__weak const char *rak_settings_lorawan_version(void) {
	return "";
}

static bool is_printable_ascii(const char *value) {
	for (; *value != '\0'; value++) {
		unsigned char c = (unsigned char)*value;

		if (c < 0x20 || c > 0x7e) {
			return false;
		}
	}

	return true;
}

static int copy_string(char *buf, size_t size, const char *value) {
	size_t len = strlen(value);

	if (len >= size) {
		memcpy(buf, value, size - 1);
		buf[size - 1] = '\0';
		return -ENOSPC;
	}

	memcpy(buf, value, len + 1);

	return 0;
}

static int stored_get(const struct stored_string *s, char *buf, size_t size) {
	char value[RAK_SETTING_MAX_LEN + 1];

	if (s->max_len > RAK_SETTING_MAX_LEN) {
		return copy_string(buf, size, s->fallback);
	}

	int rc = rzi_storage_read(s->ns, s->key, value, s->max_len + 1);
	if (rc != 0) {
		if (rc != -RZI_ERR_NOT_FOUND) {
			LOG_ERR("Failed to load %s/%s: %s", s->ns, s->key, rzi_err_str(rc));
		}

		return copy_string(buf, size, s->fallback);
	}

	value[s->max_len] = '\0';

	return copy_string(buf, size, value[0] != '\0' ? value : s->fallback);
}

static int stored_set(const struct stored_string *s, const char *value) {
	char buf[RAK_SETTING_MAX_LEN + 1] = {0};
	size_t len = strlen(value);

	if (s->max_len > RAK_SETTING_MAX_LEN || len == 0 || len > s->max_len ||
		!is_printable_ascii(value)) {
		return -EINVAL;
	}

	memcpy(buf, value, len);

	int rc = rzi_storage_write(s->ns, s->key, buf, s->max_len + 1);
	if (rc != 0) {
		LOG_ERR("Failed to save %s/%s: %s", s->ns, s->key, rzi_err_str(rc));
		return -EIO;
	}

	return 0;
}

int rak_setting_get(enum rak_setting id, char *buf, size_t size) {
	if (size == 0) {
		return -EINVAL;
	}

	buf[0] = '\0';

	switch (id) {
	case RAK_SETTING_FIRMWARE_VERSION:
		return stored_get(&firmware_version, buf, size);
	case RAK_SETTING_CLI_VERSION:
		return stored_get(&cli_version, buf, size);
	case RAK_SETTING_API_VERSION:
		return copy_string(buf, size, KERNEL_VERSION_STRING);
	case RAK_SETTING_MODEL_ID:
		return stored_get(&model_id, buf, size);
	case RAK_SETTING_CHIP_ID:
		return copy_string(buf, size, CONFIG_SOC);
	case RAK_SETTING_BUILD_VERSION:
		return copy_string(buf, size, RAK_BUILD_VERSION);
	case RAK_SETTING_BUILD_TIME:
		return copy_string(buf, size, RAK_BUILD_TIME);
	case RAK_SETTING_REPO_INFO:
		return copy_string(buf, size, STRINGIFY(BUILD_VERSION));
	case RAK_SETTING_RZI_VERSION:
		return copy_string(buf, size, rzi_version_get_string());
	case RAK_SETTING_LORAWAN_VERSION:
		return copy_string(buf, size, rak_settings_lorawan_version());
	}

	return -EINVAL;
}

int rak_setting_set(enum rak_setting id, const char *value) {
	if (value == NULL) {
		return -EINVAL;
	}

	switch (id) {
	case RAK_SETTING_FIRMWARE_VERSION:
		return stored_set(&firmware_version, value);
	case RAK_SETTING_CLI_VERSION:
		return stored_set(&cli_version, value);
	case RAK_SETTING_MODEL_ID:
		return stored_set(&model_id, value);
	default:
		return -EINVAL;
	}
}

int rak_setting_reset_all(void) {
	static const struct stored_string *const stored[] = {&firmware_version, &cli_version,
														 &model_id};
	int ret = 0;

	for (size_t i = 0; i < ARRAY_SIZE(stored); i++) {
		int rc = rzi_storage_delete(stored[i]->ns, stored[i]->key);
		if (rc != 0 && rc != -RZI_ERR_NOT_FOUND) {
			LOG_ERR("Failed to delete %s/%s: %s", stored[i]->ns, stored[i]->key, rzi_err_str(rc));
			ret = -EIO;
		}
	}

	return ret;
}

EXPORT_SYMBOL(rak_setting_get);
EXPORT_SYMBOL(rak_setting_set);
