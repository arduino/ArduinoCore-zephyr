/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKSleep.cpp
 * @brief Implementation of the RUI-compatible sleep API.
 */

#include <Arduino.h>
#include <wiring_private.h>

#include <rak/sleep.h>
#include <rak/RAKSleep.h>

void rak::RAKSleep::cpu(int ms_time) {
	cpu((uint32_t)ms_time);
}

void rak::RAKSleep::cpu(uint32_t ms_time) {
	if (ms_time == 0) {
		return;
	}

	rak_sleep(ms_time);
}

void rak::RAKSleep::cpu(unsigned long ms_time) {
	cpu((uint32_t)ms_time);
}

void rak::RAKSleep::cpu() {
	rak_sleep(-1);
}

bool rak::RAKSleep::registerWakeupCallback(POWER_SAVE_HANDLER callback) {
	return rak_sleep_register_wakeup_callback(callback) == 0;
}

void rak::RAKSleep::lora(int) {
	/* Empty: the LoRa Basics Modem puts the radio to sleep after every job. */
}

void rak::RAKSleep::lora(uint32_t) {
	/* Empty: see lora(int). */
}

void rak::RAKSleep::lora(unsigned long) {
	/* Empty: see lora(int). */
}

void rak::RAKSleep::all(int ms_time) {
	all((uint32_t)ms_time);
}

void rak::RAKSleep::all(uint32_t ms_time) {
	if (ms_time == 0) {
		return;
	}

	rak_sleep_all(ms_time);
}

void rak::RAKSleep::all(unsigned long ms_time) {
	all((uint32_t)ms_time);
}

void rak::RAKSleep::all() {
	rak_sleep_all(-1);
}

void rak::RAKSleep::setup(RUI_WAKEUP_TRIGGER_MODE mode, uint32_t pin) {
	using zephyr::arduino::arduino_pins;

	if (pin >= ARRAY_SIZE(arduino_pins)) {
		return;
	}

	rak_sleep_set_wakeup_pin(arduino_pins[pin].port, arduino_pins[pin].pin,
							 mode == RUI_WAKEUP_RISING_EDGE);
}
