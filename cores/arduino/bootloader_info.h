/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ARDUINO_BOOTLOADER_INFO_H_
#define ARDUINO_BOOTLOADER_INFO_H_

#include <stdint.h>
#include <zephyr/autoconf.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A version as one comparable number, 0xMMmmppTT; MCUboot's comes from its
 * tag in west.yml, v<major>.<minor>.<patch>-arduino<tweak>.
 */
#define BOOTLOADER_VERSION(major, minor, patch, tweak)                                             \
	(((uint32_t)(major) << 24) | ((uint32_t)(minor) << 16) | ((uint32_t)(patch) << 8) |            \
	 (uint32_t)(tweak))

/* Binary descriptor of the version in the MCUboot image; Zephyr's IDs start at 0x800. */
#define BOOTLOADER_BINDESC_ID_VERSION 0x100

#if defined(CONFIG_BOOTLOADER_MCUBOOT)
uint32_t bootloader_version_get(void);
#endif

/*
 * Version of the MCUboot in flash, as BOOTLOADER_VERSION(), or 0 without
 * MCUboot or for an MCUboot that does not report it. Not from an interrupt.
 */
static inline uint32_t bootloaderVersion(void) {
#if defined(CONFIG_BOOTLOADER_MCUBOOT)
	return bootloader_version_get();
#else
	return 0;
#endif
}

#ifdef __cplusplus
}
#endif

#endif /* ARDUINO_BOOTLOADER_INFO_H_ */
