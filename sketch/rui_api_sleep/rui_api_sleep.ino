/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Shows the RUI sleep API (api.system.sleep). Each loop sleeps for 10 seconds
 * with api.system.sleep.all(), prints how long it slept, and blinks the green
 * LED. Needs the loader built with the rui-api snippet (-S rui-api).
 *
 * Measure the sleep current on battery: USB keeps the 16 MHz clock running.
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

#define SLEEP_TIME_MS 10000

void setup() {
	Serial.begin(115200);
	delay(2000);

	Serial.println("RAKwireless RUI API Sleep Example");
	Serial.println("------------------------------------------------------");

	pinMode(LED_BUILTIN, OUTPUT);
	digitalWrite(LED_BUILTIN, HIGH);
	delay(1000);
	digitalWrite(LED_BUILTIN, LOW);
}

void loop() {
	unsigned long start = millis();

	Serial.printf("Sleeping for %d ms\n", SLEEP_TIME_MS);
	api.system.sleep.all(SLEEP_TIME_MS);

	Serial.printf("Woke up after %lu ms\n", millis() - start);

	digitalWrite(LED_BUILTIN, HIGH);
	delay(1000);
	digitalWrite(LED_BUILTIN, LOW);
}

#endif
