/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/llext/symbol.h>
#include <zephyr/toolchain.h>

#include <rak/RAKSystemInfo.h>

const char *rak_system_build_version(void) {
	return RAK_BUILD_VERSION;
}

const char *rak_system_build_time(void) {
	return RAK_BUILD_TIME;
}

/* Overridden by lorawan_info.c when RZI has a LoRaWAN stack */
__weak const char *rak_system_lorawan_version(void) {
	return "";
}

EXPORT_SYMBOL(rak_system_build_version);
EXPORT_SYMBOL(rak_system_build_time);
EXPORT_SYMBOL(rak_system_lorawan_version);
