/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_PWORD_H__
#define __RAK_PWORD_H__

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Longest password, without the terminating NUL. */
#define RAK_PWORD_MAX_LEN 8

/**
 * @brief Copies the AT port password into @p buf.
 *
 * @param buf  Receives the password, or "00000000" if none was set.
 * @param size Size of @p buf; at least RAK_PWORD_MAX_LEN + 1.
 *
 * @retval 0       Success.
 * @retval -EINVAL @p size is too small.
 */
int rak_pword_get(char *buf, size_t size);

/**
 * @brief Stores a new AT port password in flash and gives it to the AT service.
 *
 * @param pword 1 to RAK_PWORD_MAX_LEN printable ASCII characters except '?'.
 *
 * @retval 0       Success.
 * @retval -EINVAL Invalid @p pword.
 * @retval -EIO    The password cannot be stored.
 */
int rak_pword_set(const char *pword);

/**
 * @brief Deletes the stored password, so that the default applies again.
 *
 * Not exported to sketches: rak_system_restore_default() calls it.
 *
 * @retval 0    Success.
 * @retval -EIO The password was not deleted.
 */
int rak_pword_reset(void);

/**
 * @brief Locks or unlocks the AT port.
 *
 * A locked port accepts only AT+PWORD and AT+LOCK; AT+PWORD=<password>
 * unlocks it.
 *
 * @param locked @c true to lock, @c false to unlock.
 */
void rak_pword_lock(bool locked);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_PWORD_H__ */
