/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_BLE_H__
#define __RAK_BLE_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Longest device name, without the terminating NUL: it must fit in the advertising data. */
#define RAK_BLE_NAME_MAX_LEN 26

/** Length of the MAC address string, without the terminating NUL. */
#define RAK_BLE_MAC_LEN 12

/** Shortest advertising interval, in milliseconds. */
#define RAK_BLE_ADV_INTERVAL_MIN_MS 20

/** Longest advertising interval, in milliseconds. */
#define RAK_BLE_ADV_INTERVAL_MAX_MS 10240

/** Longest advertising time, in seconds. */
#define RAK_BLE_ADV_TIME_MAX_S 180

/*
 * The Bluetooth stack starts at boot. The functions may wait for the
 * controller, so do not call them from an interrupt.
 */

/**
 * @brief Sets the transmit power of the advertising and of the connections
 *        made from it.
 *
 * @param dbm Transmit power in dBm.
 *
 * @retval 0       Success.
 * @retval -EINVAL The radio does not support @p dbm; the power is unchanged.
 * @retval <0      The Bluetooth stack failed.
 */
int rak_ble_set_tx_power(int8_t dbm);

/**
 * @brief Returns the transmit power in dBm, 0 until one is set.
 */
int8_t rak_ble_get_tx_power(void);

/**
 * @brief Sets the advertising interval, used from the next
 *        rak_ble_adv_start().
 *
 * @param ms RAK_BLE_ADV_INTERVAL_MIN_MS to RAK_BLE_ADV_INTERVAL_MAX_MS.
 *
 * @retval 0       Success.
 * @retval -EINVAL @p ms is out of range.
 */
int rak_ble_set_adv_interval(uint32_t ms);

/**
 * @brief Returns the advertising interval in milliseconds, 300 until one is
 *        set.
 */
uint32_t rak_ble_get_adv_interval(void);

/**
 * @brief Sets the device name, also while advertising.
 *
 * @param name 1 to RAK_BLE_NAME_MAX_LEN characters.
 *
 * @retval 0       Success.
 * @retval -EINVAL Invalid @p name.
 * @retval <0      The Bluetooth stack failed.
 */
int rak_ble_set_name(const char *name);

/**
 * @brief Copies the device name into @p buf.
 *
 * The default name is "RAK." and the last 6 digits of the DevEUI that was
 * stored at boot, or "RAK.000000" without a DevEUI.
 *
 * @param buf  Receives the name.
 * @param size Size of @p buf; at least RAK_BLE_NAME_MAX_LEN + 1.
 *
 * @retval 0       Success.
 * @retval -EINVAL @p size is too small.
 */
int rak_ble_get_name(char *buf, size_t size);

/**
 * @brief Starts connectable advertising, again if it already runs.
 *
 * A connection ends the advertising; it starts again for another @p seconds
 * when the connection ends.
 *
 * @param seconds Advertising time up to RAK_BLE_ADV_TIME_MAX_S; 0 never ends.
 *
 * @retval 0       Success.
 * @retval -EINVAL @p seconds is out of range.
 * @retval <0      The Bluetooth stack failed.
 */
int rak_ble_adv_start(uint8_t seconds);

/**
 * @brief Stops the advertising, also the one that waits for a connection to
 *        end.
 *
 * @retval 0    Success, or it was not running.
 * @retval <0 The Bluetooth stack failed.
 */
int rak_ble_adv_stop(void);

/**
 * @brief Tells whether rak_ble_adv_start() is advertising now.
 */
bool rak_ble_adv_is_running(void);

/**
 * @brief Copies the MAC address into @p buf as uppercase hexadecimal digits,
 *        the most significant byte first.
 *
 * @param buf  Receives the address, for example "D3A1B2C3D4E5".
 * @param size Size of @p buf; at least RAK_BLE_MAC_LEN + 1.
 *
 * @retval 0       Success.
 * @retval -EINVAL @p size is too small.
 * @retval -EAGAIN The Bluetooth stack did not start; @p buf holds an empty
 *                 string.
 */
int rak_ble_get_mac(char *buf, size_t size);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_BLE_H__ */
