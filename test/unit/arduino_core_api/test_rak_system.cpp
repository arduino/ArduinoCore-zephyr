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
#include <rak/settings.h>
#include <rzi/version.h>
#include <zephyr/toolchain.h>
#include <zephyr/version.h>

TEST_GROUP(RakSystem){};

TEST(RakSystem, fixed_values) {
	STRCMP_EQUAL(KERNEL_VERSION_STRING, api.system.apiVersion.get().c_str());
	STRCMP_EQUAL(CONFIG_SOC, api.system.chipId.get().c_str());
}

TEST(RakSystem, version_strings) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	LONGS_EQUAL(0, rak_setting_get(RAK_SETTING_BUILD_VERSION, buf, sizeof(buf)));
	STRCMP_EQUAL(buf, api.system.buildVersion.get().c_str());
	STRCMP_EQUAL(STRINGIFY(BUILD_VERSION), api.system.repoInfo.get().c_str());
	STRCMP_EQUAL(RZI_VERSION_STRING, api.system.rziVersion.get().c_str());
	LONGS_EQUAL(sizeof("20261202-083215") - 1, api.system.buildTime.get().length());
	CHECK_TRUE(api.system.lorawanVersion.get().startsWith("LoRaWAN "));
}

TEST(RakSystem, set_rejects_invalid_strings) {
	String before = api.system.firmwareVersion.get();

	CHECK_FALSE(api.system.firmwareVersion.set(""));
	CHECK_FALSE(api.system.firmwareVersion.set("123456789012345678901234567890123"));
	CHECK_FALSE(api.system.firmwareVersion.set("tab\there"));
	CHECK_FALSE(api.system.firmwareVersion.set("del\x7f"));
	STRCMP_EQUAL(before.c_str(), api.system.firmwareVersion.get().c_str());
}

// The mps2 flash simulator starts empty, so every run starts from the defaults
TEST(RakSystem, defaults_then_set) {
	STRCMP_EQUAL("ARDUINO_ZEPHYR_" KERNEL_VERSION_STRING "_" CONFIG_BOARD,
				 api.system.firmwareVersion.get().c_str());
	STRCMP_EQUAL(RZI_VERSION_STRING, api.system.cliVersion.get().c_str());
	STRCMP_EQUAL(CONFIG_BOARD, api.system.modelId.get().c_str());

	CHECK_TRUE(api.system.firmwareVer.set("1.2.3"));
	STRCMP_EQUAL("1.2.3", api.system.firmwareVersion.get().c_str());

	CHECK_TRUE(api.system.cliVer.set("12345678901234567890123456789012"));
	STRCMP_EQUAL("12345678901234567890123456789012", api.system.cliVersion.get().c_str());

	CHECK_TRUE(api.system.cliVer.set("12"));
	STRCMP_EQUAL("12", api.system.cliVersion.get().c_str());

	CHECK_TRUE(api.system.hwModel.set("my model"));
	STRCMP_EQUAL("my model", api.system.modelId.get().c_str());
}

TEST(RakSystem, restore_default) {
	char pword[RAK_PWORD_MAX_LEN + 1];

	CHECK_TRUE(api.system.firmwareVersion.set("1.2.3"));
	CHECK_TRUE(api.system.cliVersion.set("4.5.6"));
	CHECK_TRUE(api.system.modelId.set("my model"));
	CHECK_TRUE(api.system.pword.set("12345678"));

	api.system.restoreDefault();

	STRCMP_EQUAL("ARDUINO_ZEPHYR_" KERNEL_VERSION_STRING "_" CONFIG_BOARD,
				 api.system.firmwareVersion.get().c_str());
	STRCMP_EQUAL(RZI_VERSION_STRING, api.system.cliVersion.get().c_str());
	STRCMP_EQUAL(CONFIG_BOARD, api.system.modelId.get().c_str());
	LONGS_EQUAL(0, rak_pword_get(pword, sizeof(pword)));
	STRCMP_EQUAL("00000000", pword);
}

// The QEMU board has no battery
TEST(RakSystem, battery_without_a_divider) {
	DOUBLES_EQUAL(0.0, api.system.bat.get(), 0.0);
}

TEST_GROUP(RakSettings){};

TEST(RakSettings, read_only_values_reject_set) {
	LONGS_EQUAL(-EINVAL, rak_setting_set(RAK_SETTING_API_VERSION, "1.2.3"));
}

TEST(RakSettings, small_buffer_truncates) {
	char buf[3];

	LONGS_EQUAL(-ENOSPC, rak_setting_get(RAK_SETTING_API_VERSION, buf, sizeof(buf)));
	LONGS_EQUAL(2, strlen(buf));
	STRNCMP_EQUAL(KERNEL_VERSION_STRING, buf, 2);
}

#endif /* CONFIG_RAK_RUI_API */
