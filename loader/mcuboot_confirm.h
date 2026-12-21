/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LOADER_MCUBOOT_CONFIRM_H
#define LOADER_MCUBOOT_CONFIRM_H

#if defined(CONFIG_MCUBOOT_IMG_MANAGER) &&                                                         \
	(defined(CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_USING_OFFSET) ||                                  \
	 defined(CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_USING_MOVE) ||                                    \
	 defined(CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_SCRATCH))
/*
 * 1 only for an image MCUboot swaps back on the next reset: slot0 trailer
 * with a good magic, copy_done set and image_ok unset. 0 otherwise, also for a
 * torn trailer (bad magic or image_ok): MCUboot boots such an image for good.
 * A negative errno when the trailer cannot be read.
 */
int mcuboot_test_image(void);

/*
 * Confirm the running image if it is a test image, so MCUboot does not swap
 * it back. 0 on success or if there is nothing to confirm, a negative errno
 * otherwise (the trailer cannot be read or written).
 */
int mcuboot_keep_test_image(void);
#else
static inline int mcuboot_test_image(void) {
	/* Without swaps nothing is reverted. */
	return 0;
}

static inline int mcuboot_keep_test_image(void) {
	return 0;
}
#endif

#endif
