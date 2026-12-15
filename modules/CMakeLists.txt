# Copyright (c) 2026 RAKwireless Technology Limited
# Author: sercan.erat@rakwireless.com
# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(${ZEPHYR_RZI_MODULE_DIR}/include)
zephyr_include_directories(rak_settings/include)

add_subdirectory_ifdef(CONFIG_RAK_CPPUTEST rak_cpputest)
add_subdirectory_ifdef(CONFIG_RAK_DOUBLE_TAP rak_double_tap)
add_subdirectory_ifdef(CONFIG_RAK_REGOUT0_FIX rak_regout0_fix)
add_subdirectory_ifdef(CONFIG_RAK_RUI_API rak_settings)
add_subdirectory_ifdef(CONFIG_RAK_WORKQUEUE rak_workqueue)
add_subdirectory_ifdef(CONFIG_RAK_ZEPHYR_BLE rak_zephyr_ble)
