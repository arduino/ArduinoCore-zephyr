/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Shows the RUI AT command port and its password (api.system.pword). Serial
 * starts in AT mode; the sketch locks the port and sets the password, and
 * AT+PWORD=<password> unlocks it. After 60 seconds the sketch unlocks the
 * port itself. Needs the loader built with the rui-api snippet (-S rui-api).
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
#define SET_PASSWORD 1

static bool unlocked;

void setup() {
	/* Before begin(), so that the port is never open without the password */
	Serial.lock(true);
	Serial.begin(115200, RAK_AT_MODE);
	delay(2000);

	Serial.println("RAKwireless RUI API Serial Example");
	Serial.println("------------------------------------------------------");

	Serial.printf("AT mode:                    %s\n",
				  Serial.getMode() == RAK_AT_MODE ? "yes" : "no");
	Serial.printf("Too long password rejected: %s\n",
				  Serial.password("123456789") ? "no" : "yes");
#if SET_PASSWORD
	Serial.printf("Password set:               %s\n",
				  api.system.pword.set(AT_PASSWORD) ? "yes" : "no");
#endif

	Serial.println("Port locked: send AT+PWORD=" AT_PASSWORD " to unlock it");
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
