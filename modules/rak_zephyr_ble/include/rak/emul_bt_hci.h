/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_EMUL_BT_HCI_H__
#define __RAK_EMUL_BT_HCI_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** MAC address of the emulated controller, as api.ble.mac.get() returns it. */
#define RAK_EMUL_BT_HCI_MAC "D3A1B2C3D4E5"

/** What the Bluetooth host last set in the emulated controller. */
struct rak_emul_bt_hci_state {
	bool adv_enabled;
	uint16_t adv_interval; /* in units of 0.625 ms */
	uint8_t adv_data[31];
	uint8_t adv_data_len;
	int8_t adv_tx_power;  /* in dBm */
	int8_t conn_tx_power; /* in dBm, of the last connection */
};

/**
 * @brief Returns the state of the emulated controller.
 */
const struct rak_emul_bt_hci_state *rak_emul_bt_hci_get_state(void);

/**
 * @brief Makes the next attempt to enable the advertising fail.
 */
void rak_emul_bt_hci_fail_next_adv(void);

/**
 * @brief Makes the next attempt to enable the advertising take longer.
 *
 * @param ms Time until the controller answers, in milliseconds.
 */
void rak_emul_bt_hci_delay_next_adv(uint32_t ms);

/**
 * @brief Lets a central connect, which ends the advertising.
 *
 * @param handle Handle of the new connection.
 */
void rak_emul_bt_hci_connect(uint16_t handle);

/**
 * @brief Lets the central disconnect.
 *
 * @param handle Handle of the connection.
 */
void rak_emul_bt_hci_disconnect(uint16_t handle);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_EMUL_BT_HCI_H__ */
