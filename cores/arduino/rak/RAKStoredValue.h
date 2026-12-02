/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKStoredValue.h
 * @brief Values kept in flash through RZI storage.
 */

#ifndef __RAK_STORED_VALUE_H__
#define __RAK_STORED_VALUE_H__

#include <stddef.h>

#include <api/String.h>

namespace rak {

/**
 * @brief A string kept in flash through RZI storage.
 *
 * The string is stored as a max_len + 1 byte buffer padded with NULs, the
 * format RZI's AT commands use.
 */
class StoredString {
public:
	/** Largest max_len a StoredString supports. */
	static constexpr size_t MAX_LEN = 64;

	/**
	 * @param ns       RZI storage namespace, for example "arduino".
	 * @param key      Key within @p ns, for example "firmwarever".
	 * @param max_len  Longest accepted string, 1 to MAX_LEN.
	 * @param fallback Returned by get() until a value is set.
	 */
	constexpr StoredString(const char *ns, const char *key, size_t max_len, const char *fallback)
		: ns_(ns), key_(key), max_len_(max_len), fallback_(fallback) {
	}

	/**
	 * @brief Returns the stored string, or the fallback if none was set.
	 */
	::arduino::String get() const;

	/**
	 * @brief Stores a new string.
	 *
	 * @param value Printable ASCII characters.
	 *
	 * @return @c true on success, @c false if @p value is invalid or cannot
	 *         be stored.
	 */
	bool set(const ::arduino::String &value) const;

private:
	const char *ns_;
	const char *key_;
	size_t max_len_;
	const char *fallback_;
};

} // namespace rak

#endif /* __RAK_STORED_VALUE_H__ */
