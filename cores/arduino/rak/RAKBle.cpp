/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKBle.cpp
 * @brief Implementation of the RUI-compatible BLE API.
 */

#include <string.h>

#include <rak/ble.h>
#include <rak/RAKBle.h>

bool rak::RAKBleSettings::txPower::set(int8_t txpwr) {
	return rak_ble_set_tx_power(txpwr) == 0;
}

int8_t rak::RAKBleSettings::txPower::get() {
	return rak_ble_get_tx_power();
}

bool rak::RAKBleSettings::advertiseInterval::set(int32_t adv_interval) {
	if (adv_interval < 0) {
		return false;
	}

	if (rak_ble_set_adv_interval(adv_interval) != 0) {
		return false;
	}

	return true;
}

int32_t rak::RAKBleSettings::advertiseInterval::get() {
	return rak_ble_get_adv_interval();
}

bool rak::RAKBleSettings::broadcastName::set(const char *ble_name, uint8_t device_name_length) {
	char buf[RAK_BLE_NAME_MAX_LEN + 1];

	if (ble_name == nullptr) {
		return false;
	}

	/* The length may include the terminating NUL */
	size_t len = strnlen(ble_name, device_name_length);
	if (len > RAK_BLE_NAME_MAX_LEN) {
		return false;
	}

	memcpy(buf, ble_name, len);
	buf[len] = '\0';

	return rak_ble_set_name(buf) == 0;
}

char *rak::RAKBleSettings::broadcastName::get() {
	rak_ble_get_name(name, sizeof(name));
	return name;
}

bool rak::RAKBleAdvertise::start(uint8_t adv_time) {
	return rak_ble_adv_start(adv_time) == 0;
}

bool rak::RAKBleAdvertise::stop() {
	return rak_ble_adv_stop() == 0;
}

bool rak::RAKBleAdvertise::status() {
	return rak_ble_adv_is_running();
}

char *rak::RAKBleMac::get(uint8_t pos) {
	digits[0] = '\0';

	if (pos < RAK_BLE_MAC_LEN / 2) {
		get();
		memcpy(digits, &mac[2 * pos], 2);
		digits[2] = '\0';
	}

	return digits;
}

char *rak::RAKBleMac::get() {
	rak_ble_get_mac(mac, sizeof(mac));
	return mac;
}
