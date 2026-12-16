/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKSystem.cpp
 * @brief Implementation of the RUI-compatible system API.
 */

#include <rak/settings.h>
#include <rak/system.h>
#include <rak/RAKSystem.h>

::arduino::String rak::RAKSystem::firmwareVersion::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_FIRMWARE_VERSION, buf, sizeof(buf));
	return buf;
}

bool rak::RAKSystem::firmwareVersion::set(::arduino::String version) {
	return rak_setting_set(RAK_SETTING_FIRMWARE_VERSION, version.c_str()) == 0;
}

::arduino::String rak::RAKSystem::cliVersion::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_CLI_VERSION, buf, sizeof(buf));
	return buf;
}

bool rak::RAKSystem::cliVersion::set(::arduino::String version) {
	return rak_setting_set(RAK_SETTING_CLI_VERSION, version.c_str()) == 0;
}

const ::arduino::String rak::RAKSystem::apiVersion::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_API_VERSION, buf, sizeof(buf));
	return buf;
}

::arduino::String rak::RAKSystem::modelId::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_MODEL_ID, buf, sizeof(buf));
	return buf;
}

bool rak::RAKSystem::modelId::set(::arduino::String model) {
	return rak_setting_set(RAK_SETTING_MODEL_ID, model.c_str()) == 0;
}

const ::arduino::String rak::RAKSystem::chipId::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_CHIP_ID, buf, sizeof(buf));
	return buf;
}

const ::arduino::String rak::RAKSystem::buildVersion::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_BUILD_VERSION, buf, sizeof(buf));
	return buf;
}

const ::arduino::String rak::RAKSystem::buildTime::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_BUILD_TIME, buf, sizeof(buf));
	return buf;
}

const ::arduino::String rak::RAKSystem::repoInfo::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_REPO_INFO, buf, sizeof(buf));
	return buf;
}

const ::arduino::String rak::RAKSystem::rziVersion::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_RZI_VERSION, buf, sizeof(buf));
	return buf;
}

const ::arduino::String rak::RAKSystem::lorawanVersion::get() {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_LORAWAN_VERSION, buf, sizeof(buf));
	return buf;
}

void rak::RAKSystem::reboot() {
	rak_system_reboot();
}

void rak::RAKSystem::restoreDefault() {
	rak_system_restore_default();
}
