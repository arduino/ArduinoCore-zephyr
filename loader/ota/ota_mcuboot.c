/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * OTA through MCUboot: the update is a full MCUboot image (loader + sketch)
 * streamed into slot1. MCUboot verifies it on the next boot; an image it
 * rejects is erased and the running one keeps booting. In swap modes the new
 * image runs as a test until the sketch calls ota_confirm(); in overwrite-only
 * it replaces slot0 for good.
 */

#include <errno.h>
#include <zephyr/dfu/flash_img.h>
#include <zephyr/dfu/mcuboot.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/reboot.h>

#include <ota.h>

#include "../slot1_trailer.h"
#include "../mcuboot_confirm.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(ota_mcuboot, CONFIG_OTA_LOG_LEVEL);

#define SLOT1_ID PARTITION_ID(slot1_partition)

static struct flash_img_context img_ctx;
/* Where the image starts in slot1: one sector in with swap-using-offset. */
static off_t img_start;
static size_t expected;
static size_t received;
static bool writing;
static bool staged;
/* First error of the update in progress: returned until ota_write_end(). */
static int failed;

int ota_write_begin(enum ota_type type, size_t size) {
	const struct flash_area *fa;
	int rc;

	ARG_UNUSED(type);

	if (size == 0) {
		return -EINVAL;
	}

	writing = false;
	staged = false;

	/* A test image not confirmed yet: slot1 holds the image to revert to. */
	/* Also on a trailer read error: slot1 may hold the image to revert to. */
	if (mcuboot_test_image() != 0) {
		LOG_ERR("running image not confirmed, call ota_confirm() first");
		return -EBUSY;
	}

	rc = flash_area_open(SLOT1_ID, &fa);
	if (rc) {
		return rc;
	}

	img_start = boot_get_image_start_offset(SLOT1_ID);

	/* The image must end before the trailer MCUboot keeps at the slot's end. */
	if (size > slot1_max_image_size(fa, img_start)) {
		LOG_ERR("image of %u bytes does not fit slot1", (unsigned)size);
		flash_area_close(fa);
		return -EFBIG;
	}

	rc = slot1_erase_trailer(fa);
	flash_area_close(fa);
	if (rc) {
		LOG_ERR("trailer erase failed: %d", rc);
		return rc;
	}

	rc = flash_img_init(&img_ctx);
	if (rc) {
		return rc;
	}

	expected = size;
	received = 0;
	failed = 0;
	writing = true;
	return 0;
}

int ota_write(const void *buf, size_t len) {
	int rc;

	if (!writing) {
		return -EBADF;
	}
	if (failed < 0) {
		return failed;
	}

	if (len > expected - received) {
		LOG_ERR("more data than announced (%u bytes)", (unsigned)expected);
		failed = -EFBIG;
		return failed;
	}

	rc = flash_img_buffered_write(&img_ctx, buf, len, false);
	if (rc) {
		LOG_ERR("slot1 write failed: %d", rc);
		failed = rc < 0 ? rc : -EIO;
		return failed;
	}

	received += len;
	return 0;
}

int ota_write_end(void) {
	size_t written;
	int rc;

	if (!writing) {
		return -EBADF;
	}

	writing = false;
	if (failed < 0) {
		return failed;
	}

	rc = flash_img_buffered_write(&img_ctx, NULL, 0, true);
	if (rc) {
		LOG_ERR("slot1 flush failed: %d", rc);
		return rc;
	}

	written = flash_img_bytes_written(&img_ctx);
	if (written != expected) {
		LOG_ERR("wrote %u bytes, expected %u", (unsigned)written, (unsigned)expected);
		return -EIO;
	}

	staged = true;
	return 0;
}

static int ota_ready(void) {
	struct mcuboot_img_header hdr;
	int rc;

	if (writing) {
		return -EBUSY;
	}

	if (!staged) {
		LOG_WRN("tried to perform an ota without an image staged");
		return -ENOENT;
	}

	/* Catch a wrong file here; hash and signature are MCUboot's job. */
	rc = boot_read_bank_header(SLOT1_ID, &hdr, sizeof(hdr));
	if (rc || hdr.h.v1.image_size >= expected) {
		LOG_ERR("staged file is not an MCUboot image");
		return rc ? rc : -EINVAL;
	}

	/* Test: in swap modes the image must confirm itself or be reverted;
	 * overwrite-only installs it for good either way. */
	rc = boot_request_upgrade(BOOT_UPGRADE_TEST);
	if (rc) {
		LOG_ERR("upgrade request failed: %d", rc);
		return rc;
	}

	LOG_INF("OTA marked as ready");
	return 0;
}

static int ota_start(void) {
	LOG_INF("OTA started, reboot in progress");

	sys_reboot(SYS_REBOOT_COLD);
	return 0; // unreachable
}

int ota_sketch_ready(void) {
	return ota_ready();
}

int ota_sketch_start(void) {
	return ota_start();
}

int ota_loader_ready(void) {
	return ota_ready();
}

int ota_loader_start(void) {
	return ota_start();
}

int ota_confirm(void) {
	/* Not a test image: confirmed, or a torn trailer MCUboot keeps anyway. */
	if (mcuboot_test_image() == 0) {
		return 0;
	}

	return boot_write_img_confirmed();
}
