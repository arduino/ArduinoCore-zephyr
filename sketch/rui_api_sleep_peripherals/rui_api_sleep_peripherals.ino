/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Shows how api.system.sleep.all() handles the peripherals. Serial1, Serial2,
 * Wire, SPI, the ADC and the PWM are used, and all() puts them to sleep with
 * the device.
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

#include <SPI.h>
#include <Wire.h>

#define SLEEP_TIME_MS  10000
#define BREATH_STEP_MS 4
#define SPI_TEST_BYTE  0xA5

/*
 * Every ADC channel in rak4631_nrf52840.overlay uses ADC_GAIN_1_6 with
 * ADC_REF_INTERNAL (0.6 V), so a reading saturates at 0.6 V * 6 = 3.6 V.
 */
#define ADC_FULL_SCALE_MV 3600
#define ADC_RESOLUTION    12

static char line[64];
static int wakeup_count;

/* Runs after every sleep, once all() has resumed the peripherals. */
static void wakeup_callback() {
	wakeup_count++;
}

static void print_line() {
	Serial1.println(line);
	Serial2.println(line);
}

/* WB_IO2 is set HIGH in setup(); neither the PWM nor the sleep may change it. */
static void test_gpio() {
	snprintf(line, sizeof(line), "GPIO: WB_IO2 is %s, expected HIGH",
			 digitalRead(WB_IO2) == HIGH ? "HIGH" : "LOW");
	print_line();
}

static void test_wire() {
	int found = 0;

	for (uint8_t address = 1; address < 127; address++) {
		Wire.beginTransmission(address);
		uint8_t error = Wire.endTransmission();

		if (error == 0) {
			snprintf(line, sizeof(line), "Wire: device at 0x%02X", address);
			print_line();
			found++;
		} else if (error != 2) {
			snprintf(line, sizeof(line), "Wire: error %u at 0x%02X", error, address);
			print_line();
			return;
		}
	}

	snprintf(line, sizeof(line), "Wire: %d devices found", found);
	print_line();
}

static void test_spi() {
	SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
	uint8_t received = SPI.transfer(SPI_TEST_BYTE);
	SPI.endTransaction();

	snprintf(line, sizeof(line), "SPI: sent 0x%02X, received 0x%02X", SPI_TEST_BYTE, received);
	print_line();
}

static void test_adc() {
	int value = analogRead(WB_A0);
	int pin_mv = value * ADC_FULL_SCALE_MV / (1 << ADC_RESOLUTION);

	/* On the RAK19007, WB_A0 reads the battery through a 5:3 divider. */
	snprintf(line, sizeof(line), "ADC: WB_A0 = %d mV, battery %d mV", pin_mv, pin_mv * 5 / 3);
	print_line();
}

static void test_pwm() {
	snprintf(line, sizeof(line), "PWM: green LED breathes, blue LED stays on");
	print_line();

	/* Stays on until all() turns the PWM off for the sleep. */
	analogWrite(LED_BLUE, 32);

	for (int step = 0; step <= 510; step++) {
		analogWrite(LED_GREEN, step <= 255 ? step : 510 - step);
		delay(BREATH_STEP_MS);
	}
}

static void test_serials() {
	snprintf(line, sizeof(line), "Serial: echo of the text typed since the wake-up");
	print_line();

	while (Serial1.available()) {
		Serial1.write(Serial1.read());
	}
	while (Serial2.available()) {
		Serial2.write(Serial2.read());
	}
}

void setup() {
	Serial1.begin(115200);
	Serial2.begin(115200);
	Wire.begin();
	SPI.begin();
	analogReadResolution(ADC_RESOLUTION);

	/* Switches on the 3V3_S power of the sensor slots. */
	pinMode(WB_IO2, OUTPUT);
	digitalWrite(WB_IO2, HIGH);

	/* A falling edge on WB_IO1 (a button to GND) ends the sleep early. */
	api.system.sleep.setup(RUI_WAKEUP_FALLING_EDGE, WB_IO1);

	api.system.sleep.registerWakeupCallback(wakeup_callback);

	snprintf(line, sizeof(line), "RAKwireless RUI API Peripheral Sleep Example");
	print_line();
}

void loop() {
	test_gpio();
	test_wire();
	test_spi();
	test_adc();
	test_pwm();
	test_serials();

	/* Sleep */
	snprintf(line, sizeof(line), "Sleeping for %d ms", SLEEP_TIME_MS);
	print_line();

	/* Flush the serial buffers before sleeping */
	Serial1.flush();
	Serial2.flush();

	unsigned long start = millis();
	api.system.sleep.all(SLEEP_TIME_MS);

	unsigned long slept = millis() - start;
	snprintf(line, sizeof(line), "Woke up after %lu ms by %s", slept,
			 slept < SLEEP_TIME_MS ? "WB_IO1" : "the timer");
	print_line();

	snprintf(line, sizeof(line), "Wakeup callback: called %d times", wakeup_count);
	print_line();
}

#endif
