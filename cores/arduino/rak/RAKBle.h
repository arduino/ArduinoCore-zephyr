/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKBle.h
 * @brief RUI-compatible BLE API, reached as @c api.ble.
 */

#ifndef __RAK_BLE_API_H__
#define __RAK_BLE_API_H__

#include <stdint.h>

#include <rak/ble.h>

/**
 * @defgroup rak_ble RAK BLE
 * @brief RUI-compatible BLE API.
 *
 * A sketch that uses it only links on a board with BLE.
 * @{
 */

namespace rak {

/**
 * @brief BLE settings, reached as @c api.ble.settings.
 *
 * They are lost at a reset.
 */
class RAKBleSettings {
public:
	/**
	 * @brief Transmit power, reached as @c txPower.
	 */
	class txPower {
	public:
		/**
		 * @brief Sets the transmit power of the advertising and of the
		 *        connections made from it.
		 *
		 * @param txpwr Power in dBm. The RAK4631 supports -40, -20, -16, -12,
		 *              -8, -4, 0, and 2 to 8.
		 *
		 * @return @c true on success, @c false if the radio does not support
		 *         @p txpwr.
		 */
		bool set(int8_t txpwr);

		/**
		 * @brief Returns the transmit power in dBm, 0 until one is set.
		 */
		int8_t get();
	};

	/**
	 * @brief Advertising interval, reached as @c advertiseInterval.
	 */
	class advertiseInterval {
	public:
		/**
		 * @brief Sets the advertising interval.
		 *
		 * A running advertising keeps its interval until the next
		 * @c api.ble.advertise.start().
		 *
		 * @param adv_interval Interval in milliseconds, 20 to 10240.
		 *
		 * @return @c true on success, @c false if @p adv_interval is out of
		 *         range.
		 */
		bool set(int32_t adv_interval);

		/**
		 * @brief Returns the advertising interval in milliseconds, 300 until
		 *        one is set.
		 */
		int32_t get();
	};

	/**
	 * @brief Device name, reached as @c broadcastName.
	 */
	class broadcastName {
	public:
		/**
		 * @brief Sets the device name, also while advertising.
		 *
		 * @param ble_name           New name, 1 to 26 characters.
		 * @param device_name_length Number of characters in @p ble_name.
		 *
		 * @return @c true on success, @c false if the name is invalid.
		 */
		bool set(const char *ble_name, uint8_t device_name_length);

		/**
		 * @brief Returns the device name.
		 *
		 * The default name is "RAK." and the last 6 digits of the DevEUI that
		 * was stored at boot, or "RAK.000000" without a DevEUI.
		 *
		 * @return The name last set, or the default name. The next call
		 *         overwrites it.
		 */
		char *get();

	private:
		char name[RAK_BLE_NAME_MAX_LEN + 1];
	};

	txPower txPower;                     /**< Transmit power. */
	advertiseInterval advertiseInterval; /**< Advertising interval. */
	broadcastName broadcastName;         /**< Device name. */
};

/**
 * @brief BLE advertising, reached as @c api.ble.advertise.
 */
class RAKBleAdvertise {
public:
	/**
	 * @brief Starts advertising with the current settings, again if it already
	 *        runs.
	 *
	 * A central can connect. The connection ends the advertising, which starts
	 * again for another @p adv_time when the central disconnects.
	 *
	 * @param adv_time Advertising time in seconds, up to 180; 0 never ends.
	 *
	 * @return @c true on success, @c false if @p adv_time is out of range or
	 *         the advertising cannot start.
	 */
	bool start(uint8_t adv_time);

	/**
	 * @brief Stops advertising, and does not start it again when a central
	 *        disconnects.
	 *
	 * @return @c true on success, also if the device was not advertising.
	 */
	bool stop();

	/**
	 * @brief Tells whether the device is advertising.
	 *
	 * @return @c true while advertising, @c false otherwise, also while a
	 *         central is connected.
	 */
	bool status();
};

/**
 * @brief BLE MAC address, reached as @c api.ble.mac.
 */
class RAKBleMac {
public:
	/**
	 * @brief Returns one byte of the MAC address.
	 *
	 * @param pos Position of the byte, 0 (the first in get()) to 5.
	 *
	 * @return Two uppercase hexadecimal digits, or an empty string if @p pos is
	 *         out of range. The next call overwrites it.
	 */
	char *get(uint8_t pos);

	/**
	 * @brief Returns the MAC address.
	 *
	 * @return 12 uppercase hexadecimal digits, for example "D3A1B2C3D4E5". The
	 *         next call overwrites it.
	 */
	char *get();

private:
	char mac[RAK_BLE_MAC_LEN + 1];
	char digits[3];
};

/**
 * @brief BLE functions, reached as @c api.ble.
 *
 * The loader starts the Bluetooth stack at boot.
 */
class RAKBle {
public:
	RAKBleSettings settings;   /**< BLE settings. */
	RAKBleAdvertise advertise; /**< BLE advertising. */
	RAKBleMac mac;             /**< BLE MAC address. */
};

} // namespace rak

/** @} */

#endif /* __RAK_BLE_API_H__ */
