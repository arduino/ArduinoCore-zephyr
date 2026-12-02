/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <rzi/lorawan/lorawan.h>

#include <rak/RAKSystemInfo.h>

const char *rak_system_lorawan_version(void) {
	const char *version;

	if (rzi_lorawan_get_protocol_version(&version) != 0) {
		return "";
	}

	return version;
}
