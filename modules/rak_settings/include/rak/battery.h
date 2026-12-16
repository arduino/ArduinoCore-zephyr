/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_BATTERY_H__
#define __RAK_BATTERY_H__

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Measures the battery voltage.
 *
 * @return Voltage in millivolts, or a negative errno value; -ENOTSUP if the
 *         devicetree has no "rak_vbatt" voltage divider.
 */
int rak_battery_get_mv(void);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_BATTERY_H__ */
