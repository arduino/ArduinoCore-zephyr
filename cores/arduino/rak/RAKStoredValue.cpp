/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKStoredValue.cpp
 * @brief Flash access for the stored values.
 */

#include <string.h>

#include <rak/RAKStoredValue.h>

#include <rzi/err.h>
#include <rzi/storage/storage.h>

#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(sketch, LOG_LEVEL_ERR);

static bool isPrintableAscii(const ::arduino::String &value) {
	for (size_t i = 0; i < value.length(); i++) {
		unsigned char c = static_cast<unsigned char>(value[i]);

		if (c < 0x20 || c > 0x7e) {
			return false;
		}
	}

	return true;
}

::arduino::String rak::StoredString::get() const {
	char buf[MAX_LEN + 1];

	if (max_len_ > MAX_LEN) {
		return fallback_;
	}

	int rc = rzi_storage_read(ns_, key_, buf, max_len_ + 1);
	if (rc != 0) {
		if (rc != -RZI_ERR_NOT_FOUND) {
			LOG_ERR("Failed to load %s/%s: %s", ns_, key_, rzi_err_str(rc));
		}

		return fallback_;
	}

	buf[max_len_] = '\0';

	return buf[0] != '\0' ? buf : fallback_;
}

bool rak::StoredString::set(const ::arduino::String &value) const {
	char buf[MAX_LEN + 1] = {};
	size_t len = value.length();

	if (max_len_ > MAX_LEN || len == 0 || len > max_len_ || !isPrintableAscii(value)) {
		return false;
	}

	memcpy(buf, value.c_str(), len);

	int rc = rzi_storage_write(ns_, key_, buf, max_len_ + 1);
	if (rc != 0) {
		LOG_ERR("Failed to save %s/%s: %s", ns_, key_, rzi_err_str(rc));
		return false;
	}

	return true;
}
