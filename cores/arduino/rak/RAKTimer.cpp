/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKTimer.cpp
 * @brief Implementation of the RUI-compatible timer API.
 */

#include <rak/timer.h>
#include <rak/RAKTimer.h>

static_assert(rak::RAK_TIMER_ID_MAX == RAK_TIMER_COUNT);

bool rak::RAKTimer::create(RAK_TIMER_ID id, RAK_TIMER_HANDLER handler, RAK_TIMER_MODE mode) {
	return rak_timer_create(id, handler, mode == RAK_TIMER_PERIODIC) == 0;
}

bool rak::RAKTimer::start(RAK_TIMER_ID id, uint32_t ms, void *data) {
	return rak_timer_start(id, ms, data) == 0;
}

bool rak::RAKTimer::stop(RAK_TIMER_ID id) {
	return rak_timer_stop(id) == 0;
}
