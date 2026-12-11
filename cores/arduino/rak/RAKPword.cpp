/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKPword.cpp
 * @brief Implementation of the RUI-compatible AT port password API.
 */

#include <string.h>

#include <rak/pword.h>
#include <rak/RAKPword.h>

bool rak::RAKPword::set(const char *passwd, uint32_t len) {
	char buf[RAK_PWORD_MAX_LEN + 1];

	if (passwd == nullptr || len > RAK_PWORD_MAX_LEN || strnlen(passwd, len) != len) {
		return false;
	}

	memcpy(buf, passwd, len);
	buf[len] = '\0';

	return rak_pword_set(buf) == 0;
}

bool rak::RAKPword::set(::arduino::String passwd) {
	return set(passwd.c_str(), passwd.length());
}

void rak::RAKPword::lock() {
	rak_pword_lock(true);
}

void rak::RAKPword::unlock() {
	rak_pword_lock(false);
}
