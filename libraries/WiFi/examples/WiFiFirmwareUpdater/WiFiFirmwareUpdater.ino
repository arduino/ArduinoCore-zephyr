/*
 * WiFiFirmwareUpdater - update the firmware of the Arduino Mezza (Cifra) ST67W611M Wi-Fi/BLE
 * module from the board itself, with no host tool.
 *
 * Send the line "WIFI" on the USB serial port (115200 baud) to:
 *   1. read the module firmware version from its boot log (2 Mbaud debug UART),
 *   2. flash boot2, the partition table, the mission firmware and the LittleFS image through the
 *      module's UART bootloader, each verified with an on-chip SHA-256,
 *   3. reset the module and read its firmware version again.
 * Results are printed as "tag:value" lines ended by "EndOfTest" (ATU format):
 *   WIFI FW before:2.0.106
 *   WIFI FW after:2.0.123
 *   WIFI:OK
 * "VERSION" only reports the current version. Module efuses are not programmed.
 *
 * The images and the protocol implementation are generated from
 * https://github.com/bcmi-labs/st67w61-ncp-flasher-cifra: building that project produces this
 * sketch (build/sketch/WiFiFirmwareUpdater) with ncp_isp.c/.h and ncp_images.h, the latter
 * created by:
 *   scripts/gen_images.py --root <x-cube-st67w61>/Projects/ST67W6X_Scripts --out <tmp> \
 *       --mission-ota <mission>.xz.ota --c-header ncp_images.h
 *
 * Do not use WiFi or BLE in this sketch: it takes over the module's UART and BOOT/CHIP_EN pins.
 */
#include <Arduino.h>

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>

/* Boards without the coprocessor properties (see WiFiProgrammer) build this sketch as a no-op. */
#if DT_NODE_HAS_PROP(DT_PATH(zephyr_user), coprocessor_serial) && \
	DT_NODE_HAS_PROP(DT_PATH(zephyr_user), coprocessor_boot_gpios) && \
	DT_NODE_HAS_PROP(DT_PATH(zephyr_user), coprocessor_reset_gpios)

#include "ncp_images.h"
#include "ncp_isp.h"

#define NCP_ISP_BAUD         500000
#define NCP_CONSOLE_BAUD     2000000
#define NCP_BOOT_LOG_TIMEOUT 3000
#define VERSION_LEN          32

static const struct device *const ncp_uart =
	DEVICE_DT_GET(DT_PHANDLE(DT_PATH(zephyr_user), coprocessor_serial));
static const struct gpio_dt_spec boot_gpio =
	GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), coprocessor_boot_gpios);
static const struct gpio_dt_spec chip_en_gpio =
	GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), coprocessor_reset_gpios);

RING_BUF_DECLARE(ncp_rx, 2048);

/* Flash layout of mission_t02_flash_prog_cfg.ini, as used by QConn_Flash_Cmd. */
static const struct ncp_isp_image images[] = {
	{"boot2", 0x000000, ncp_boot2_xz, NCP_BOOT2_XZ_LEN, false, NCP_BOOT2_RAW_LEN,
	 ncp_boot2_sha256},
	{"partition", 0x00e000, ncp_partition_raw, NCP_PARTITION_RAW_LEN, true,
	 NCP_PARTITION_RAW_LEN, ncp_partition_sha256},
	{"mission", 0x010000, ncp_mission_xz, NCP_MISSION_XZ_LEN, false, NCP_MISSION_RAW_LEN,
	 ncp_mission_sha256},
	{"littlefs", 0x378000, ncp_littlefs_xz, NCP_LITTLEFS_XZ_LEN, false, NCP_LITTLEFS_RAW_LEN,
	 ncp_littlefs_sha256},
};

static void ncp_uart_isr(const struct device *dev, void *user_data) {
	uint8_t buf[32];

	ARG_UNUSED(user_data);
	uart_irq_update(dev);
	while (uart_irq_rx_ready(dev)) {
		int n = uart_fifo_read(dev, buf, sizeof(buf));

		if (n <= 0) {
			break;
		}
		ring_buf_put(&ncp_rx, buf, n);
	}
}

static int ncp_set_baud(void *ctx, uint32_t baud) {
	struct uart_config cfg = {
		.baudrate = baud,
		.parity = UART_CFG_PARITY_NONE,
		.stop_bits = UART_CFG_STOP_BITS_1,
		.data_bits = UART_CFG_DATA_BITS_8,
		.flow_ctrl = UART_CFG_FLOW_CTRL_NONE,
	};
	int err;

	ARG_UNUSED(ctx);
	uart_irq_rx_disable(ncp_uart);
	err = uart_configure(ncp_uart, &cfg);
	uart_irq_callback_user_data_set(ncp_uart, ncp_uart_isr, NULL);
	uart_irq_rx_enable(ncp_uart);
	return err;
}

static int ncp_write(void *ctx, const uint8_t *buf, size_t len) {
	ARG_UNUSED(ctx);
	for (size_t i = 0; i < len; i++) {
		uart_poll_out(ncp_uart, buf[i]);
	}
	return 0;
}

static int ncp_read(void *ctx, uint8_t *buf, size_t len, uint32_t timeout_ms) {
	uint32_t start = millis();
	size_t got = 0;

	ARG_UNUSED(ctx);
	while (got < len) {
		got += ring_buf_get(&ncp_rx, buf + got, len - got);
		if (got < len) {
			if (millis() - start > timeout_ms) {
				return -ETIMEDOUT;
			}
			k_sleep(K_USEC(200));
		}
	}
	return 0;
}

static void ncp_delay(void *ctx, uint32_t ms) {
	ARG_UNUSED(ctx);
	delay(ms);
}

static const struct ncp_isp_io isp_io = {
	.ctx = NULL,
	.write = ncp_write,
	.read = ncp_read,
	.set_baud = ncp_set_baud,
	.delay_ms = ncp_delay,
};

/* Pulse CHIP_EN with BOOT at the given level: high starts the UART bootloader. */
static void ncp_reset(int boot) {
	gpio_pin_configure_dt(&boot_gpio, boot ? GPIO_OUTPUT_ACTIVE : GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&chip_en_gpio, GPIO_OUTPUT_INACTIVE);
	delay(50);
	ring_buf_reset(&ncp_rx);
	gpio_pin_set_dt(&chip_en_gpio, 1);
}

/*
 * Boot the module normally and take the mission firmware version from its boot log line
 * "Version: component_version_sdk_x.y.z". Leaves "" when no firmware reports it.
 */
static void ncp_read_version(char *version) {
	static const char key[] = "component_version_sdk_";
	char line[96];
	size_t len = 0;
	uint32_t start;

	version[0] = '\0';
	ncp_set_baud(NULL, NCP_CONSOLE_BAUD);
	ncp_reset(0);
	start = millis();
	while (millis() - start < NCP_BOOT_LOG_TIMEOUT) {
		uint8_t c;

		if (ring_buf_get(&ncp_rx, &c, 1) == 0) {
			k_sleep(K_MSEC(1));
			continue;
		}
		if (c != '\r' && c != '\n') {
			if (len < sizeof(line) - 1) {
				line[len++] = c;
			}
			continue;
		}
		line[len] = '\0';
		len = 0;

		const char *p = strstr(line, key);

		if (p != NULL) {
			strncpy(version, p + sizeof(key) - 1, VERSION_LEN - 1);
			version[VERSION_LEN - 1] = '\0';
			return;
		}
	}
}

static void report(const char *tag, const char *value) {
	Serial.print(tag);
	Serial.print(':');
	Serial.println(value);
}

static void update_firmware() {
	struct ncp_isp_session session = {
		.images = images,
		.image_count = ARRAY_SIZE(images),
		.flash_para = ncp_flash_para,
		.flash_para_len = NCP_FLASH_PARA_LEN,
	};
	char before[VERSION_LEN];
	char after[VERSION_LEN] = "";
	const char *step = "init";
	int err;

	ncp_read_version(before);

	ncp_set_baud(NULL, NCP_ISP_BAUD);
	ncp_reset(1);
	delay(100);
	err = ncp_isp_run(&isp_io, &session, &step);

	if (err == 0) {
		ncp_read_version(after);
		if (strcmp(after, NCP_MISSION_VERSION) != 0) {
			step = "version";
			err = -EIO;
		}
	} else {
		/* Leave the module booting whatever it has, BOOT low. */
		ncp_reset(0);
	}

	report("WIFI FW before", before[0] ? before : "unknown");
	report("WIFI FW after", after[0] ? after : "unknown");
	if (err) {
		Serial.print("WIFI error:");
		Serial.print(step);
		Serial.print(' ');
		Serial.println(err);
	}
	report("WIFI", err ? "KO" : "OK");
	Serial.println("EndOfTest");
	Serial.println();
}

void setup() {
	Serial.begin(115200);
}

void loop() {
	if (!Serial.available()) {
		delay(10);
		return;
	}

	String command = Serial.readStringUntil('\n');

	command.trim();
	if (command == "WIFI") {
		update_firmware();
	} else if (command == "VERSION") {
		char version[VERSION_LEN];

		ncp_read_version(version);
		report("WIFI FW", version[0] ? version : "unknown");
		report("WIFI FW embedded", NCP_MISSION_VERSION);
		Serial.println("EndOfTest");
		Serial.println();
	}
}

#else

void setup() {
}

void loop() {
}

#endif
