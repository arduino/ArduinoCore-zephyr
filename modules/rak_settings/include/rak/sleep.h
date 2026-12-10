/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_SLEEP_H__
#define __RAK_SLEEP_H__

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/drivers/gpio.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Function called after every rak_sleep(). */
typedef void (*rak_sleep_callback_t)(void);

/**
 * @brief Blocks the calling thread until @p ms passes or the wakeup pin fires,
 *        then calls the wakeup callbacks.
 *
 * Other threads keep running. The CPU sleeps whenever no thread is ready.
 * Returns at once when called from an interrupt.
 *
 * @param ms Duration in milliseconds; negative waits for the wakeup pin only.
 */
void rak_sleep(int64_t ms);

/**
 * @brief Same as rak_sleep(), and suspends the peripherals while it waits.
 *
 * The peripherals are the "zephyr,user" serials, i2cs, spis, io-channels and
 * pwms (the sketch's Serial1, Serial2..., Wire..., SPI..., the ADC and the
 * analogWrite() PWMs).
 *
 * @param ms Duration in milliseconds; negative waits for the wakeup pin only.
 */
void rak_sleep_all(int64_t ms);

/**
 * @brief Makes @p pin the only pin that ends rak_sleep() early.
 *
 * The pin becomes an input, pulled down for @p rising, up otherwise.
 *
 * @param port   GPIO controller of the pin.
 * @param pin    Pin number on @p port.
 * @param rising true to wake on a rising edge, false on a falling edge.
 *
 * @retval 0        Success.
 * @retval -errno   The pin cannot be configured; no pin wakes rak_sleep().
 */
int rak_sleep_set_wakeup_pin(const struct device *port, gpio_pin_t pin, bool rising);

/**
 * @brief Adds @p callback to the functions rak_sleep() calls after waking.
 *
 * @param callback Function to add; adding it again has no effect.
 *
 * @retval 0       Success.
 * @retval -EINVAL @p callback is NULL.
 * @retval -ENOMEM 16 callbacks are already registered.
 */
int rak_sleep_register_wakeup_callback(rak_sleep_callback_t callback);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_SLEEP_H__ */
