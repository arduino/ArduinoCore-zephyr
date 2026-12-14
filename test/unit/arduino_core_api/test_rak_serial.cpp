/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#ifdef CONFIG_RAK_RUI_API
#include <CppUTest/TestHarness.h>
#include <rak/pword.h>
#include <string.h>

// Records what the RAK layer passes on, instead of driving a UART
class FakeRAKSerial : public rak::ZephyrRAKSerial {
public:
	using rak::ZephyrRAKSerial::begin;

	void begin(unsigned long baudrate, uint16_t config) override {
		last_baudrate = baudrate;
		last_config = config;
	}

	size_t write(const uint8_t *buffer, size_t size) override {
		if (size > sizeof(out) - 1) {
			size = sizeof(out) - 1;
		}
		memcpy(out, buffer, size);
		out[size] = '\0';
		written = size;
		return size;
	}

	int read() override {
		return -1;
	}

	unsigned long last_baudrate = 0;
	uint16_t last_config = 0;
	char out[300] = {};
	size_t written = 0;

protected:
	const struct device *getUartDevice() const override {
		return nullptr;
	}
};

// Collects every reply of the AT service and feeds it lines like the IRQ handler
class FakeATSerial : public rak::ZephyrRAKSerial {
public:
	using rak::ZephyrRAKSerial::begin;

	// Hands over the pending bytes, like a USB port when begin() enables RX
	void begin(unsigned long baudrate, uint16_t config) override {
		ARG_UNUSED(baudrate);
		ARG_UNUSED(config);
		if (pending != nullptr) {
			type(pending);
		}
	}

	size_t write(const uint8_t *buffer, size_t size) override {
		if (size > sizeof(out) - 1 - len) {
			size = sizeof(out) - 1 - len;
		}
		memcpy(&out[len], buffer, size);
		len += size;
		out[len] = '\0';
		return size;
	}

	// Takes one of the bytes received before begin()
	int read() override {
		if (unread == 0) {
			return -1;
		}
		unread--;
		return 'x';
	}

	bool type(const char *line) {
		return atReceive(reinterpret_cast<const uint8_t *>(line), strlen(line));
	}

	size_t unread = 0;
	const char *pending = nullptr;
	char out[512] = {};
	size_t len = 0;

protected:
	const struct device *getUartDevice() const override {
		return nullptr;
	}
};

// A real port, so that end() is ZephyrSerial's; static because the UART
// driver and the AT service keep pointers to it
class ATUart : public arduino::ZephyrSerial {
public:
	ATUart() : ZephyrSerial(DEVICE_DT_GET(DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), serials, 1))) {
	}

	bool type(const char *line) {
		return atReceive(reinterpret_cast<const uint8_t *>(line), strlen(line));
	}
};

static ATUart at_uart;

TEST_GROUP(RakSerial) {
	FakeRAKSerial serial;
	char saved_pword[RAK_PWORD_MAX_LEN + 1];

	void setup() override {
		rak_pword_get(saved_pword, sizeof(saved_pword));
	}

	void teardown() override {
		serial.begin(115200, rak::RAK_CUSTOM_MODE);
		rak_pword_set(saved_pword);
	}
};

TEST_GROUP(RakSerialAt) {
	FakeATSerial port;
	char saved_pword[RAK_PWORD_MAX_LEN + 1];

	void setup() override {
		rak_pword_get(saved_pword, sizeof(saved_pword));
	}

	// The AT service outlives the test, so it must stop writing to port
	void teardown() override {
		api.system.pword.unlock();
		port.begin(115200, rak::RAK_CUSTOM_MODE);
		rak_pword_set(saved_pword);
	}

	void command(const char *line) {
		port.len = 0;
		port.out[0] = '\0';
		CHECK_TRUE(port.type(line));
		delay(100);
	}
};

TEST(RakSerialAt, custom_mode_bytes_go_to_read) {
	port.begin(115200, rak::RAK_CUSTOM_MODE);
	CHECK_FALSE(port.type("AT\r"));
}

TEST(RakSerialAt, bytes_pending_at_begin_reach_the_service) {
	port.pending = "AT\r";
	port.begin(115200, rak::RAK_AT_MODE);
	delay(100);
	STRCMP_CONTAINS("OK", port.out);
}

// A USB port is started before setup(), so its begin() keeps the unread bytes;
// a full buffer stops RX until read() makes room
TEST(RakSerialAt, begin_discards_unread_bytes) {
	port.unread = 3;
	port.begin(115200, rak::RAK_AT_MODE);
	LONGS_EQUAL(0, port.unread);
}

TEST(RakSerialAt, lock_and_password) {
	port.begin(115200, rak::RAK_AT_MODE);
	CHECK_TRUE(port.password(String("1234")));

	command("AT+LOCK=?\r");
	STRCMP_CONTAINS("AT+LOCK=unlocked", port.out);

	port.lock(true);
	command("AT+APIVER=?\r");
	STRCMP_CONTAINS("AT_ERROR", port.out);

	command("AT+PWORD=0000\r");
	STRCMP_CONTAINS("AT_PARAM_ERROR", port.out);

	command("AT+PWORD=1234\r");
	command("AT+LOCK=?\r");
	STRCMP_CONTAINS("AT+LOCK=unlocked", port.out);

	api.system.pword.lock();
	command("AT+LOCK=?\r");
	STRCMP_CONTAINS("AT+LOCK=locked", port.out);

	api.system.pword.unlock();
	command("AT+LOCK=?\r");
	STRCMP_CONTAINS("AT+LOCK=unlocked", port.out);
}

TEST(RakSerialAt, ardver_returns_the_firmware_version) {
	String reply = "AT+ARDVER=" + api.system.firmwareVersion.get() + "\r\n";

	port.begin(115200, rak::RAK_AT_MODE);
	command("AT+ARDVER=?\r");
	STRCMP_CONTAINS(reply.c_str(), port.out);
}

TEST(RakSerialAt, pword_command_is_stored) {
	char buf[RAK_PWORD_MAX_LEN + 1];

	port.begin(115200, rak::RAK_AT_MODE);
	command("AT+PWORD=8765\r");
	STRCMP_CONTAINS("OK", port.out);

	LONGS_EQUAL(0, rak_pword_get(buf, sizeof(buf)));
	STRCMP_EQUAL("8765", buf);
}

TEST(RakSerialAt, pword_refuses_question_mark) {
	char buf[RAK_PWORD_MAX_LEN + 1];

	port.begin(115200, rak::RAK_AT_MODE);
	CHECK_TRUE(port.password(String("1234")));
	CHECK_FALSE(port.password(String("ab?cd")));

	command("AT+PWORD=ab?cd\r");
	STRCMP_CONTAINS("AT_ERROR", port.out);

	LONGS_EQUAL(0, rak_pword_get(buf, sizeof(buf)));
	STRCMP_EQUAL("1234", buf);

	// The refused password does not unlock, the previous one still does
	port.lock(true);
	command("AT+PWORD=ab?cd\r");
	STRCMP_CONTAINS("AT_ERROR", port.out);
	command("AT+PWORD=?\r");
	STRCMP_CONTAINS("AT_ERROR", port.out);
	command("AT+PWORD=1234\r");
	command("AT+PWORD=?\r");
	STRCMP_CONTAINS("AT+PWORD=1234", port.out);
}

TEST(RakSerialAt, end_releases_the_port) {
	at_uart.begin(115200, rak::RAK_AT_MODE);
	CHECK(at_uart.getMode() == rak::RAK_AT_MODE);
	at_uart.end();
	CHECK_FALSE(at_uart.type("AT\r"));
	CHECK(at_uart.getMode() == rak::RAK_CUSTOM_MODE);

	// A begin() without a mode keeps it released
	at_uart.begin(115200);
	CHECK_FALSE(at_uart.type("AT\r"));
	CHECK(at_uart.getMode() == rak::RAK_CUSTOM_MODE);
}

TEST(RakSerialAt, last_begun_port_takes_the_service) {
	FakeATSerial other;

	other.begin(115200, rak::RAK_AT_MODE);
	port.begin(115200, rak::RAK_AT_MODE);
	CHECK(other.getMode() == rak::RAK_CUSTOM_MODE);
	CHECK(port.getMode() == rak::RAK_AT_MODE);
}

TEST(RakSerial, begin_records_mode) {
	CHECK(serial.getMode() == rak::RAK_DEFAULT_MODE);

	serial.begin(9600, rak::RAK_AT_MODE);
	UNSIGNED_LONGS_EQUAL(9600, serial.last_baudrate);
	LONGS_EQUAL(SERIAL_8N1, serial.last_config);
	CHECK(serial.getMode() == rak::RAK_AT_MODE);

	serial.begin(115200, SERIAL_8E1, rak::RAK_CUSTOM_MODE);
	UNSIGNED_LONGS_EQUAL(115200, serial.last_baudrate);
	LONGS_EQUAL(SERIAL_8E1, serial.last_config);
	CHECK(serial.getMode() == rak::RAK_CUSTOM_MODE);
}

TEST(RakSerial, printf) {
	LONGS_EQUAL(9, serial.printf("%s=%d", "value", -42));
	STRCMP_EQUAL("value=-42", serial.out);
	LONGS_EQUAL(4, serial.printf("%04X", 0xAB));
	STRCMP_EQUAL("00AB", serial.out);
}

TEST(RakSerial, printf_truncates_long_output) {
	LONGS_EQUAL(255, serial.printf("%300s", "end"));
	LONGS_EQUAL(255, serial.written);
	LONGS_EQUAL(255, strlen(serial.out));
}

TEST(RakSerial, password_and_lock) {
	char buf[RAK_PWORD_MAX_LEN + 1];

	CHECK_TRUE(serial.password("1234", 4));
	LONGS_EQUAL(0, rak_pword_get(buf, sizeof(buf)));
	STRCMP_EQUAL("1234", buf);

	CHECK_TRUE(serial.password(String("5678")));
	LONGS_EQUAL(0, rak_pword_get(buf, sizeof(buf)));
	STRCMP_EQUAL("5678", buf);

	CHECK_FALSE(serial.password("123456789", 9));
	CHECK_FALSE(serial.password(String("")));

	serial.lock(true);
	serial.lock(false);
}

TEST(RakSerial, baudrate_without_device) {
	UNSIGNED_LONGS_EQUAL(0, serial.getBaudrate());
}

TEST(RakSerial, serial_object) {
	// cpputest_sketch.h opens Serial at 115200 without a mode. A UART that
	// cannot report its rate, like the one in QEMU's mps2/an386, returns 0.
	uint32_t baudrate = Serial.getBaudrate();

	CHECK(Serial.getMode() == rak::RAK_DEFAULT_MODE);
	CHECK(baudrate == 0 || baudrate == 115200);
}

#endif /* CONFIG_RAK_RUI_API */
