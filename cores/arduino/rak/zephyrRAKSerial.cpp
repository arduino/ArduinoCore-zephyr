/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file zephyrRAKSerial.cpp
 * @brief Implementation of the RAK serial extensions.
 */

#include <stdarg.h>
#include <stdio.h>

#include <zephyr/drivers/uart.h>

#include <api/HardwareSerial.h>
#include <rak/at.h>
#include <rak/RAKUnifiedApi.h>
#include <rak/zephyrRAKSerial.h>

namespace {

/* printf() formats into a buffer of this size on the stack; longer output is
 * truncated.
 */
constexpr size_t PRINTF_STACK_BUF_SIZE = 256;

rak::ZephyrRAKSerial *at_port;

int at_write(const uint8_t *data, size_t size, void *user_data) {
	ARG_UNUSED(user_data);

	rak::ZephyrRAKSerial *port = at_port;

	if (port != nullptr) {
		port->write(data, size);
	}

	return 0;
}

} // anonymous namespace

void rak::ZephyrRAKSerial::begin(unsigned long baudrate, uint16_t config, RAK_SERIAL_MODE mode) {
	serial_mode_ = mode;

	/* Before begin(), so that the first received byte already goes the right way */
	if (mode == RAK_AT_MODE) {
		if (rak_at_start(at_write, nullptr) == 0) {
			at_port = this;
		}
	} else {
		atRelease();
	}

	begin(baudrate, config);

	/* A USB port is already started, so begin() keeps its unread bytes. Drop
	 * them: a full buffer stops RX until read() makes room.
	 */
	if (at_port == this) {
		for (int i = 0; i < CONFIG_ARDUINO_API_SERIAL_BUFFER_SIZE; i++) {
			if (read() == -1) {
				break;
			}
		}
	}
}

void rak::ZephyrRAKSerial::begin(unsigned long baudrate, RAK_SERIAL_MODE mode) {
	begin(baudrate, SERIAL_8N1, mode);
}

rak::RAK_SERIAL_MODE rak::ZephyrRAKSerial::getMode() const {
	if (serial_mode_ == RAK_AT_MODE && at_port != this) {
		return RAK_CUSTOM_MODE;
	}

	return serial_mode_;
}

size_t rak::ZephyrRAKSerial::printf(const char *fmt, ...) {
	char buf[PRINTF_STACK_BUF_SIZE];
	va_list ap;

	va_start(ap, fmt);
	int len = vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);

	if (len < 0) {
		return 0;
	}

	size_t written = static_cast<size_t>(len);

	if (written > sizeof(buf) - 1) {
		written = sizeof(buf) - 1;
	}

	return write(reinterpret_cast<const uint8_t *>(buf), written);
}

void rak::ZephyrRAKSerial::lock(bool locked) {
	if (locked) {
		api.system.pword.lock();
	} else {
		api.system.pword.unlock();
	}
}

bool rak::ZephyrRAKSerial::password(const char *new_passwd, size_t len) {
	return api.system.pword.set(new_passwd, len);
}

bool rak::ZephyrRAKSerial::password(const ::arduino::String &new_passwd) {
	return password(new_passwd.c_str(), new_passwd.length());
}

uint32_t rak::ZephyrRAKSerial::getBaudrate() {
	const struct device *uart = getUartDevice();
	struct uart_config config;
	uint32_t baudrate;

	if (uart == nullptr) {
		return 0;
	}

	if (uart_config_get(uart, &config) == 0) {
		return config.baudrate;
	}

	if (uart_line_ctrl_get(uart, UART_LINE_CTRL_BAUD_RATE, &baudrate) == 0) {
		return baudrate;
	}

	return 0;
}

bool rak::ZephyrRAKSerial::atReceive(const uint8_t *data, size_t size) {
	if (at_port != this) {
		return false;
	}

	rak_at_receive(data, size);

	return true;
}

void rak::ZephyrRAKSerial::atRelease() {
	if (at_port == this) {
		at_port = nullptr;
	}
}
