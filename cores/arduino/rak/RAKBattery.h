/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKBattery.h
 * @brief RUI-compatible battery API, reached as @c api.system.bat.
 */

#ifndef __RAK_BATTERY_API_H__
#define __RAK_BATTERY_API_H__

/**
 * @addtogroup rak_system
 * @{
 */

namespace rak {

/**
 * @brief Battery voltage, reached as @c api.system.bat.
 */
class RAKBattery {
public:
	/**
	 * @brief Measures the battery voltage.
	 *
	 * @return Voltage in volts, or 0 if it cannot be measured.
	 *
	 * @note On the RAK4631 this reads WB_A0, which the WisBlock base board
	 *       connects to the battery through a voltage divider.
	 *
	 * @note Do not call it from a timer handler while loop() uses analogRead():
	 *       an analogRead() during the measurement returns a negative value.
	 */
	float get();
};

} // namespace rak

/** @} */

#endif /* __RAK_BATTERY_API_H__ */
