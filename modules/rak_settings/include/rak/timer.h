/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_TIMER_H__
#define __RAK_TIMER_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Number of timers; the IDs are 0 to RAK_TIMER_COUNT - 1. */
#define RAK_TIMER_COUNT 5

/** Function a timer calls on the RAK work queue. */
typedef void (*rak_timer_handler_t)(void *data);

/**
 * @brief Sets the handler and the mode of a timer.
 *
 * A running timer is stopped first.
 *
 * @param id       Timer ID.
 * @param handler  Function to call.
 * @param periodic true to call it every period, false to call it once.
 *
 * @retval 0       Success.
 * @retval -EINVAL Unknown @p id, or @p handler is NULL.
 */
int rak_timer_create(unsigned int id, rak_timer_handler_t handler, bool periodic);

/**
 * @brief Starts a timer; a running timer starts again.
 *
 * Callable from an interrupt.
 *
 * @param id   Timer ID.
 * @param ms   Time to the first call, and between the calls of a periodic
 *             timer.
 * @param data Passed to the handler.
 *
 * @retval 0       Success.
 * @retval -EINVAL Unknown or not created @p id, or @p ms is 0.
 */
int rak_timer_start(unsigned int id, uint32_t ms, void *data);

/**
 * @brief Stops a timer.
 *
 * A call that is due but has not started is dropped. A handler that is
 * already running finishes. Callable from an interrupt and from the handler.
 *
 * @param id Timer ID.
 *
 * @retval 0       Success; also when the timer is not running.
 * @retval -EINVAL Unknown or not created @p id.
 */
int rak_timer_stop(unsigned int id);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_TIMER_H__ */
