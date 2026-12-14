/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_AT_H__
#define __RAK_AT_H__

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Writes AT replies to the AT port.
 *
 * @param data      Bytes to send; copy them before returning.
 * @param size      Number of bytes.
 * @param user_data Value given to rak_at_start().
 *
 * @return 0 on success, a negative value on failure.
 */
typedef int (*rak_at_write_t)(const uint8_t *data, size_t size, void *user_data);

/**
 * @brief Starts RZI's AT command service.
 *
 * Only the first call starts it; later calls return 0 and change nothing.
 *
 * @param write     Writes the replies.
 * @param user_data Passed to @p write.
 *
 * @retval 0    Success.
 * @retval -EIO The service cannot start.
 */
int rak_at_start(rak_at_write_t write, void *user_data);

/**
 * @brief Hands bytes received on the AT port to the AT service.
 *
 * Callable from an interrupt.
 *
 * @param data Received bytes.
 * @param size Number of bytes.
 *
 * @retval 0    Success.
 * @retval -EIO The service is not started or its buffer is full; the bytes
 *              that did not fit are dropped.
 */
int rak_at_receive(const uint8_t *data, size_t size);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_AT_H__ */
