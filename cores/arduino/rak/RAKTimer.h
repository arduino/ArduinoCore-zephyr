/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKTimer.h
 * @brief RUI-compatible timer API, reached as @c api.system.timer.
 */

#ifndef __RAK_TIMER_API_H__
#define __RAK_TIMER_API_H__

#include <stdint.h>

/**
 * @addtogroup rak_system
 * @{
 */

namespace rak {

/**
 * @brief Timer IDs, for @c api.system.timer.
 */
typedef enum {
	RAK_TIMER_0 = 0,      /**< Timer 0. */
	RAK_TIMER_1 = 1,      /**< Timer 1. */
	RAK_TIMER_2 = 2,      /**< Timer 2. */
	RAK_TIMER_3 = 3,      /**< Timer 3. */
	RAK_TIMER_4 = 4,      /**< Timer 4. */
	RAK_TIMER_ID_MAX = 5, /**< Number of timers; not a valid ID. */
} RAK_TIMER_ID;

/**
 * @brief Timer modes, for @c api.system.timer.create().
 */
typedef enum {
	RAK_TIMER_ONESHOT = 0,  /**< Calls the handler once. */
	RAK_TIMER_PERIODIC = 1, /**< Calls the handler every period. */
} RAK_TIMER_MODE;

/**
 * @brief Function a timer calls, for @c api.system.timer.create().
 */
typedef void (*RAK_TIMER_HANDLER)(void *data);

/**
 * @brief Timers, reached as @c api.system.timer.
 *
 * The handlers run one after another on the RAK work queue, a thread of its
 * own, and not in an interrupt: they can use delay(), Serial, Wire and the
 * rest of the API. loop() does not run while a handler is busy, and neither
 * does the LoRaWAN stack, so keep them short. A period that ends while the
 * handler of the same timer still waits for its turn is skipped.
 *
 * Serial output from a handler waits while the USB buffer is full: if the
 * computer keeps the port open but stops reading, loop() stops too.
 *
 * The timers also run during @c api.system.sleep, and do not end the sleep.
 * @c api.system.sleep.all() suspends the peripherals, so a handler must not
 * use them during that sleep.
 */
class RAKTimer {
public:
	/**
	 * @brief Sets the handler and the mode of a timer.
	 *
	 * A running timer is stopped first.
	 *
	 * @param id      Timer to set up.
	 * @param handler Function to call.
	 * @param mode    RAK_TIMER_ONESHOT or RAK_TIMER_PERIODIC.
	 *
	 * @return @c true on success, @c false if @p id is invalid or
	 *         @p handler is null.
	 */
	bool create(RAK_TIMER_ID id, RAK_TIMER_HANDLER handler, RAK_TIMER_MODE mode);

	/**
	 * @brief Starts a timer; a running timer starts again.
	 *
	 * @param id   Timer to start.
	 * @param ms   Time to the first call in milliseconds, and the period of
	 *             a periodic timer.
	 * @param data Passed to the handler.
	 *
	 * @return @c true on success, @c false if the timer is not created or
	 *         @p ms is 0.
	 */
	bool start(RAK_TIMER_ID id, uint32_t ms, void *data);

	/**
	 * @brief Stops a timer. A handler that is already running finishes.
	 *
	 * @param id Timer to stop.
	 *
	 * @return @c true on success, also when the timer is not running;
	 *         @c false if it is not created.
	 */
	bool stop(RAK_TIMER_ID id);
};

} // namespace rak

/** @} */

#endif /* __RAK_TIMER_API_H__ */
