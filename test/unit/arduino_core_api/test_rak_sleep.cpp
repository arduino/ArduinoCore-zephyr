/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#ifdef CONFIG_RAK_RUI_API
#include <CppUTest/TestHarness.h>

static int wakeup_count;
static volatile bool isr_sleep_done;
static volatile bool isr_sleep_in_isr;

static void count_wakeup(void) {
	wakeup_count++;
}

static void sleep_in_isr(struct k_timer *) {
	isr_sleep_in_isr = k_is_in_isr();
	api.system.sleep.cpu(1000);
	api.system.sleep.all(1000);
	isr_sleep_done = true;
}

TEST_GROUP(RakSleep){};

TEST(RakSleep, zero_returns_at_once) {
	unsigned long start = millis();

	api.system.sleep.cpu(0);
	api.system.sleep.all(0U);
	CHECK_TRUE(millis() - start < 5);
}

TEST(RakSleep, sleeps_for_the_given_time) {
	unsigned long start = millis();

	api.system.sleep.cpu(50);
	CHECK_TRUE(millis() - start >= 50);

	start = millis();
	api.system.sleep.all(50U);
	CHECK_TRUE(millis() - start >= 50);
}

TEST(RakSleep, accepts_unsigned_long) {
	unsigned long t = millis();

	api.system.sleep.all(50UL);
	CHECK_TRUE(millis() - t >= 50);

	api.system.sleep.cpu(millis() - t);
	CHECK_TRUE(millis() - t >= 100);
}

TEST(RakSleep, lora_returns_at_once) {
	unsigned long start = millis();

	api.system.sleep.lora(1000);
	api.system.sleep.lora(1000U);
	api.system.sleep.lora(1000UL);
	CHECK_TRUE(millis() - start < 5);
}

TEST(RakSleep, returns_at_once_in_isr) {
	struct k_timer timer;
	unsigned long start = millis();

	isr_sleep_done = false;
	isr_sleep_in_isr = false;
	k_timer_init(&timer, sleep_in_isr, NULL);
	k_timer_start(&timer, K_MSEC(10), K_NO_WAIT);

	/* Busy-wait so that the timer interrupt cuts into this thread. */
	while (!isr_sleep_done && millis() - start < 2000) {
	}
	k_timer_stop(&timer);

	CHECK_TRUE(isr_sleep_done);
	CHECK_TRUE(isr_sleep_in_isr);
	CHECK_TRUE(millis() - start < 500);
}

TEST(RakSleep, wakeup_callback_runs_once_per_sleep) {
	CHECK_TRUE(api.system.sleep.registerWakeupCallback(count_wakeup));
	CHECK_TRUE(api.system.sleep.registerWakeupCallback(count_wakeup));
	CHECK_FALSE(api.system.sleep.registerWakeupCallback(nullptr));

	wakeup_count = 0;
	api.system.sleep.cpu(1);
	LONGS_EQUAL(1, wakeup_count);

	api.system.sleep.cpu(0);
	LONGS_EQUAL(1, wakeup_count);

	api.system.sleep.all(1);
	LONGS_EQUAL(2, wakeup_count);
}

#endif /* CONFIG_RAK_RUI_API */
