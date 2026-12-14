/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#ifdef CONFIG_RAK_RUI_API
#include <errno.h>

#include <CppUTest/TestHarness.h>
#include <rak/pword.h>

TEST_GROUP(RakPword) {
	char saved_pword[RAK_PWORD_MAX_LEN + 1];

	void setup() override {
		rak_pword_get(saved_pword, sizeof(saved_pword));
	}

	void teardown() override {
		rak_pword_set(saved_pword);
	}
};

TEST(RakPword, set) {
	char buf[RAK_PWORD_MAX_LEN + 1];

	CHECK_TRUE(api.system.pword.set("12345678"));
	LONGS_EQUAL(0, rak_pword_get(buf, sizeof(buf)));
	STRCMP_EQUAL("12345678", buf);

	CHECK_TRUE(api.system.pword.set("abcdefgh", 4));
	LONGS_EQUAL(0, rak_pword_get(buf, sizeof(buf)));
	STRCMP_EQUAL("abcd", buf);

	api.system.pword.lock();
	api.system.pword.unlock();
}

TEST(RakPword, rejects_invalid) {
	const char embedded_nul[] = {'1', '2', '\0', '3', '4'};
	char before[RAK_PWORD_MAX_LEN + 1];
	char after[RAK_PWORD_MAX_LEN + 1];

	rak_pword_get(before, sizeof(before));

	CHECK_FALSE(api.system.pword.set(""));
	CHECK_FALSE(api.system.pword.set("123456789"));
	CHECK_FALSE(api.system.pword.set("tab\there"));
	CHECK_FALSE(api.system.pword.set("ab?cd"));
	CHECK_FALSE(api.system.pword.set(embedded_nul, sizeof(embedded_nul)));
	CHECK_FALSE(api.system.pword.set(nullptr, 4));

	rak_pword_get(after, sizeof(after));
	STRCMP_EQUAL(before, after);
}

TEST(RakPword, get_rejects_small_buffer) {
	char buf[RAK_PWORD_MAX_LEN];

	LONGS_EQUAL(-EINVAL, rak_pword_get(buf, sizeof(buf)));
}

#endif /* CONFIG_RAK_RUI_API */
