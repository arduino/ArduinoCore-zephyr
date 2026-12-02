/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKSystem.cpp
 * @brief Implementation of the RUI-compatible system API.
 */

#include <zephyr/toolchain.h>
#include <zephyr/version.h>

#include <rak/RAKSettings.h>
#include <rak/RAKSystem.h>
#include <rak/RAKSystemInfo.h>
#include <rzi/version.h>

::arduino::String rak::RAKSystem::firmwareVersion::get() {
	return firmware_version.get();
}

bool rak::RAKSystem::firmwareVersion::set(::arduino::String version) {
	return firmware_version.set(version);
}

::arduino::String rak::RAKSystem::cliVersion::get() {
	return cli_version.get();
}

bool rak::RAKSystem::cliVersion::set(::arduino::String version) {
	return cli_version.set(version);
}

const ::arduino::String rak::RAKSystem::apiVersion::get() {
	return KERNEL_VERSION_STRING;
}

::arduino::String rak::RAKSystem::modelId::get() {
	return model_id.get();
}

bool rak::RAKSystem::modelId::set(::arduino::String model) {
	return model_id.set(model);
}

const ::arduino::String rak::RAKSystem::chipId::get() {
	return CONFIG_SOC;
}

const ::arduino::String rak::RAKSystem::buildVersion::get() {
	return rak_system_build_version();
}

const ::arduino::String rak::RAKSystem::buildTime::get() {
	return rak_system_build_time();
}

const ::arduino::String rak::RAKSystem::repoInfo::get() {
	return STRINGIFY(BUILD_VERSION);
}

const ::arduino::String rak::RAKSystem::rziVersion::get() {
	return rzi_version_get_string();
}

const ::arduino::String rak::RAKSystem::lorawanVersion::get() {
	return rak_system_lorawan_version();
}
