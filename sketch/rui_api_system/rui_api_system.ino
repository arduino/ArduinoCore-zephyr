/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Shows the RUI system API (api.system): prints the version strings and the
 * device information, then opens the AT command port with a password
 * (api.system.pword). Serial starts in AT mode; the sketch locks the port and
 * sets the password, and AT+PWORD=<password> unlocks it. After 60 seconds the
 * sketch unlocks the port itself. Needs the loader built with the rui-api
 * snippet (-S rui-api).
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

#define AT_PASSWORD     "12345678"
#define UNLOCK_AFTER_MS 60000

/* 0 keeps the password that an earlier run stored in flash */
#define SET_PASSWORD    1

static bool unlocked;

static void print_system_info() {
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
	Serial.println();
}

static void set_password() {
	Serial.printf("AT mode:                    %s\n",
				  Serial.getMode() == RAK_AT_MODE ? "yes" : "no");
	Serial.printf("Too long password rejected: %s\n", Serial.password("123456789") ? "no" : "yes");
#if SET_PASSWORD
	Serial.printf("Password set:               %s\n",
				  api.system.pword.set(AT_PASSWORD) ? "yes" : "no");
#endif

	Serial.println("Port locked: send AT+PWORD=" AT_PASSWORD " to unlock it");
}

void setup() {
	/* Before begin(), so that the port is never open without the password */
	Serial.lock(true);
	Serial.begin(115200, RAK_AT_MODE);
	delay(2000);

	Serial.println("RAKwireless RUI API System Example");
	Serial.println("------------------------------------------------------");

	print_system_info();
	set_password();
}

void loop() {
	/* In AT mode the received bytes go to the AT service, never to read() */
	if (Serial.available() > 0) {
		Serial.printf("Unexpected: read() got %d bytes\n", Serial.available());
		while (Serial.read() >= 0) {
		}
	}

	if (!unlocked && millis() >= UNLOCK_AFTER_MS) {
		api.system.pword.unlock();
		unlocked = true;
		Serial.println("Port unlocked by the sketch");
	}

	delay(100);
}

#endif
