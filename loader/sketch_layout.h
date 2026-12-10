/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

/*
 * Where the sketch lives in flash, as seen by the loader.
 *
 * By default the sketch has its own "user_sketch" partition and starts at its
 * first byte. With CONFIG_USE_LOADER_AND_BINARY_SQUASHED the loader and the
 * sketch are packed into a single signed MCUboot image in "slot0_partition":
 * the position of the sketch depends on the size of the loader, so it is read
 * at runtime from the image itself (see struct squashed_layout_info).
 *
 * Filled once by retrieve_flash_info(), at the start of main().
 */
struct sketch_flash_layout {
	/* flash area containing the sketch, to be used with flash_area_open() */
	uint8_t fa_id;
	/* offset of the sketch header from the start of that flash area */
	uint32_t sketch_offset;
	/* address of the sketch header in the CPU address space */
	uint32_t sketch_addr;
	/* flash erase size (squashed images only, else 0) */
	uint32_t erase_size;
	/* erase blocks used by the sketch, an upper bound (squashed images only, else 0) */
	uint32_t sketch_blocks;
};

extern struct sketch_flash_layout sketch_layout;

void retrieve_flash_info(void);

/*
 * Layout record of a squashed image, written by the squash step of
 * zephyr-sketch-tool. It is not part of MCUboot: it is stored right after the
 * 32 bytes of 'struct image_header', in the rest of the (ignored) MCUboot
 * header padding, so it is covered by the image signature.
 * All values are little-endian.
 */
#define SQUASHED_LAYOUT_INFO_OFFSET 32

/* values of the 'align_flag' field */
#define SQUASHED_ALIGN_NONE        1 /* the sketch shares its first erase block with the loader */
#define SQUASHED_ALIGN_ERASE_BLOCK 2 /* the sketch starts on an erase block boundary */

struct squashed_layout_info {
	/* offset of the sketch header from the start of the image */
	uint32_t sketch_offset;
	/* flash erase size */
	uint32_t erase_size;
	/* erase blocks used by the sketch and the signature trailer after it, an upper bound:
	 * (sketch size + trailer size) / erase size, rounded up */
	uint32_t sketch_blocks;
	/* SQUASHED_ALIGN_NONE or SQUASHED_ALIGN_ERASE_BLOCK, informative: it follows from the
	 * sketch offset and the erase size */
	uint32_t align_flag;
};
