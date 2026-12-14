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
	return DT_PROP(DT_GPARENT(DT_NODELABEL(slot1_partition)), erase_block_size);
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
 * secondary slot like the complete image. The host sends the whole image; the
 * flash layout of the running image (sketch_offset, erase_size, from
 * retrieve_flash_info()) tells where the sketch starts.
 *
 * The loader region between the header and the sketch is skipped when slot1
 * already holds the running image: a USB update copies slot1 to slot0 and
 * leaves it there, so slot1 has the same loader at the same place. Otherwise
 * (an OTA swap left the previous image in slot1, a board flashed without
 * slot1, a scrambled slot1) it is written from the stream like the rest.
 * Nothing checks that the skipped bytes equal the incoming loader: the host
 * picks this alternate only when the loader versions match, and MCUboot
 * rejects (and erases) a slot1 image whose hash does not match. */
struct sketch_dfu_state {
	uint32_t current_offset;
	/* leading pad bytes of a .dfu image still to drop */
	uint32_t skip;
	/* the loader region is written too, slot1 does not hold it */
	bool write_loader;
};

static struct sketch_dfu_state dfu_state = {.current_offset = 0};

/* MCUboot TLV area, as written by imgtool */
#define IMAGE_TLV_INFO_MAGIC 0x6907
#define IMAGE_TLV_SHA256     0x10
#define IMAGE_HASH_LEN       32

/* The image hash TLV of the image at 'off' in flash area 'id' */
static int image_hash(uint8_t id, uint32_t off, uint8_t hash[IMAGE_HASH_LEN]) {
	const struct flash_area *fa;

	struct {
		uint32_t magic;
		uint32_t load_addr;
		uint16_t hdr_size;
		uint16_t protect_tlv_size;
		uint32_t img_size;
	} hdr;

	struct {
		uint16_t magic;
		uint16_t tlv_tot;
	} info;

	struct {
		uint8_t type;
		uint8_t pad;
		uint16_t len;
	} tlv;

	uint32_t pos, end;
	int rc = flash_area_open(id, &fa);

	if (rc) {
		return rc;
	}

	rc = -ENOENT;
	if (flash_area_read(fa, off, &hdr, sizeof(hdr)) || hdr.magic != MCUBOOT_IMAGE_MAGIC) {
		goto out;
	}

	/* The hash is in the unprotected TLV area, after the protected one */
	pos = off + hdr.hdr_size + hdr.img_size + hdr.protect_tlv_size;
	if (flash_area_read(fa, pos, &info, sizeof(info)) || info.magic != IMAGE_TLV_INFO_MAGIC) {
		goto out;
	}

	end = MIN(pos + info.tlv_tot, fa->fa_size);
	for (pos += sizeof(info); pos + sizeof(tlv) <= end; pos += sizeof(tlv) + tlv.len) {
		if (flash_area_read(fa, pos, &tlv, sizeof(tlv))) {
			break;
		}
		if (tlv.type == IMAGE_TLV_SHA256 && tlv.len == IMAGE_HASH_LEN) {
			rc = flash_area_read(fa, pos + sizeof(tlv), hash, IMAGE_HASH_LEN);
			break;
		}
	}
out:
	flash_area_close(fa);
	return rc;
}

/* slot1 holds the running image, where this alternate writes it */
static bool slot1_holds_running_image(uint32_t img_start) {
	uint8_t h0[IMAGE_HASH_LEN];
	uint8_t h1[IMAGE_HASH_LEN];

	return image_hash(PARTITION_ID(slot0_partition), 0, h0) == 0 &&
		   image_hash(PARTITION_ID(slot1_partition), img_start, h1) == 0 &&
		   memcmp(h0, h1, IMAGE_HASH_LEN) == 0;
}

/* Check the layout and prepare slot1, before the first byte of the image is written */
static int sketch_update_start(const struct flash_area *fa, uint32_t img_start,
							   uint32_t usable_size, uint32_t start_offset,
							   struct sketch_dfu_state *data, const uint8_t *hdr,
							   uint32_t hdr_len) {
	struct squashed_layout_info info;
	int err;

	if (sketch_layout.sketch_offset == 0) {
		LOG_ERR("Flash parameter not set");
		return -EINVAL;
	}

	if (start_offset >= usable_size) {
		LOG_ERR("Sketch offset exceeds partition size");
		return -ENOSPC;
	}

	/* Before anything in slot1 is erased. The loader region is kept only if
	 * slot1 holds the running image and the incoming image has its layout
	 * (the host sends this alternate only with the running loader). */
	data->write_loader = true;
	if (hdr_len >= SQUASHED_LAYOUT_INFO_OFFSET + sizeof(info)) {
		memcpy(&info, &hdr[SQUASHED_LAYOUT_INFO_OFFSET], sizeof(info));
		data->write_loader = info.sketch_offset != sketch_layout.sketch_offset ||
							 info.erase_size != sketch_layout.erase_size ||
							 !slot1_holds_running_image(img_start);
	}
	LOG_INF("Loader region %s", data->write_loader ? "written" : "kept");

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

	/* The other blocks are erased as the write reaches them */
	err = flash_area_erase(fa, img_start, sketch_layout.erase_size);
	if (err) {
		LOG_ERR("Flash area erase failed (%d)", err);
	}
	return err;
}

static int dynamic_flash_write(void *const priv, const uint32_t block, const uint16_t size,
							   const uint8_t buf[static CONFIG_USBD_DFU_TRANSFER_SIZE]) {
	const struct flash_area *fa;
	struct sketch_dfu_state *const data = priv;
	int err = 0;

	if (size == 0) {
		return 0;
	}

	if (sketch_layout.erase_size == 0) {
		LOG_ERR("Flash parameter not set");
		return -EINVAL;
	}

	err = flash_area_open(UPDATE_PARTITION_ID, &fa);
	if (err) {
		LOG_ERR("Failed to open flash area (err %d)", err);
		return err;
	}

	size_t wbs = flash_get_write_block_size(flash_area_get_device(fa));

	/* With swap-using-offset the image starts one erase block into slot1 */
	uint32_t img_start = slot1_image_start();
	/* The image must end before the MCUboot trailer */
	uint32_t usable_size = (uint32_t)slot1_trailer_offset(fa) - img_start;
	/* The erase block holding the first byte of the sketch: when it is shared
	 * with the end of the loader, it is rewritten from the stream as well */
	uint32_t start_offset =
		(sketch_layout.sketch_offset / sketch_layout.erase_size) * sketch_layout.erase_size;

	if (block == 0) {
		data->current_offset = 0;
		data->skip = dfu_image_pad(buf, size, img_start);
	}

	uint32_t buf_offset = MIN(size, data->skip);
	uint32_t remaining_size = size - buf_offset;

	data->skip -= buf_offset;

	/* Before the first byte of the image: check the layout, prepare slot1 */
	if (remaining_size > 0 && data->current_offset == 0) {
		err = sketch_update_start(fa, img_start, usable_size, start_offset, data, &buf[buf_offset],
								  remaining_size);
		if (err) {
			goto end;
		}
	}

	/* Where the stream is written again after the header */
	uint32_t resume = data->write_loader ? sketch_layout.erase_size : start_offset;

	while (remaining_size > 0) {
		uint32_t process_size;

		/* Loader region kept: skip it in the stream */
		if (data->current_offset >= sketch_layout.erase_size && data->current_offset < resume) {
			process_size = MIN(remaining_size, resume - data->current_offset);
			data->current_offset += process_size;
			buf_offset += process_size;
			remaining_size -= process_size;
			continue;
		}

		if (data->current_offset >= usable_size) {
			LOG_ERR("Write offset 0x%08x exceeds partition size", data->current_offset);
			err = -ENOSPC;
			goto end;
		}

		uint32_t write_offset = img_start + data->current_offset;

		process_size = MIN(remaining_size, usable_size - data->current_offset);
		/* Never cross into an erase block that is not erased yet */
		process_size = MIN(process_size, sketch_layout.erase_size -
											 (data->current_offset % sketch_layout.erase_size));

		/* Erase each block after the header as the write reaches it */
		if (data->current_offset >= sketch_layout.erase_size &&
			data->current_offset % sketch_layout.erase_size == 0) {
			err = flash_area_erase(fa, write_offset, sketch_layout.erase_size);
			if (err) {
				LOG_ERR("Flash erase failed at offset 0x%08x (%d)", write_offset, err);
				goto end;
			}
		}

		/* Rounded up to the write block size: the trailing bytes of buf are
		 * written too */
		err = flash_area_write(fa, write_offset, &buf[buf_offset], ROUND_UP(process_size, wbs));
		if (err) {
			LOG_ERR("Flash write failed at offset 0x%08x", write_offset);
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
