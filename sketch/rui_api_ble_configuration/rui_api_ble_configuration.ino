/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * This example demonstrates the BLE configuration API: txPower, broadcastName,
 * advertiseInterval, advertise and mac.
 */

#include <Arduino.h>

bool advertising;

void setup() {
	Serial.begin(115200);
	delay(2000);

	Serial.println("RAKwireless BLE Configuration Example");
	Serial.println("------------------------------------------------------");

	api.ble.advertise.start(0);
	bool get_adv_status = api.ble.advertise.status();
	Serial.print("Get BLE Advertising status : ");
	Serial.println(get_adv_status);
	if (get_adv_status) {
		Serial.println("================= Set Configuration =================");
		if (!api.ble.settings.txPower.set(8)) {
			Serial.println("BLE Configuration - set TX power is incorrect!");
			return;
		}
		if (!api.ble.settings.advertiseInterval.set(2000)) {
			Serial.println("BLE Configuration - set advertise interval is incorrect!");
			return;
		}
		char dev_name[] = "RAKBLE-4631";
		if (!api.ble.settings.broadcastName.set(dev_name, strlen(dev_name))) {
			Serial.println("BLE Configuration - set broadcast name is incorrect!");
			return;
		}
		Serial.print("Set BLE Advertising Name : ");
		Serial.println(dev_name);
		Serial.println("Set BLE TX Power : 8");
		Serial.println("Set BLE Advertising Interval : 2000");
		if (!api.ble.advertise.start(60)) {
			Serial.println("BLE Configuration - set start advertise parameter is incorrect!");
			return;
		}
		advertising = true;
		Serial.println("+++++++++++++++++ START Advertising +++++++++++++++++");
		Serial.println("================= Get Configuration =================");
		Serial.print("Get BLE Advertising Name : ");
		Serial.println(api.ble.settings.broadcastName.get());
		Serial.print("Get BLE Advertising status : ");
		Serial.println(api.ble.advertise.status());
		Serial.print("Get BLE MAC Address : ");
		Serial.println(api.ble.mac.get());
		Serial.print("Get BLE position[2] MAC Address : ");
		Serial.println(api.ble.mac.get(2));
		Serial.print("Get BLE TX Power : ");
		Serial.println(api.ble.settings.txPower.get());
		Serial.print("Get BLE Advertising Interval : ");
		Serial.println(api.ble.settings.advertiseInterval.get());
	}
}

void loop() {
	if (api.ble.advertise.status() != advertising) {
		advertising = !advertising;
		Serial.println(advertising ? "+++++++++++++++++ START Advertising +++++++++++++++++" :
									 "+++++++++++++++++ STOP Advertising ++++++++++++++++++");
	}
	delay(100);
}
