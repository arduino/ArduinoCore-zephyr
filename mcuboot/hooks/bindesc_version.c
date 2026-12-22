/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * The MCUboot version (its tag in west.yml, see CMakeLists.txt) as a binary
 * descriptor after MCUboot's vector table, read by the loader for
 * bootloaderVersion() (loader/bootloader_version.c).
 */

#include <zephyr/bindesc.h>

#include "../../cores/arduino/bootloader_info.h"

BINDESC_UINT_DEFINE(arduino_version, BOOTLOADER_BINDESC_ID_VERSION, ARDUINO_MCUBOOT_VERSION);
