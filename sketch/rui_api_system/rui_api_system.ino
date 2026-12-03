/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Shows the RUI system API (api.system): prints the version strings and the
 * device information. Needs the loader built with the rui-api snippet
 * (-S rui-api).
 */

#include <Arduino.h>

#if !defined(CONFIG_RAK_RUI_API)

void setup() {
	Serial.begin(115200);
	delay(2000);
	Serial.println("Build the loader with rui-api: extra/build.sh <board> -S rui-api");
}

void loop() {
}

#else

void setup() {
	Serial.begin(115200);
	delay(2000);

	Serial.println("RAKwireless RUI API System Example");
	Serial.println("------------------------------------------------------");

	Serial.printf("Firmware version: %s\n", api.system.firmwareVersion.get().c_str());
	Serial.printf("CLI version:      %s\n", api.system.cliVersion.get().c_str());
	Serial.printf("API version:      %s\n", api.system.apiVersion.get().c_str());
	Serial.printf("Model ID:         %s\n", api.system.modelId.get().c_str());
	Serial.printf("Chip ID:          %s\n", api.system.chipId.get().c_str());
	Serial.printf("Build version:    %s\n", api.system.buildVersion.get().c_str());
	Serial.printf("Build time:       %s\n", api.system.buildTime.get().c_str());
	Serial.printf("Repo info:        %s\n", api.system.repoInfo.get().c_str());
	Serial.printf("RZI version:      %s\n", api.system.rziVersion.get().c_str());
	Serial.printf("LoRaWAN version:  %s\n", api.system.lorawanVersion.get().c_str());
	Serial.println();

	/* firmwareVer, cliVer and hwModel are aliases of the members above */
	Serial.printf("firmwareVer: %s\n", api.system.firmwareVer.get().c_str());
	Serial.printf("cliVer:      %s\n", api.system.cliVer.get().c_str());
	Serial.printf("hwModel:     %s\n", api.system.hwModel.get().c_str());
}

void loop() {
}

#endif
