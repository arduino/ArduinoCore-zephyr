/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file zephyrRAKSerial.h
 * @brief RAK extensions to the Arduino serial classes.
 *
 * arduino::ZephyrSerial derives from rak::ZephyrRAKSerial, so the RUI
 * overloads reach every Serial object.
 */

#ifndef __ZEPHYR_RAK_SERIAL_H__
#define __ZEPHYR_RAK_SERIAL_H__

#include <stddef.h>
#include <stdint.h>

#include <zephyr/toolchain.h>

#include <api/String.h>

/* Zephyr device handle. Only ever used as a pointer here, so a declaration
 * keeps <zephyr/device.h> out of every sketch.
 */
struct device;

/**
 * @defgroup rak_serial RAK Serial
 * @brief RUI-compatible serial API.
 * @{
 */

namespace rak {

/**
 * @brief Selects which firmware service owns a serial port.
 *
 * @note This core has no protocol or pass-through service, so every mode
 *       except RAK_AT_MODE behaves as RAK_CUSTOM_MODE.
 */
enum class RAK_SERIAL_MODE : uint8_t {
	RAK_AT_MODE,      /**< RZI's AT command service owns the port. */
	RAK_API_MODE,     /**< API mode. Not implemented; ignored. */
	RAK_PASS_MODE,    /**< LoRa pass-through mode. Not implemented; ignored. */
	RAK_CUSTOM_MODE,  /**< Sketch owns the port. */
	RAK_DEFAULT_MODE, /**< Platform default. */
};

/**
 * @name RUI spellings
 * @{
 */
constexpr RAK_SERIAL_MODE RAK_AT_MODE = RAK_SERIAL_MODE::RAK_AT_MODE;
constexpr RAK_SERIAL_MODE RAK_API_MODE = RAK_SERIAL_MODE::RAK_API_MODE;
constexpr RAK_SERIAL_MODE RAK_PASS_MODE = RAK_SERIAL_MODE::RAK_PASS_MODE;
constexpr RAK_SERIAL_MODE RAK_CUSTOM_MODE = RAK_SERIAL_MODE::RAK_CUSTOM_MODE;
constexpr RAK_SERIAL_MODE RAK_DEFAULT_MODE = RAK_SERIAL_MODE::RAK_DEFAULT_MODE;

/** @} */

/**
 * @brief RAK additions inherited by arduino::ZephyrSerial.
 */
class ZephyrRAKSerial {
public:
	/**
	 * @brief Configures the port. Implemented by the deriving class.
	 *
	 * @param baudrate Bits per second.
	 * @param config   Frame format, for example @c SERIAL_8N1.
	 */
	virtual void begin(unsigned long baudrate, uint16_t config) = 0;

	/**
	 * @brief Writes a byte sequence. Implemented by the deriving class.
	 *
	 * @param buffer Bytes to send.
	 * @param size   Number of bytes.
	 *
	 * @return Number of bytes written.
	 */
	virtual size_t write(const uint8_t *buffer, size_t size) = 0;

	/**
	 * @brief Reads one received byte. Implemented by the deriving class.
	 *
	 * @return The byte, or -1 if there is none.
	 */
	virtual int read() = 0;

	/**
	 * @brief Configures the port and records the RUI mode.
	 *
	 * With RAK_AT_MODE the bytes received on the port go to RZI's AT
	 * command service instead of read(), and its replies are written to
	 * the port. Bytes received before and not read yet are dropped.
	 *
	 * @param baudrate Bits per second.
	 * @param config   Frame format, for example @c SERIAL_8N1.
	 * @param mode     Recorded for getMode().
	 *
	 * @note Only one port can be in AT mode: the last port begun with
	 *       RAK_AT_MODE gets it.
	 *
	 * @note A begin() without a mode does not take the port back from the AT
	 *       service. Call end() first, or pass another mode.
	 */
	void begin(unsigned long baudrate, uint16_t config, RAK_SERIAL_MODE mode);

	/**
	 * @brief Configures the port as 8N1 and records the RUI mode.
	 *
	 * @param baudrate Bits per second.
	 * @param mode     Recorded for getMode(); see the begin() above.
	 */
	void begin(unsigned long baudrate, RAK_SERIAL_MODE mode);

	/**
	 * @brief Returns the mode last passed to begin().
	 *
	 * @return RAK_DEFAULT_MODE if begin() was never called with a mode.
	 *         RAK_CUSTOM_MODE instead of RAK_AT_MODE if the AT service is not
	 *         on this port: it could not start, end() was called, or another
	 *         port took it.
	 */
	RAK_SERIAL_MODE getMode() const;

	/**
	 * @brief Formats text and writes it to the port, like @c printf().
	 *
	 * @param fmt printf-style format string, followed by its arguments.
	 *
	 * @return Number of bytes written.
	 */
	size_t printf(const char *fmt, ...) __printf_like(2, 3);

	/**
	 * @brief Locks or unlocks the AT command port, like
	 *        api.system.pword.lock() and unlock().
	 *
	 * A locked port accepts only AT+PWORD and AT+LOCK; AT+PWORD=<password>
	 * unlocks it.
	 *
	 * @param locked @c true to lock, @c false to unlock.
	 */
	void lock(bool locked);

	/**
	 * @brief Sets the password that unlocks the AT command port, like
	 *        api.system.pword.set().
	 *
	 * @param new_passwd New password, 1 to 8 printable ASCII characters except '?'.
	 * @param len        Number of characters in @p new_passwd.
	 *
	 * @return @c true on success, @c false if the password is invalid or
	 *         cannot be stored.
	 */
	bool password(const char *new_passwd, size_t len);

	/**
	 * @brief Sets the password that unlocks the AT command port, like
	 *        api.system.pword.set().
	 *
	 * @param new_passwd New password, 1 to 8 printable ASCII characters except '?'.
	 *
	 * @return @c true on success, @c false if the password is invalid or
	 *         cannot be stored.
	 */
	bool password(const ::arduino::String &new_passwd);

	/**
	 * @brief Returns the baudrate the port is running at.
	 *
	 * @return Bits per second, or 0 if the port cannot report it.
	 *
	 * @note A USB CDC ACM port reports the rate the host opened it with, so
	 *       the answer comes from the terminal rather than from begin().
	 */
	uint32_t getBaudrate();

protected:
	virtual const struct device *getUartDevice() const = 0;

	/**
	 * @brief Passes received bytes to the AT service if this is the AT port.
	 *
	 * @param data Received bytes.
	 * @param size Number of bytes.
	 *
	 * @return @c true if the bytes went to the AT service, @c false if they
	 *         are for read().
	 */
	bool atReceive(const uint8_t *data, size_t size);

	/**
	 * @brief Takes the AT service off this port if this is the AT port.
	 */
	void atRelease();

	RAK_SERIAL_MODE serial_mode_ = RAK_DEFAULT_MODE; /**< Mode last passed to begin(). */
};

} // namespace rak

/** @} */

#endif /* __ZEPHYR_RAK_SERIAL_H__ */
