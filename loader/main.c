/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "zephyr/sys/printk.h"
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(sketch);

#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/llext/llext.h>
#include <zephyr/llext/buf_loader.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_uart.h>
#include <zephyr/logging/log_ctrl.h>

#include <stdlib.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/uart/cdc_acm.h>
#include <zephyr/drivers/uart.h>

#include <zephyr/devicetree/fixed-partitions.h>
#include "../cores/arduino/zephyr_sketch_header.h"
#include "ota/ota_sketch_check.h"
#include "error_led.h"

#ifdef CONFIG_ARCH_POSIX
#include <string.h>
#include <posix_board_if.h>

/* true if a sketch file was mapped at CONFIG_ARDUINO_NATIVE_SKETCH_BASE */
bool native_sketch_loaded(void);
#endif

extern struct k_thread z_main_thread;

#define SKETCH_RAM_BUFFER_LEN 131072

#include "sketch_layout.h"
#ifdef CONFIG_USE_DFU_FLASH_UPDATES
#include "dfu_flash_updates.h"
#endif
#ifdef CONFIG_RETENTION_BOOT_MODE
#include <zephyr/retention/bootmode.h>
#endif

/* Need to replicate logic from zephyrSerial.h to avoid C++ here */
#define ZARD_BOARD_HAS_SERIALUSB                                                                   \
	DT_NODE_HAS_PROP(DT_PATH(zephyr_user), cdc_acm_serial) && CONFIG_USBD_CDC_ACM_CLASS
#define ZARD_FIRST_SERIAL_IS_SERIALUSB                                                             \
	ZARD_BOARD_HAS_SERIALUSB && !(DT_NODE_HAS_PROP(DT_PATH(zephyr_user), arduino_router_serial))

#if ZARD_FIRST_SERIAL_IS_SERIALUSB
const struct device *const usb_dev =
	DEVICE_DT_GET(DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), cdc_acm_serial, 0));

#include <zephyr/usb/usbd.h>
#include <zephyr/sys/reboot.h>
struct usbd_context *usbd_init_device(usbd_msg_cb_t msg_cb);
static struct usbd_context *_usbd = NULL;

int usbd_config_set(struct usbd_context *uds_ctx, uint8_t new_cfg);

/* Enter a bootloader after the reset: the loader DFU, if the loader has it,
 * else MCUboot's recovery, through the retention boot mode. */
__attribute__((weak)) void _on_1200_bps(void) {
#if defined(CONFIG_USE_DFU_FLASH_UPDATES)
	(void)bootmode_set(LOADER_DFU_BOOT_MODE);
#elif defined(CONFIG_BOOTLOADER_MCUBOOT) && defined(CONFIG_RETENTION_BOOT_MODE)
	(void)bootmode_set(BOOT_MODE_TYPE_BOOTLOADER);
#endif
	sys_reboot(SYS_REBOOT_COLD);
}

int loader_usb_disable() {
	if (_usbd == NULL) {
		// USB was never brought up (loader_usb_enable() not reached, or it
		// failed). Without this guard usbd_shutdown() dereferences NULL and
		// the loader takes a usage fault instead of simply skipping teardown.
		return -ENODEV;
	}

	int err = usbd_disable(_usbd);
	if (err) {
		// at least reset the configuration
		usbd_config_set(_usbd, 0);
	}
	usbd_shutdown(_usbd);
	return err;
}

/* The 1200-bps touch arrives in a USB callback: reset from a work item instead. */
static void bootloader_reset_work_handler(struct k_work *work) {
	ARG_UNUSED(work);
	_on_1200_bps();
}

static K_WORK_DELAYABLE_DEFINE(bootloader_reset_work, bootloader_reset_work_handler);

static void loader_usb_msg_cb(struct usbd_context *const ctx, const struct usbd_msg *msg) {
	if (usbd_can_detect_vbus(ctx)) {
		if (msg->type == USBD_MSG_VBUS_READY) {
			usbd_enable(ctx);
		}
	}

	if (msg->type == USBD_MSG_CDC_ACM_LINE_CODING) {
		uint32_t baudrate;

		if (uart_line_ctrl_get(usb_dev, UART_LINE_CTRL_BAUD_RATE, &baudrate) == 0 &&
			baudrate == 1200) {
			k_work_schedule(&bootloader_reset_work, K_MSEC(100));
		}
	}

	/* DFU DETACH: same as the 1200-bps touch. */
	if (msg->type == USBD_MSG_DFU_APP_DETACH) {
		k_work_schedule(&bootloader_reset_work, K_MSEC(100));
	}
}

int loader_usb_enable(void) {
	int err;
	_usbd = usbd_init_device(loader_usb_msg_cb);
	if (_usbd == NULL) {
		return -ENODEV;
	}
	if (!usbd_can_detect_vbus(_usbd)) {
		err = usbd_enable(_usbd);
		if (err) {
			return err;
		}
	}
	return 0;
}

#if CONFIG_SHELL
/*
 * If the zephyr,shell-uart chosen device is a CDC-ACM port of its own, not the
 * sketch's 'Serial' port, the shell stays there. Otherwise it is moved to the
 * sketch's USB port once USB is enabled.
 */
#define SHELL_ON_OWN_CDC_PORT                                                                      \
	(DT_HAS_CHOSEN(zephyr_shell_uart) &&                                                           \
	 DT_NODE_HAS_COMPAT(DT_CHOSEN(zephyr_shell_uart), zephyr_cdc_acm_uart) &&                      \
	 !DT_SAME_NODE(DT_CHOSEN(zephyr_shell_uart),                                                   \
				   DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), cdc_acm_serial, 0)))

#if SHELL_ON_OWN_CDC_PORT
static const struct device *const shell_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_shell_uart));
#else
static int enable_shell_usb(void) {
	bool log_backend = CONFIG_SHELL_BACKEND_SERIAL_LOG_LEVEL > 0;
	uint32_t level = (CONFIG_SHELL_BACKEND_SERIAL_LOG_LEVEL > LOG_LEVEL_DBG) ?
						 CONFIG_LOG_MAX_LEVEL :
						 CONFIG_SHELL_BACKEND_SERIAL_LOG_LEVEL;
	static const struct shell_backend_config_flags cfg_flags = SHELL_DEFAULT_BACKEND_CONFIG_FLAGS;

	shell_init(shell_backend_uart_get_ptr(), usb_dev, cfg_flags, log_backend, level);

	return 0;
}
#endif
#endif
#endif

#ifdef CONFIG_USERSPACE
K_THREAD_STACK_DEFINE(llext_stack, CONFIG_MAIN_STACK_SIZE);
struct k_thread llext_thread;

void llext_entry(void *arg0, void *arg1, void *arg2) {
	void (*fn)(struct llext_loader *, struct llext *) = arg0;
	fn(arg1, arg2);
}
#endif /* CONFIG_USERSPACE */

/* Export Flash parameters for use by core building scripts */
#ifdef CONFIG_ARCH_POSIX
__attribute__((retain)) const uintptr_t sketch_base_addr = CONFIG_ARDUINO_NATIVE_SKETCH_BASE;
__attribute__((retain)) const uintptr_t sketch_max_size = CONFIG_ARDUINO_NATIVE_SKETCH_MAX_SIZE;
#elif defined(CONFIG_USE_LOADER_AND_BINARY_SQUASHED)
/* The sketch follows the loader in slot0: its position depends on the loader size, so the
 * build script derives it from the layout of the slot (the erase size is 0 if the flash node
 * does not have an erase-block-size property). */
__attribute__((retain)) const uintptr_t squash_slot_addr =
	DT_PARTITION_ADDR(DT_NODELABEL(slot0_partition));
__attribute__((retain)) const uintptr_t squash_slot_size =
	DT_REG_SIZE(DT_NODELABEL(slot0_partition));
__attribute__((retain)) const uintptr_t squash_erase_size =
	DT_PROP_OR(DT_GPARENT(DT_NODELABEL(slot0_partition)), erase_block_size, 0);
#else
__attribute__((retain)) const uintptr_t sketch_base_addr =
	DT_PARTITION_ADDR(DT_NODELABEL(user_sketch));
__attribute__((retain)) const uintptr_t sketch_max_size = DT_REG_SIZE(DT_NODELABEL(user_sketch));
#endif

/* Determine start address of the loader application */
#if DT_HAS_PARTITION_LABEL(image_0) /* "image_0" partition address */
#define LOADER_BASE_ADDR DT_PARTITION_ADDR(DT_NODE_BY_PARTITION_LABEL(image_0))
#elif DT_HAS_CHOSEN(zephyr_code_partition) /* code partition address */
#define LOADER_BASE_ADDR DT_PARTITION_ADDR(DT_CHOSEN(zephyr_code_partition))
#elif CONFIG_FLASH_LOAD_OFFSET /* load offset from Kconfig */
#define LOADER_BASE_ADDR (CONFIG_FLASH_BASE_ADDRESS + CONFIG_FLASH_LOAD_OFFSET)
#else /* default: start of Flash */
#define LOADER_BASE_ADDR CONFIG_FLASH_BASE_ADDRESS
#endif
__attribute__((retain)) const uintptr_t loader_base_addr = LOADER_BASE_ADDR;

/* Determine maximum size of the loader application */
#if DT_HAS_PARTITION_LABEL(image_0) /* "image_0" partition size */
#define LOADER_MAX_SIZE DT_REG_SIZE(DT_NODE_BY_PARTITION_LABEL(image_0))
#elif CONFIG_FLASH_LOAD_SIZE > 0 /* forced value from Kconfig */
#define LOADER_MAX_SIZE CONFIG_FLASH_LOAD_SIZE
#elif CONFIG_FLASH_USES_MAPPED_PARTITION /* size of the mapped code partition */
#define LOADER_MAX_SIZE DT_REG_SIZE(DT_CHOSEN(zephyr_code_partition))
#elif CONFIG_FLASH_LOAD_OFFSET /* heuristic: size of Flash minus load offset */
#define LOADER_MAX_SIZE (DT_REG_SIZE(DT_CHOSEN(zephyr_flash)) - CONFIG_FLASH_LOAD_OFFSET)
#else /* default: size of whole Flash */
#define LOADER_MAX_SIZE DT_REG_SIZE(DT_CHOSEN(zephyr_flash))
#endif
__attribute__((retain)) const uintptr_t loader_max_size = LOADER_MAX_SIZE;

struct backup_store {
	uint32_t wait_for_app_magic;
};
#ifndef CONFIG_ARCH_POSIX
extern volatile __stm32_backup_sram_section struct backup_store backup;
#endif

static int loader(const struct shell *sh) {
#ifdef CONFIG_ARCH_POSIX
	uintptr_t base_addr = CONFIG_ARDUINO_NATIVE_SKETCH_BASE;

	char header[SKETCH_HEADER_LEN] = {0};
	if (native_sketch_loaded()) {
		memcpy(header, (const void *)base_addr, sizeof(header));
	}
#else
	const struct flash_area *fa;
	int rc;

	/* Test that attempting to open a disabled flash area fails */
	rc = flash_area_open(sketch_layout.fa_id, &fa);
	if (rc) {
		printk("Failed to open flash area, rc %d\n", rc);
		recoverable_error_led();
		return rc;
	}

#if defined(CONFIG_OTA_BACKEND_FS)
	try_ota_update(fa);
#endif

	uintptr_t base_addr = sketch_layout.sketch_addr;

	char header[SKETCH_HEADER_LEN];
	rc = flash_area_read(fa, sketch_layout.sketch_offset, header, sizeof(header));
	if (rc) {
		printk("Failed to read header, rc %d\n", rc);
		recoverable_error_led();
		return rc;
	}
#endif /* CONFIG_ARCH_POSIX */

	bool sketch_valid = true;
	struct sketch_header_v1 *sketch_hdr = (struct sketch_header_v1 *)(header + 7);
	if (sketch_header_v1_verify(sketch_hdr) != 0) {
		printk("Invalid sketch header\n");
		sketch_valid = false;
		// This is not a valid sketch, but try to start a shell anyway
	}

#if ZARD_FIRST_SERIAL_IS_SERIALUSB
#ifdef CONFIG_USE_DFU_FLASH_UPDATES
	/* An invalid sketch goes to the DFU, which needs the controller. */
	int debug = sketch_valid && (sketch_hdr->flags & SKETCH_FLAG_DEBUG);
#else
	int debug = (!sketch_valid) || (sketch_hdr->flags & SKETCH_FLAG_DEBUG);
#endif
#if CONFIG_SHELL && SHELL_ON_OWN_CDC_PORT
	if (k_current_get() == &z_main_thread) {
		// the shell already runs on its own port, only enable USB
		loader_usb_enable();
		if (debug) {
			int dtr;
			do {
				// wait for the shell port to open
				uart_line_ctrl_get(shell_dev, UART_LINE_CTRL_DTR, &dtr);
				k_sleep(K_MSEC(100));
			} while (!dtr);
			LOG_INF("shell: port open (DTR set)");
		}
	}
#elif CONFIG_SHELL
	// Compare the thread object, not its name: k_thread_name_get() returns
	// NULL when CONFIG_THREAD_NAME is disabled, making the strcmp() undefined
	// behaviour and silently skipping USB setup on any board that does not
	// happen to enable it.
	if (k_current_get() == &z_main_thread) {
		// disables default shell on UART
		shell_uninit(shell_backend_uart_get_ptr(), NULL);
		// enables USB and starts the shell
		loader_usb_enable();
		int dtr;
		do {
			// wait for the serial port to open
			uart_line_ctrl_get(usb_dev, UART_LINE_CTRL_DTR, &dtr);
			k_sleep(K_MSEC(100));
		} while (!dtr);
		enable_shell_usb();
	}
#elif CONFIG_LOG
#if !CONFIG_USB_DEVICE_INITIALIZE_AT_BOOT
	if (debug) {
		loader_usb_enable();
	}
#endif
	for (int i = 0; i < log_backend_count_get(); i++) {
		const struct log_backend *backend;
		backend = log_backend_get(i);
		log_backend_init(backend);
		log_backend_enable(backend, backend->cb->ctx, CONFIG_LOG_DEFAULT_LEVEL);
		if (!debug) {
			break;
		}
	}
#endif
#endif

#if defined(CONFIG_BOARD_ARDUINO_UNO_Q) || defined(CONFIG_BOARD_ARDUINO_VENTUNO_Q)
	void matrixBegin(void);
	void matrixEnd(void);
	void matrixPlay(const uint8_t *buf, uint32_t len);
	void matrixSetGrayscaleBits(uint8_t _max);
	void matrixGrayscaleWrite(uint8_t *buf);
#include "bootanimation.h"
#include "usbanimation.h"

	uint8_t *_bootanimation = (uint8_t *)bootanimation;
	size_t _bootanimation_len = bootanimation_len;
	uint8_t *_bootanimation_end = (uint8_t *)bootanimation_end;
	size_t _bootanimation_end_len = bootanimation_end_len;

	__attribute__((packed)) struct bootanimation_user_data {
		size_t magic; // must be 0xBA for bootanimation
		size_t len_loop;
		size_t len_end;
		size_t empty;
		char buf_loop;
	};

	backup.wait_for_app_magic = 0;

	uintptr_t bootanimation_addr = DT_PARTITION_ADDR(DT_NODELABEL(bootanimation));

	struct bootanimation_user_data *user_bootanimation =
		(struct bootanimation_user_data *)bootanimation_addr;
	if (user_bootanimation->magic == 0xBA) {
		_bootanimation = &(user_bootanimation->buf_loop);
		_bootanimation_len = user_bootanimation->len_loop;
		_bootanimation_end_len = user_bootanimation->len_end;
		_bootanimation_end = _bootanimation + user_bootanimation->len_loop;
	}

	if ((!sketch_valid) || !(sketch_hdr->flags & SKETCH_FLAG_IMMEDIATE)) {
		// Start the bootanimation while waiting for the MPU to boot

		const struct gpio_dt_spec mpu_booted =
			GPIO_DT_SPEC_GET_BY_IDX(DT_PATH(zephyr_user), control_gpios, 0);
		gpio_pin_configure_dt(&mpu_booted, GPIO_INPUT | GPIO_PULL_DOWN);
		const struct gpio_dt_spec usb_mode =
			GPIO_DT_SPEC_GET_BY_IDX(DT_PATH(zephyr_user), control_gpios, 1);
		gpio_pin_configure_dt(&usb_mode, GPIO_INPUT | GPIO_PULL_UP);

		k_sleep(K_MSEC(400));

		if (gpio_pin_get_dt(&usb_mode) == 0) {
			// USB mode, skip the animation
			matrixBegin();
			matrixSetGrayscaleBits(8);
			while (1) {
				matrixPlay(usbanimation_raw, usbanimation_raw_len);
				k_sleep(K_MSEC(10));
			}
		}

		if (gpio_pin_get_dt(&mpu_booted) == 0) {
			matrixBegin();
			matrixSetGrayscaleBits(8);
			while (gpio_pin_get_dt(&mpu_booted) == 0) {
				matrixPlay(_bootanimation, _bootanimation_len);
			}
			matrixPlay(_bootanimation_end, _bootanimation_end_len);
			uint8_t _framebuffer[104] = {0};
			matrixGrayscaleWrite(_framebuffer);
			k_sleep(K_MSEC(10));
			matrixEnd();
		}

		if (sketch_hdr->flags & SKETCH_FLAG_WAIT_FOR_APP) {
			while (backup.wait_for_app_magic == 0) {
				k_sleep(K_MSEC(100));
			}
		}
	}
#endif

	if (!sketch_valid) {
		recoverable_error_led();
#ifdef CONFIG_USE_DFU_FLASH_UPDATES
		/* The DFU device needs the controller: release the loader's USB
		 * device, if debug brought it up. Returns only on failure. */
#if ZARD_FIRST_SERIAL_IS_SERIALUSB
		(void)loader_usb_disable();
#endif
		wait_for_dfu_update();
#endif
		return -EINVAL;
	}

	size_t sketch_buf_len = sketch_hdr->len;

	if (sketch_hdr->flags & SKETCH_FLAG_LINKED) {

#if ZARD_FIRST_SERIAL_IS_SERIALUSB
		if (debug) {
			// Disable USB before jumping to sketch
			loader_usb_disable();
		}
#endif

		extern struct k_heap llext_heap;
		typedef void (*entry_point_t)(struct k_heap *heap, size_t heap_size);
		/* bit 0 selects Thumb state on ARM */
		entry_point_t entry_point =
			(entry_point_t)(base_addr + SKETCH_HEADER_LEN + (IS_ENABLED(CONFIG_ARM) ? 1 : 0));
		entry_point(&llext_heap, llext_heap.heap.init_bytes);
		// should never reach here
		for (;;) {
			k_sleep(K_FOREVER);
		}
	}

#if defined(CONFIG_LLEXT_STORAGE_WRITABLE)
	uint8_t *sketch_buf = k_aligned_alloc(4096, sketch_buf_len);

	if (!sketch_buf) {
		printk("Unable to allocate %d bytes\n", sketch_buf_len);
		recoverable_error_led();
		return -ENOMEM;
	}

	rc = flash_area_read(fa, sketch_layout.sketch_offset, sketch_buf, sketch_buf_len);
	if (rc) {
		printk("Failed to read sketch area, rc %d\n", rc);
		recoverable_error_led();
		return rc;
	}
#else
	// Assuming the sketch is stored in the same flash device as the loader
	uint8_t *sketch_buf = (uint8_t *)base_addr;
#endif

#ifdef CONFIG_LLEXT
	struct llext_buf_loader buf_loader = LLEXT_BUF_LOADER(sketch_buf, sketch_buf_len);
	struct llext_loader *ldr = &buf_loader.loader;

	LOG_HEXDUMP_DBG(sketch_buf, 4, "4 byte MAGIC");

	struct llext_load_param ldr_parm = LLEXT_LOAD_PARAM_DEFAULT;
	struct llext *ext;
	int res;

	res = llext_load(ldr, "sketch", &ext, &ldr_parm);
	if (res) {
		printk("Failed to load sketch, rc %d\n", res);
		recoverable_error_led();
		return res;
	}

	void (*main_fn)() = llext_find_sym(&ext->exp_tab, "main");
	if (!main_fn) {
		printk("Failed to find main function\n");
		recoverable_error_led();
		return -ENOENT;
	}
#endif

#ifdef CONFIG_USERSPACE
	/*
	 * Due to the number of MPU regions on some parts with MPU (USERSPACE)
	 * enabled we need to always call into the extension from a new dedicated
	 * thread to avoid running out of MPU regions on some parts.
	 *
	 * This is part dependent behavior and certainly on MMU capable parts
	 * this should not be needed! This test however is here to be generic
	 * across as many parts as possible.
	 */
	struct k_mem_domain domain;

	k_mem_domain_init(&domain, 0, NULL);

#ifdef Z_LIBC_PARTITION_EXISTS
	k_mem_domain_add_partition(&domain, &z_libc_partition);
#endif

	res = llext_add_domain(ext, &domain);
	if (res == -ENOSPC) {
		printk("Too many memory partitions for this particular hardware\n");
		recoverable_error_led();
		return -1;
	}

	k_thread_create(&llext_thread, llext_stack, K_THREAD_STACK_SIZEOF(llext_stack), &llext_entry,
					llext_bootstrap, ext, main_fn, 1, K_INHERIT_PERMS, K_FOREVER);

	k_mem_domain_add_thread(&domain, &llext_thread);

	k_thread_start(&llext_thread);
	k_thread_join(&llext_thread, K_FOREVER);
#else

#if ZARD_FIRST_SERIAL_IS_SERIALUSB
	if (debug) {
		// Disable USB before jumping to sketch
		loader_usb_disable();
	}
#endif

#ifdef CONFIG_LLEXT
	llext_bootstrap(ext, main_fn, NULL);
#endif

#endif

	return 0;
}

#if CONFIG_SHELL
SHELL_CMD_REGISTER(sketch, NULL, "Run sketch", loader);
#endif

#ifdef CONFIG_USE_NETWORK_LED_TRACKER
void start_network_led_monitor(void);
#endif

#ifndef CONFIG_ARCH_POSIX
struct sketch_flash_layout sketch_layout;

void retrieve_flash_info(void) {
	memset(&sketch_layout, 0, sizeof(sketch_layout));

#ifdef CONFIG_USE_LOADER_AND_BINARY_SQUASHED
	const struct flash_area *fa;
	struct squashed_layout_info info;
	int rc;

	/* on failure the layout keeps a valid flash area but no sketch offset:
	 * the sketch header will not be found at the start of the image */
	sketch_layout.fa_id = PARTITION_ID(slot0_partition);

	rc = flash_area_open(sketch_layout.fa_id, &fa);
	if (rc) {
		LOG_ERR("Failed to open flash area, rc %d", rc);
		recoverable_error_led();
		return;
	}

	rc = flash_area_read(fa, SQUASHED_LAYOUT_INFO_OFFSET, &info, sizeof(info));
	const size_t slot_size = fa->fa_size;
	flash_area_close(fa);
	if (rc) {
		LOG_ERR("Failed to read the sketch layout, rc %d", rc);
		recoverable_error_led();
		return;
	}

	if (info.sketch_offset < SQUASHED_LAYOUT_INFO_OFFSET + sizeof(info) ||
		info.sketch_offset >= slot_size || info.erase_size == 0 || info.sketch_blocks == 0 ||
		info.sketch_blocks > slot_size / info.erase_size ||
		(info.align_flag != SQUASHED_ALIGN_NONE && info.align_flag != SQUASHED_ALIGN_ERASE_BLOCK)) {
		LOG_ERR("No valid sketch layout in the image");
		recoverable_error_led();
		return;
	}

	sketch_layout.sketch_offset = info.sketch_offset;
	sketch_layout.sketch_addr =
		DT_PARTITION_ADDR(DT_NODELABEL(slot0_partition)) + info.sketch_offset;
	sketch_layout.erase_size = info.erase_size;
	sketch_layout.sketch_blocks = info.sketch_blocks;

	LOG_INF("sketch at 0x%08X (offset 0x%08X), %u blocks of 0x%X", sketch_layout.sketch_addr,
			info.sketch_offset, info.sketch_blocks, info.erase_size);
#else
	sketch_layout.fa_id = PARTITION_ID(user_sketch);
	sketch_layout.sketch_addr = DT_PARTITION_ADDR(DT_NODELABEL(user_sketch));
#endif
}
#endif /* !CONFIG_ARCH_POSIX */

int main(void) {
#ifdef CONFIG_USE_NETWORK_LED_TRACKER
	start_network_led_monitor();
#endif
#ifndef CONFIG_ARCH_POSIX
	retrieve_flash_info();
#endif

#ifdef CONFIG_USE_DFU_FLASH_UPDATES
	if (check_dfu_mode_requested()) {
		wait_for_dfu_update();
	}
#endif

	int rc = loader(NULL);

#ifdef CONFIG_ARCH_POSIX
	/* a sketch that runs never returns here: end the process on failure */
	posix_exit(rc == 0 ? 0 : 1);
#endif

#if ZARD_FIRST_SERIAL_IS_SERIALUSB && defined(CONFIG_RETENTION_BOOT_MODE)
	/* No sketch running: keep USB up so the 1200-bps touch still works. */
	if (rc != 0 && _usbd == NULL) {
		loader_usb_enable();
	}
#else
	(void)rc;
#endif

	return 0;
}
