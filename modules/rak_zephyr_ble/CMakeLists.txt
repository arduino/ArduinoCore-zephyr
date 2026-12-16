# Copyright (c) 2026 RAKwireless Technology Limited
# Author: sercan.erat@rakwireless.com
# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

zephyr_library()
zephyr_library_sources(zephyr_ble_exports.c)
zephyr_library_sources_ifdef(CONFIG_RAK_EMUL_BT_HCI emul_bt_hci.c)
