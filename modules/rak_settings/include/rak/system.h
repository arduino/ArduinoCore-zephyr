/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_SYSTEM_C_H__
#define __RAK_SYSTEM_C_H__

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Resets the device; does not return.
 */
void rak_system_reboot(void);

/**
 * @brief Deletes every stored setting, so that the defaults apply again.
 *
 * The settings are the api.system strings, the AT password, the values that
 * RZI's AT commands store and the LoRaWAN credentials and configuration. The
 * LoRaWAN protocol context, including the DevNonce, is kept.
 *
 * The rest is still deleted when one of them fails. Must not be called from
 * an interrupt.
 *
 * @retval 0    Success.
 * @retval -EIO At least one setting was not deleted.
 */
int rak_system_restore_default(void);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_SYSTEM_C_H__ */
