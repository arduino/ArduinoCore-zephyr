/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKPword.h
 * @brief RUI-compatible AT port password API, reached as @c api.system.pword.
 */

#ifndef __RAK_PWORD_API_H__
#define __RAK_PWORD_API_H__

#include <stdint.h>

#include <api/String.h>

/**
 * @addtogroup rak_system
 * @{
 */

namespace rak {

/**
 * @brief Password of the AT command port, reached as @c api.system.pword.
 */
class RAKPword {
public:
	/**
	 * @brief Sets the password that unlocks the AT command port.
	 *
	 * @param passwd New password, 1 to 8 printable ASCII characters except '?'.
	 * @param len    Number of characters in @p passwd.
	 *
	 * @return @c true on success, @c false if the password is invalid or
	 *         cannot be stored.
	 *
	 * @note The password is kept in flash, and is "00000000" until one is
	 *       set.
	 */
	bool set(const char *passwd, uint32_t len);

	/**
	 * @brief Sets the password that unlocks the AT command port.
	 *
	 * @param passwd New password, 1 to 8 printable ASCII characters except '?'.
	 *
	 * @return @c true on success, @c false if the password is invalid or
	 *         cannot be stored.
	 */
	bool set(::arduino::String passwd);

	/**
	 * @brief Locks the AT command port.
	 *
	 * A locked port accepts only AT+PWORD and AT+LOCK; AT+PWORD=<password>
	 * unlocks it.
	 */
	void lock();

	/**
	 * @brief Unlocks the AT command port.
	 */
	void unlock();
};

} // namespace rak

/** @} */

#endif /* __RAK_PWORD_API_H__ */
