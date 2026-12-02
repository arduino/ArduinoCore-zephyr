/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKSettings.h
 * @brief Values the RUI API keeps in flash, one line per parameter.
 *
 * NS_RZI holds the values RZI's AT commands also store, with RZI's key and
 * length.
 * NS_ARDUINO holds the values RUI's API stores, with RUI's key and length.
 *
 * A key is part of the flash format: once released, never rename or reuse it.
 */

#ifndef __RAK_SETTINGS_H__
#define __RAK_SETTINGS_H__

#include <zephyr/version.h>

#include <rak/RAKStoredValue.h>

namespace rak {

inline constexpr char NS_RZI[] = "rzi";
inline constexpr char NS_ARDUINO[] = "arduino";

inline constexpr StoredString firmware_version(NS_ARDUINO, "firmware_ver", 32,
											   "ARDUINO_ZEPHYR_" KERNEL_VERSION_STRING
											   "_" CONFIG_BOARD);
inline constexpr StoredString cli_version(NS_ARDUINO, "cliver", 32, "");
inline constexpr StoredString model_id(NS_ARDUINO, "hwmodel", 32, CONFIG_BOARD);

} // namespace rak

#endif /* __RAK_SETTINGS_H__ */
