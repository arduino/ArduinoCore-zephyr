/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_SETTINGS_H__
#define __RAK_SETTINGS_H__

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Longest value rak_setting_get() returns, without the terminating NUL. */
#define RAK_SETTING_MAX_LEN 64

/** IDs of the values. */
enum rak_setting {
	RAK_SETTING_FIRMWARE_VERSION = 0,
	RAK_SETTING_CLI_VERSION = 1,
	RAK_SETTING_API_VERSION = 2,
	RAK_SETTING_MODEL_ID = 3,
	RAK_SETTING_CHIP_ID = 4,
	RAK_SETTING_BUILD_VERSION = 5,
	RAK_SETTING_BUILD_TIME = 6,
	RAK_SETTING_REPO_INFO = 7,
	RAK_SETTING_RZI_VERSION = 8,
	RAK_SETTING_LORAWAN_VERSION = 9,
};

/**
 * @brief Copies a value into @p buf as a NUL-terminated string.
 *
 * @param id   Value to read.
 * @param buf  Receives the value.
 * @param size Size of @p buf; RAK_SETTING_MAX_LEN + 1 fits every value.
 *
 * @retval 0       Success.
 * @retval -EINVAL Unknown @p id or zero @p size; @p buf holds an empty string.
 * @retval -ENOSPC @p buf is too small; it holds the truncated value.
 */
int rak_setting_get(enum rak_setting id, char *buf, size_t size);

/**
 * @brief Stores a new value in flash.
 *
 * @param id    Value to write.
 * @param value Printable ASCII characters, 1 to the value's maximum length.
 *
 * @retval 0       Success.
 * @retval -EINVAL Unknown or read-only @p id, or invalid @p value.
 * @retval -EIO    The value cannot be stored.
 */
int rak_setting_set(enum rak_setting id, const char *value);

/**
 * @brief Deletes every stored value, so that the defaults apply again.
 *
 * Not exported to sketches: rak_system_restore_default() calls it.
 *
 * @retval 0    Success.
 * @retval -EIO At least one value was not deleted.
 */
int rak_setting_reset_all(void);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_SETTINGS_H__ */
