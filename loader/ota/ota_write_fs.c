/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/fs/fs.h>

#include <ota.h>
#include "ota_write_fs.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(ota_write, CONFIG_OTA_LOG_LEVEL);

/* The not-yet-ready names that ota_sketch_ready()/ota_loader_ready() rename. */
#define OTA_SKETCH_FILENAME CONFIG_OTA_SKETCH_UPDATE_PATH CONFIG_OTA_SKETCH_TEMP_PATH_POSTFIX
#define OTA_LOADER_FILENAME CONFIG_OTA_LOADER_UPDATE_PATH CONFIG_OTA_LOADER_TEMP_PATH_POSTFIX

static struct fs_file_t file;
static const char *file_path;
static size_t expected;
static size_t written;
static int failed;

int ota_write_begin(enum ota_type type, size_t size) {
	const char *path = type == OTA_LOADER ? OTA_LOADER_FILENAME : OTA_SKETCH_FILENAME;
	int rc;

	if (size == 0) {
		return -EINVAL;
	}

	if (file_path != NULL) {
		/* an unfinished update: drop it */
		fs_close(&file);
		fs_unlink(file_path);
		file_path = NULL;
	}

	fs_unlink(path);
	fs_file_t_init(&file);
	rc = fs_open(&file, path, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC);
	if (rc < 0) {
		LOG_ERR("unable to create %s: %d", path, rc);
		return rc;
	}

#if defined(CONFIG_SOC_SERIES_STM32H7X)
	if (type == OTA_LOADER) {
		/* the staging file is UPDATE.BIN itself: cancel an earlier ota_loader_ready() */
		ota_loader_unready();
	}
#endif

	file_path = path;
	failed = 0;
	expected = size;
	written = 0;
	return 0;
}

int ota_write(const void *buf, size_t len) {
	ssize_t n;

	if (file_path == NULL) {
		return -EBADF;
	}
	if (failed < 0) {
		return failed;
	}
	if (len > expected - written) {
		failed = -EFBIG;
		return failed;
	}

	n = fs_write(&file, buf, len);
	if (n != (ssize_t)len) {
		LOG_ERR("write failed at %u: %d", (unsigned)written, (int)n);
		/* the file position is now unknown: the update cannot be completed */
		failed = n < 0 ? (int)n : -ENOSPC;
		return failed;
	}

	written += len;
	return 0;
}

int ota_write_end(void) {
	const char *path = file_path;
	int rc;

	if (path == NULL) {
		return -EBADF;
	}

	rc = fs_close(&file);
	file_path = NULL;
	if (rc == 0 && failed < 0) {
		rc = failed;
	} else if (rc == 0 && written != expected) {
		LOG_ERR("wrote %u bytes, expected %u", (unsigned)written, (unsigned)expected);
		rc = -EIO;
	}
	if (rc < 0) {
		fs_unlink(path);
	}

	return rc;
}

int ota_confirm(void) {
	/* File updates are installed for good, there is nothing to confirm. */
	return 0;
}

bool ota_write_pending(void) {
	return file_path != NULL;
}
