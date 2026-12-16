/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * This example shows timer function.
 */

#include <Arduino.h>

void handler(void *data) {
	Serial.printf("[%lu]This is the handler of timer #%d\r\n", millis(), (int)data);
	/*
	 * Actually, the handler is not executed in interrupt context. The real ISR
	 * for timer just submits a work item to the RAK work queue, and the thread
	 * of that queue calls the handler.
	 */
}

void setup() {
	Serial.begin(115200);
	delay(2000);

	Serial.println("RAKwireless System Timer Example");
	Serial.println("------------------------------------------------------");

	for (int i = 0; i < RAK_TIMER_ID_MAX; i++) {
		if (api.system.timer.create((RAK_TIMER_ID)i, (RAK_TIMER_HANDLER)handler,
									RAK_TIMER_PERIODIC) != true) {
			Serial.printf("Creating timer #%d failed.\r\n", i);
			continue;
		}
		if (api.system.timer.start((RAK_TIMER_ID)i, (i + 1) * 1000, (void *)i) != true) {
			Serial.printf("Starting timer #%d failed.\r\n", i);
			continue;
		}
	}
}

void loop() {
}
