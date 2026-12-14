/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* What an update replaces: the sketch only, or the loader and the sketch. */
enum ota_type {
	OTA_SKETCH,
	OTA_LOADER,
};

/*
 * Start staging an update of `size` bytes (not 0).  Replaces the
 * staging file of the same type, and an unfinished update of either type.
 * Follow with ota_write() for the whole payload and ota_write_end(), then
 * ota_sketch_ready() or ota_loader_ready() matching `type`.
 * Returns 0 or a negative errno.
 */
int ota_write_begin(enum ota_type type, size_t size);
/* On MCUboot boards also -EBUSY while the running image is a test image not
 * confirmed yet (see ota_confirm()): the secondary slot holds the image to
 * revert to. */

/*
 * Append `len` bytes of the update.  Returns 0 or a negative errno (-EFBIG
 * past the size given to ota_write_begin()).  An error ends the update: later
 * calls return the same error; call ota_write_end() to drop the partial file.
 */
int ota_write(const void *buf, size_t len);

/*
 * Finish staging.  Fails with -EIO if the bytes written differ from the size
 * given to ota_write_begin(); the staged file is then deleted.
 */
int ota_write_end(void);

/*
 * The ready functions fail with -EBUSY between ota_write_begin() and
 * ota_write_end().
 *
 * This function is used to make a sketch ota file ready to be applied on the next reboot.
 * Under the hood this function currently renames the ota file to what the loader is going to be
 * looking for. This avoids unwanted ota starting when the ota file is not ready yet
 */
int ota_sketch_ready(void);

/*
 * This function is used to trigger an ota procedure for the sketch. You need to mark the sketch as
 * ready with `ota_sketch_ready` in order for it to be applied.
 */
int ota_sketch_start(void);

/*
 * This function is used to make a loader ota file ready to be applied on the next reboot.
 * Under the hood this function currently renames the ota file to what the bootloader is going to be
 * looking for. This avoids unwanted ota starting when the ota file is not ready yet
 */
int ota_loader_ready(void);

/*
 * This function is used to trigger an ota procedure for the loader. You need to mark the loader as
 * ready with `ota_loader_ready` in order for it to be applied.
 */
int ota_loader_start(void);

/*
 * Keep the running image. On boards whose MCUboot swaps updates in as a test,
 * an image that does not call this within CONFIG_LOADER_TRIAL_WINDOW_MS is
 * swapped back. Call it once the sketch works, e.g. after reaching its server
 * again. Does nothing where updates are not tested.
 */
int ota_confirm(void);

#ifdef __cplusplus
}
#endif
