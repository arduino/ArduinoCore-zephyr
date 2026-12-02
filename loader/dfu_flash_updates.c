/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifdef CONFIG_USE_DFU_FLASH_UPDATES

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/devicetree/fixed-partitions.h>
#include <zephyr/retention/bootmode.h>
#include <zephyr/usb/usbd.h>
#include <zephyr/usb/class/usbd_dfu.h>
#include <zephyr/dfu/mcuboot.h>
#include <zephyr/dfu/flash_img.h>
#include <zephyr/logging/log.h>
#include "../cores/arduino/zephyr_sketch_header.h"
#if defined(CONFIG_USB_DFU_WINUSB_MSOS2)
#include "../cores/arduino/usb_dfu_msosv2.h"
#endif
LOG_MODULE_REGISTER(dfu_flash_updates);

#include "dfu_flash_updates.h"
#include "sketch_layout.h"
#include "fading_blink_led.h"
#include "slot1_trailer.h"

bool check_dfu_mode_requested(void) {
	int rc = bootmode_check(LOADER_DFU_BOOT_MODE);

	if (rc < 0) {
		LOG_ERR("Unable to read the boot mode (%d)", rc);
		return false;
	}
	if (rc == 1) {
		if (bootmode_clear() < 0) {
			LOG_ERR("Unable to clear the boot mode");
		}
		return true;
	}
	return false;
}

/* MCUboot image header magic (IMAGE_MAGIC) */
#define MCUBOOT_IMAGE_MAGIC 0x96f3b83dU

/* Where an update starts in slot1: one sector in with swap-using-offset, as
 * flash_img writes it, whatever the swap state. */
static uint32_t slot1_image_start(void) {
#if defined(CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_USING_OFFSET)
	return DT_PROP(DT_MTD_FROM_FIXED_PARTITION(DT_NODELABEL(slot1_partition)), erase_block_size);
#else
	return 0;
#endif
}

/*
 * A .dfu image (zephyr-sketch-tool --dfu_offset, for MCUboot's own USB DFU)
 * starts with the erased sector that swap-using-offset keeps in front of the
 * image in slot1. The loader places the image at that offset by itself: drop
 * the sector, recognized by the missing MCUboot magic at the start of the
 * download. img_start is 0 for any other slot or mode: nothing is dropped.
 */
static uint32_t dfu_image_pad(const uint8_t *buf, uint16_t size, uint32_t img_start) {
	if (img_start == 0 || size < sizeof(uint32_t) || sys_get_le32(buf) == MCUBOOT_IMAGE_MAGIC) {
		return 0;
	}
	return img_start;
}

struct usbd_dfu_flash_data {
	struct flash_img_context fi_ctx;
	uint32_t last_block;
	/* leading pad bytes of a .dfu image still to drop */
	uint32_t skip;
	const uint8_t id;

	union {
		uint32_t uploaded;
		uint32_t downloaded;
	};
};

static int dfu_flash_read(void *const priv, const uint32_t block, const uint16_t size,
						  uint8_t buf[static CONFIG_USBD_DFU_TRANSFER_SIZE]) {
	struct usbd_dfu_flash_data *const data = priv;
	const struct flash_area *fa;
	uint32_t to_upload;
	int len;
	int ret;

	if (size == 0) {
		return 0;
	}

	if (block == 0) {
		data->last_block = 0;
		data->uploaded = 0;
	} else if (data->last_block + 1U != block) {
		return -EINVAL;
	}

	ret = flash_area_open(data->id, &fa);
	if (ret) {
		return ret;
	}

	to_upload = fa->fa_size - data->uploaded;
	len = (to_upload < size) ? (int)to_upload : (int)size;

	ret = flash_area_read(fa, data->uploaded, buf, len);
	flash_area_close(fa);
	if (ret) {
		return ret;
	}

	data->last_block = block;
	data->uploaded += len;

	return len;
}

static int dfu_flash_write(void *const priv, const uint32_t block, const uint16_t size,
						   const uint8_t buf[static CONFIG_USBD_DFU_TRANSFER_SIZE]) {
	struct usbd_dfu_flash_data *const data = priv;
	const bool flush = (size == 0);
	int ret;

	if (block == 0) {
		if (flash_img_init_id(&data->fi_ctx, data->id)) {
			return -EINVAL;
		}

		if (data->id == PARTITION_ID(slot1_partition)) {
			/* flash_img does not erase the whole trailer: clear a stale
			 * one left by a previous update so boot_request_upgrade()
			 * writes a fresh one for this permanent USB update. */
			if (slot1_erase_trailer(data->fi_ctx.flash_area)) {
				return -EIO;
			}
		}

		data->last_block = 0;
		data->downloaded = 0;

		if (size == 0) {
			/* Nothing to download */
			return 0;
		}
	} else if (data->last_block + 1U != block) {
		return -EINVAL;
	}

	if (block == 0) {
		data->skip = dfu_image_pad(
			buf, size, data->id == PARTITION_ID(slot1_partition) ? slot1_image_start() : 0);
	}

	const uint16_t drop = MIN(size, data->skip);

	data->skip -= drop;
	if (size - drop > 0 || flush) {
		ret = flash_img_buffered_write(&data->fi_ctx, &buf[drop], size - drop, flush);
		if (ret) {
			return ret;
		}
	}

	data->last_block = block;
	data->downloaded += size;

	return 0;
}

/* Loader update image: writes to the MCUboot secondary slot (slot1_partition) */
static bool slot1_next(void *priv, enum usb_dfu_state state, enum usb_dfu_state next) {
	ARG_UNUSED(priv);

	if (state == DFU_MANIFEST_SYNC && next == DFU_IDLE) {
		LOG_INF("Loader update download finished, requesting MCUboot upgrade");
		if (IS_ENABLED(CONFIG_BOOTLOADER_MCUBOOT)) {
			boot_request_upgrade(BOOT_UPGRADE_PERMANENT);
		}
	}

	return true;
}

static struct usbd_dfu_flash_data slot1_data = {
	.id = PARTITION_ID(slot1_partition),
};

USBD_DFU_DEFINE_IMG(all_image, "complete_image", &slot1_data, dfu_flash_read, dfu_flash_write,
					slot1_next);

/* User sketch update image: writes directly to the user_sketch partition. A squashed
 * image has no such partition, its sketch image is a dynamic alternate instead. */
#ifndef CONFIG_USE_LOADER_AND_BINARY_SQUASHED

static bool user_sketch_next(void *priv, enum usb_dfu_state state, enum usb_dfu_state next) {
	ARG_UNUSED(priv);

	if (state == DFU_MANIFEST_SYNC && next == DFU_IDLE) {
		LOG_INF("Sketch update download finished");
		/* TODO: verify the sketch signature before marking it usable */
	}

	return true;
}

static struct usbd_dfu_flash_data user_sketch_data = {
	.id = PARTITION_ID(user_sketch),
};

USBD_DFU_DEFINE_IMG(sketch_image, "sketch", &user_sketch_data, dfu_flash_read, dfu_flash_write,
					user_sketch_next);

#endif /* !CONFIG_USE_LOADER_AND_BINARY_SQUASHED */

#ifdef CONFIG_USE_LOADER_AND_BINARY_SQUASHED

#define UPDATE_PARTITION_ID PARTITION_ID(slot1_partition)

/* Dynamic "sketch" alternate of a squashed image, written to the MCUboot
 * secondary slot like the complete image. The host sends the whole image: the
 * flash layout of the running image (sketch_offset, erase_size, sketch_blocks,
 * from retrieve_flash_info()) tells where the sketch starts, and the loader
 * region before it is compared with slot1 and only rewritten where it differs.
 * A blind skip is not enough: after a swap slot1 holds the previous image
 * one sector lower, and after an image with a different loader slot1 holds
 * that loader, so slot1 would end up with an image MCUboot rejects. */
struct sketch_dfu_state {
	uint32_t current_offset;
	/* leading pad bytes of a .dfu image still to drop */
	uint32_t skip;
	/* slot1 prepared for this download */
	bool started;
};

static struct sketch_dfu_state dfu_state = {.current_offset = 0};

/* One erase block of the loader region, buffered to compare it with slot1 */
#define GAP_SECTOR_MAX DT_PROP_OR(DT_GPARENT(DT_NODELABEL(slot1_partition)), erase_block_size, 4096)
#define GAP_CMP_CHUNK  256

static struct {
	uint8_t buf[GAP_SECTOR_MAX] __aligned(4);
	uint32_t fill;
	uint32_t rewritten;
	uint32_t skipped;
} gap;

static int gap_flush(const struct flash_area *fa, uint32_t off, uint32_t sector) {
	uint8_t tmp[GAP_CMP_CHUNK];
	bool equal = true;
	bool erased = true;
	int err;

	for (uint32_t i = 0; i < gap.fill && (equal || erased); i += GAP_CMP_CHUNK) {
		uint32_t n = MIN(GAP_CMP_CHUNK, gap.fill - i);

		err = flash_area_read(fa, off + i, tmp, n);
		if (err) {
			return err;
		}
		equal = equal && memcmp(tmp, &gap.buf[i], n) == 0;
		for (uint32_t j = 0; erased && j < n; j++) {
			erased = tmp[j] == 0xff;
		}
	}

	if (equal) {
		gap.skipped++;
	} else {
		if (gap.fill != sector) {
			LOG_ERR("Loader region end 0x%08x not sector aligned", off + gap.fill);
			return -EINVAL;
		}
		if (!erased) {
			err = flash_area_erase(fa, off, sector);
			if (err) {
				return err;
			}
		}
		err = flash_area_write(fa, off, gap.buf, sector);
		if (err) {
			return err;
		}
		gap.rewritten++;
	}

	gap.fill = 0;
	return 0;
}

/* Check the layout and prepare slot1, before the first byte of the image is written */
static int sketch_update_start(const struct flash_area *fa, uint32_t img_start,
							   uint32_t usable_size, uint32_t start_offset) {
	int err;

	if (sketch_layout.sketch_offset == 0) {
		LOG_ERR("Flash parameter not set");
		return -EINVAL;
	}

	if (sketch_layout.erase_size > GAP_SECTOR_MAX) {
		LOG_ERR("Erase size 0x%x larger than the loader region buffer", sketch_layout.erase_size);
		return -ENOTSUP;
	}

	/* The incoming sketch may be larger or smaller than the installed one:
	 * its end is checked while it is written (case 3). */
	if (start_offset >= usable_size) {
		LOG_ERR("Sketch offset exceeds partition size");
		return -ENOSPC;
	}

	/* Clear a stale trailer left by a previous update so
	 * boot_request_upgrade() writes a fresh one for this
	 * permanent USB update. */
	err = slot1_erase_trailer(fa);
	if (err) {
		LOG_ERR("Trailer erase failed (%d)", err);
		return err;
	}

	/* With swap-using-offset, the sector in front of the image must be erased:
	 * after a swap it holds the header of the previous image, and MCUboot then
	 * takes the upload as written at the wrong address and drops it. */
	if (img_start > 0) {
		err = flash_area_erase(fa, 0, img_start);
		if (err) {
			LOG_ERR("Flash area erase failed - 0 (%d)", err);
			return err;
		}
	}

	LOG_INF("Erase header (1) 0x%08x bytes at offset 0x%08x", sketch_layout.erase_size, img_start);
	err = flash_area_erase(fa, img_start, sketch_layout.erase_size);
	if (err) {
		LOG_ERR("Flash area erase failed (%d)", err);
		return err;
	}

	if (start_offset > 0) {
		LOG_INF("Erase sketch initial block (2) 0x%08x bytes at offset 0x%08x",
				sketch_layout.erase_size, img_start + start_offset);
		err = flash_area_erase(fa, img_start + start_offset, sketch_layout.erase_size);
		if (err) {
			LOG_ERR("Flash area erase failed - 2 (%d)", err);
			return err;
		}
	}

	return 0;
}

static int dynamic_flash_write(void *const priv, const uint32_t block, const uint16_t size,
							   const uint8_t buf[static CONFIG_USBD_DFU_TRANSFER_SIZE]) {
	const struct flash_area *fa;
	struct sketch_dfu_state *const data = priv;
	int err = 0;

	if (size == 0) {
		LOG_INF("Loader region: %u sectors kept, %u rewritten", gap.skipped, gap.rewritten);
		return 0;
	}

	if (sketch_layout.erase_size == 0) {
		LOG_ERR("Flash parameter not set");
		return -EINVAL;
	}

	/* The sketch region starts at the erase block holding the first byte of
	 * the sketch: when it is shared with the end of the loader, that block is
	 * erased and rewritten from the host stream as well. */
	uint32_t start_offset =
		(sketch_layout.sketch_offset / sketch_layout.erase_size) * sketch_layout.erase_size;

	err = flash_area_open(UPDATE_PARTITION_ID, &fa);
	if (err) {
		LOG_ERR("Failed to open flash area (err %d)", err);
		return err;
	}

	/* Get hardware write block size directly from the flash device */
	size_t wbs = flash_get_write_block_size(flash_area_get_device(fa));

	/* With swap-using-offset MCUboot reserves slot1's first flash erase
	 * block for its swap status; the image itself (what this alternate
	 * writes) starts right after it instead of at offset 0. */
	uint32_t img_start = slot1_image_start();
	/* The image must end before the MCUboot trailer. */
	uint32_t usable_size = (uint32_t)slot1_trailer_offset(fa) - img_start;

	if (block == 0) {
		data->current_offset = 0;
		data->skip = dfu_image_pad(buf, size, img_start);
		data->started = false;
		gap.fill = 0;
		gap.rewritten = 0;
		gap.skipped = 0;
	}

	uint32_t buf_offset = MIN(size, data->skip);
	uint32_t remaining_size = size - buf_offset;

	data->skip -= buf_offset;

	if (remaining_size > 0 && !data->started) {
		err = sketch_update_start(fa, img_start, usable_size, start_offset);
		if (err) {
			goto end;
		}
		data->started = true;
	}

	while (remaining_size > 0) {
		uint32_t write_offset;
		uint32_t process_size;

		/* Case 1: Header region */
		if (data->current_offset < sketch_layout.erase_size) {
			process_size = MIN(remaining_size, sketch_layout.erase_size - data->current_offset);
			write_offset = img_start + data->current_offset;
		}
		/* Case 2: Loader region between header and sketch (compared, see gap_flush) */
		else if (data->current_offset < start_offset) {
			process_size = MIN(remaining_size, MIN(start_offset - data->current_offset,
												   sketch_layout.erase_size - gap.fill));
			memcpy(&gap.buf[gap.fill], &buf[buf_offset], process_size);
			gap.fill += process_size;
			data->current_offset += process_size;
			buf_offset += process_size;
			remaining_size -= process_size;

			if (gap.fill == sketch_layout.erase_size || data->current_offset == start_offset) {
				err = gap_flush(fa, img_start + data->current_offset - gap.fill,
								sketch_layout.erase_size);
				if (err) {
					LOG_ERR("Loader region update failed (%d)", err);
					goto end;
				}
			}
			continue;
		}
		/* Case 3: Sketch region */
		else {
			if (data->current_offset >= usable_size) {
				LOG_ERR("Write offset 0x%08x exceeds partition size", data->current_offset);
				err = -ENOSPC;
				goto end;
			}

			write_offset = img_start + data->current_offset;
			process_size = MIN(remaining_size, usable_size - data->current_offset);
			/* Never cross into an erase block that is not erased yet. */
			process_size = MIN(process_size, sketch_layout.erase_size -
												 (data->current_offset % sketch_layout.erase_size));

			/* Erase dynamically as we cross into a new block */
			if (data->current_offset > start_offset &&
				(data->current_offset % sketch_layout.erase_size == 0)) {
				LOG_INF("Dynamically erasing block of size 0x%08x at offset 0x%08x",
						sketch_layout.erase_size, write_offset);
				err = flash_area_erase(fa, write_offset, sketch_layout.erase_size);
				if (err) {
					LOG_ERR("Dynamic flash area erase failed at offset 0x%08x (%d)", write_offset,
							err);
					goto end;
				}
			}
		}

		/*
		 * Round up length to align with hardware write block size.
		 * Extra uninitialized trailing bytes from buf will be written to flash.
		 */
		size_t write_len = ROUND_UP(process_size, wbs);

		err = flash_area_write(fa, write_offset, &buf[buf_offset], write_len);
		if (err) {
			LOG_ERR("Flash write failed at offset 0x%08x (len %zu)", write_offset, write_len);
			goto end;
		}

		data->current_offset += process_size;
		buf_offset += process_size;
		remaining_size -= process_size;
	}

end:
	flash_area_close(fa);
	return err;
}

USBD_DFU_DEFINE_IMG(sketch_image, "sketch", &dfu_state, NULL, dynamic_flash_write, slot1_next);

#endif /* CONFIG_USE_LOADER_AND_BINARY_SQUASHED */

/* +++ DFU USB CONFIGURATION and FUNCTIONS +++ */

USBD_DEVICE_DEFINE(dfu_usbd, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)), CONFIG_USB_DEVICE_VID,
				   CONFIG_USB_DEVICE_PID + CONFIG_USB_DEVICE_DFU_PID_OFFSET);

USBD_DESC_LANG_DEFINE(sample_lang);
USBD_DESC_CONFIG_DEFINE(fs_cfg_desc, "DFU FS Configuration");
USBD_DESC_CONFIG_DEFINE(hs_cfg_desc, "DFU HS Configuration");

USBD_DESC_MANUFACTURER_DEFINE(sample_mfr, CONFIG_USB_DEVICE_MANUFACTURER);
USBD_DESC_PRODUCT_DEFINE(sample_product, CONFIG_USB_DEVICE_PRODUCT " DFU");
/* Derive the serial number from the STM32 unique ID via hwinfo, same as
 * MCUboot's DFU (usbd_dfu.c), so the serial stays identical no matter which
 * DFU mode (double-tap/MCUboot or 1200bps-touch/loader) the host sees. */
IF_ENABLED(CONFIG_HWINFO, (USBD_DESC_SERIAL_NUMBER_DEFINE(sample_sn)));

static const uint8_t dfu_attributes = USB_SCD_SELF_POWERED | USB_SCD_REMOTE_WAKEUP;

USBD_CONFIGURATION_DEFINE(sample_fs_config, dfu_attributes, 100, &fs_cfg_desc);
USBD_CONFIGURATION_DEFINE(sample_hs_config, dfu_attributes, 100, &hs_cfg_desc);

K_SEM_DEFINE(dfu_update_sem, 0, 1);

static void dfu_msg_cb(struct usbd_context *const usbd_ctx, const struct usbd_msg *const msg) {
	LOG_INF("USBD message: %s", usbd_msg_type_string(msg->type));

	if (usbd_can_detect_vbus(usbd_ctx)) {
		if (msg->type == USBD_MSG_VBUS_READY) {
			usbd_enable(usbd_ctx);
		}
		if (msg->type == USBD_MSG_VBUS_REMOVED) {
			usbd_disable(usbd_ctx);
		}
	}

	if (msg->type == USBD_MSG_DFU_DOWNLOAD_COMPLETED) {
		LOG_INF("DFU firmware download completed");

		/* Unlock the thread waiting for the update */
		k_sem_give(&dfu_update_sem);
	}
}

/* blocking function - it waits until a dfu update is performed */
static void dfu_update(void) {
	int err;

	LOG_INF("Initializing USB DFU mode...");

	err = usbd_add_descriptor(&dfu_usbd, &sample_lang);
	if (err) {
		LOG_ERR("Failed to initialize language descriptor (%d)", err);
		return;
	}

	err = usbd_add_descriptor(&dfu_usbd, &sample_mfr);
	if (err) {
		LOG_ERR("Failed to initialize manufacturer descriptor (%d)", err);
		return;
	}

	err = usbd_add_descriptor(&dfu_usbd, &sample_product);
	if (err) {
		LOG_ERR("Failed to initialize product descriptor (%d)", err);
		return;
	}

	IF_ENABLED(CONFIG_HWINFO, (
		err = usbd_add_descriptor(&dfu_usbd, &sample_sn);
		if (err) {
			LOG_ERR("Failed to initialize serial number descriptor (%d)", err);
			return;
		}
	))

	if (usbd_caps_speed(&dfu_usbd) == USBD_SPEED_HS) {
		usbd_add_configuration(&dfu_usbd, USBD_SPEED_HS, &sample_hs_config);
		usbd_register_class(&dfu_usbd, "dfu_dfu", USBD_SPEED_HS, 1);
		usbd_device_set_code_triple(&dfu_usbd, USBD_SPEED_HS, 0, 0, 0);
	}

	err = usbd_add_configuration(&dfu_usbd, USBD_SPEED_FS, &sample_fs_config);
	if (err) {
		LOG_ERR("Failed to add Full-Speed configuration");
		return;
	}

	err = usbd_register_class(&dfu_usbd, "dfu_dfu", USBD_SPEED_FS, 1);
	if (err) {
		LOG_ERR("Failed to add register classes");
		return;
	}

	usbd_device_set_code_triple(&dfu_usbd, USBD_SPEED_FS, 0, 0, 0);

#if defined(CONFIG_USB_DFU_WINUSB_MSOS2)
	err = arduino_dfu_msos_register(&dfu_usbd, false);
	if (err != 0) {
		LOG_ERR("Failed to register DFU Microsoft OS descriptors (%d)", err);
		return;
	}
#endif

	err = usbd_init(&dfu_usbd);
	if (err) {
		LOG_ERR("Failed to initialize USB device support");
		return;
	}

	/* From here on the USB device is initialized: release it on failure so
	 * the loader can bring up its own USB stack afterwards. */
	err = usbd_msg_register_cb(&dfu_usbd, dfu_msg_cb);
	if (err) {
		LOG_ERR("Failed to register message callback");
		usbd_shutdown(&dfu_usbd);
		return;
	}

	err = usbd_enable(&dfu_usbd);
	if (err) {
		LOG_ERR("Failed to enable USB device support");
		usbd_shutdown(&dfu_usbd);
		return;
	}

	LOG_INF("USB initialized. Waiting indefinitely for DFU update...");

	k_sem_take(&dfu_update_sem, K_FOREVER);

	/*
	 * The completion message is published while the last GETSTATUS is
	 * answered: only let that reply leave before dropping the connection.
	 */
	k_msleep(50);

	LOG_INF("DFU operation fulfilled. Deinitializing USB...");

	usbd_disable(&dfu_usbd);
	usbd_shutdown(&dfu_usbd);

	LOG_INF("Rebooting to apply MCUboot upgrade...");
	sys_reboot(SYS_REBOOT_COLD);
}

void wait_for_dfu_update(void) {
	fading_blink_led_start();
	/* waits for dfu update */
	dfu_update();
	fading_blink_led_stop();
}

#endif /* CONFIG_USE_DFU_FLASH_UPDATES */
