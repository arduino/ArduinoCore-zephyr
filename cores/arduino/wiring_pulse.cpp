/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 * Copyright (c) 2024 Ayush Singh <ayush@beagleboard.org>
 * Copyright (c) 2026 TOKITA Hiroshi
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>
#include "wiring_private.h"

using namespace zephyr::arduino;

unsigned long pulseIn(pin_size_t pinNumber, uint8_t state, unsigned long timeout) {
	RETURN_ON_INVALID_PIN(pinNumber, LOW);

	const struct gpio_dt_spec *spec = &arduino_pins[pinNumber];
	int64_t start;

	if (!gpio_is_ready_dt(spec)) {
		return 0;
	}

	/* One deadline for the whole call, checked in every loop */
	const int64_t deadline = k_uptime_ticks() + k_us_to_ticks_ceil64(timeout);

	/* Wait for the pulse that may already be in progress to end */
	while (gpio_pin_get_dt(spec) == state) {
		if (k_uptime_ticks() >= deadline) {
			return 0;
		}
	}

	/* Wait for the pulse to start */
	while (gpio_pin_get_dt(spec) != state) {
		if (k_uptime_ticks() >= deadline) {
			return 0;
		}
	}

	/* Measure the pulse; one cut off by the timeout counts as no pulse */
	start = k_uptime_ticks();
	while (gpio_pin_get_dt(spec) == state) {
		if (k_uptime_ticks() >= deadline) {
			return 0;
		}
	}

	return (unsigned long)k_ticks_to_us_floor64(k_uptime_ticks() - start);
}
