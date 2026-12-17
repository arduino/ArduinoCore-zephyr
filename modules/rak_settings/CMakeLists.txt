# Copyright (c) 2026 RAKwireless Technology Limited
# Author: sercan.erat@rakwireless.com
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(at.c battery.c pword.c settings.c sleep.c system.c)
zephyr_library_sources_ifdef(CONFIG_RAK_WORKQUEUE timer.c)
zephyr_library_sources_ifdef(CONFIG_RAK_ZEPHYR_BLE ble.c)
zephyr_library_sources_ifdef(CONFIG_RZI_LORAWAN lorawan_info.c)
zephyr_library_sources_ifdef(CONFIG_SHELL rui_shell.c)

zephyr_get(APP_BUILD_VERSION SYSBUILD LOCAL)
string(TIMESTAMP build_time "%Y%m%d-%H%M%S" UTC)
zephyr_library_compile_definitions(
  RAK_BUILD_VERSION="${APP_BUILD_VERSION}"
  RAK_BUILD_TIME="${build_time}"
)
