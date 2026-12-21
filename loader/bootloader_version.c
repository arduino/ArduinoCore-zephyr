/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * MCUboot version for bootloaderVersion() (cores/arduino/bootloader_info.h),
 * from the binary descriptor of the MCUboot image in boot_partition
 * (mcuboot/hooks/bindesc_version.c).
 */

#include <zephyr/bindesc.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/storage/flash_map.h>

#include "../cores/arduino/bootloader_info.h"

#if defined(CONFIG_BOOTLOADER_MCUBOOT)

/* The descriptors follow MCUboot's vector table: 16 entries plus one per IRQ. */
BUILD_ASSERT(IS_ENABLED(CONFIG_CPU_CORTEX_M));
#define MCUBOOT_BINDESC_OFFSET (4 * (16 + CONFIG_NUM_IRQS))

uint32_t bootloader_version_get(void) {
	struct bindesc_handle handle;
	const uint32_t *version = NULL;

	/* NULL with success: the walk failed on a flash read (bindesc quirk). */
	if (bindesc_open_flash(&handle, PARTITION_OFFSET(boot_partition) + MCUBOOT_BINDESC_OFFSET,
						   PARTITION_DEVICE(boot_partition)) < 0 ||
		bindesc_find_uint(&handle, BOOTLOADER_BINDESC_ID_VERSION, &version) < 0 ||
		version == NULL) {
		return 0;
	}
	return *version;
}

EXPORT_SYMBOL(bootloader_version_get);

#endif /* CONFIG_BOOTLOADER_MCUBOOT */
