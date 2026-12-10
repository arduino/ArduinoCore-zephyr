/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKSleep.h
 * @brief RUI-compatible sleep API, reached as @c api.system.sleep.
 */

#ifndef __RAK_SLEEP_API_H__
#define __RAK_SLEEP_API_H__

#include <stdint.h>

/**
 * @addtogroup rak_system
 * @{
 */

namespace rak {

/**
 * @brief Edge of the wakeup pin that ends a sleep, for
 *        @c api.system.sleep.setup().
 */
typedef enum {
	RUI_WAKEUP_RISING_EDGE,  /**< Wake on a rising edge. */
	RUI_WAKEUP_FALLING_EDGE, /**< Wake on a falling edge. */
} RUI_WAKEUP_TRIGGER_MODE;

/**
 * @brief Function called after every sleep, for
 *        @c api.system.sleep.registerWakeupCallback().
 */
typedef void (*POWER_SAVE_HANDLER)(void);

/**
 * @brief Sleep functions, reached as @c api.system.sleep.
 *
 * A sleep blocks only the calling thread: USB, BLE and LoRaWAN keep running,
 * and the CPU sleeps whenever no thread is ready. A sleep ends when its time
 * is over or the wakeup pin given to setup() fires.
 */
class RAKSleep {
public:
	/**
	 * @brief Sleeps for @p ms_time milliseconds.
	 *
	 * @param ms_time Duration; 0 returns at once.
	 */
	void cpu(int ms_time);

	/**
	 * @brief Sleeps for @p ms_time milliseconds.
	 *
	 * @param ms_time Duration; 0 returns at once.
	 */
	void cpu(uint32_t ms_time);

	/**
	 * @brief Same as cpu(uint32_t), for an @c unsigned @c long such as a
	 *        millis() difference.
	 *
	 * @param ms_time Duration; 0 returns at once.
	 */
	void cpu(unsigned long ms_time);

	/**
	 * @brief Sleeps until the wakeup pin fires.
	 *
	 * Without a setup() call this never returns.
	 */
	void cpu();

	/**
	 * @brief Calls @p callback after every sleep.
	 *
	 * @param callback Function to call.
	 *
	 * @return @c true on success, @c false if @p callback is null or 16
	 *         callbacks are already registered.
	 */
	bool registerWakeupCallback(POWER_SAVE_HANDLER callback);

	/**
	 * @brief Returns at once: the LoRaWAN stack already keeps the radio asleep
	 *        while it is idle.
	 *
	 * @param ms_time Ignored.
	 */
	void lora(int ms_time);

	/**
	 * @brief Same as lora(int).
	 *
	 * @param ms_time Ignored.
	 */
	void lora(uint32_t ms_time);

	/**
	 * @brief Same as lora(int).
	 *
	 * @param ms_time Ignored.
	 */
	void lora(unsigned long ms_time);

	/**
	 * @brief Same as cpu(int), and also suspends the peripherals.
	 *
	 * Serial1, Serial2..., Wire, SPI, the ADC and the PWM are suspended
	 * while the device sleeps.
	 * The radio needs nothing: the LoRa Basics Modem radio planner already
	 * puts it to sleep after every job.
	 * 1. Call flush() on the serial ports first: the sleep cuts off the output
	 * still being sent, and the rest comes out only after the next write().
	 * 2. The PWM pins are not brought back after the sleep: each pin holds
	 * its level until the next analogWrite() on it.
	 * 3. A PWM block is suspended as a whole, so all of its pins are
	 * disconnected, also the ones never used with analogWrite().
	 * On the RAK4631, D0, D2 and D3 share one block, D4, D5 and D6 another,
	 * and D7 and D8 the third.
	 *
	 * @param ms_time Duration; 0 returns at once.
	 */
	void all(int ms_time);

	/**
	 * @brief Same as all(int).
	 *
	 * @param ms_time Duration; 0 returns at once.
	 */
	void all(uint32_t ms_time);

	/**
	 * @brief Same as all(int).
	 *
	 * @param ms_time Duration; 0 returns at once.
	 */
	void all(unsigned long ms_time);

	/**
	 * @brief Same as cpu() and suspends the peripherals like all(int).
	 */
	void all();

	/**
	 * @brief Makes @p pin the only pin that ends a sleep early.
	 *
	 * The pin becomes an input, pulled down for a rising edge and up for a
	 * falling edge. Do not use attachInterrupt() or detachInterrupt() on the
	 * same pin: they change the same pin interrupt. Do not use a pin that
	 * shares a PWM block with an analogWrite() pin (see all(int)): the PWM
	 * disconnects it, and it can no longer end a sleep.
	 *
	 * @param mode Edge that wakes the device.
	 * @param pin  Arduino pin number.
	 */
	void setup(RUI_WAKEUP_TRIGGER_MODE mode, uint32_t pin);
};

} // namespace rak

/** @} */

#endif /* __RAK_SLEEP_API_H__ */
