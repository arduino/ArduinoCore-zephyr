/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#ifdef CONFIG_RAK_RUI_API
#include <CppUTest/TestHarness.h>

static volatile int calls;
static void *volatile last_data;
static volatile bool in_isr;
static volatile k_tid_t handler_thread;

static void count_call(void *data) {
	calls++;
	last_data = data;
	in_isr = k_is_in_isr();
	handler_thread = k_current_get();
}

static void stop_itself(void *) {
	calls++;
	api.system.timer.stop(RAK_TIMER_0);
}

static void restart_and_block(void *) {
	calls++;
	if (calls == 1) {
		api.system.timer.start(RAK_TIMER_0, 10, nullptr);
		delay(30);
	}
}

static void block(void *) {
	delay(30);
}

static void print_and_wait(void *) {
	char text[64];

	snprintf(text, sizeof(text), "%f", 3.14);
	delay(5);
	calls++;
}

TEST_GROUP(RakTimer) {
	int data;

	void setup() override {
		calls = 0;
		last_data = nullptr;
	}

	void teardown() override {
		api.system.timer.stop(RAK_TIMER_0);
		api.system.timer.stop(RAK_TIMER_4);
	}
};

// Timer 3 is used by no other test
TEST(RakTimer, start_and_stop_need_create) {
	CHECK_FALSE(api.system.timer.start(RAK_TIMER_3, 10, nullptr));
	CHECK_FALSE(api.system.timer.stop(RAK_TIMER_3));
}

TEST(RakTimer, rejects_invalid_arguments) {
	CHECK_FALSE(api.system.timer.create(RAK_TIMER_ID_MAX, count_call, RAK_TIMER_ONESHOT));
	CHECK_FALSE(api.system.timer.create(RAK_TIMER_0, nullptr, RAK_TIMER_ONESHOT));
	CHECK_FALSE(api.system.timer.start(RAK_TIMER_ID_MAX, 10, nullptr));
	CHECK_FALSE(api.system.timer.stop(RAK_TIMER_ID_MAX));

	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, count_call, RAK_TIMER_ONESHOT));
	CHECK_FALSE(api.system.timer.start(RAK_TIMER_0, 0, nullptr));
}

TEST(RakTimer, oneshot_runs_once_in_another_thread) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, count_call, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 20, &data));
	delay(10);
	LONGS_EQUAL(0, calls);

	delay(100);
	LONGS_EQUAL(1, calls);
	POINTERS_EQUAL(&data, last_data);
	CHECK_FALSE(in_isr);
	CHECK_TRUE(handler_thread != k_current_get());
}

TEST(RakTimer, periodic_runs_until_stop) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_4, count_call, RAK_TIMER_PERIODIC));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_4, 20, nullptr));
	delay(110);
	CHECK_TRUE(api.system.timer.stop(RAK_TIMER_4));

	int stopped_at = calls;

	CHECK_TRUE(stopped_at >= 4 && stopped_at <= 6);
	delay(50);
	LONGS_EQUAL(stopped_at, calls);
}

TEST(RakTimer, start_again_restarts_with_the_new_values) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, count_call, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 20, nullptr));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 60, &data));
	delay(40);
	LONGS_EQUAL(0, calls);

	delay(60);
	LONGS_EQUAL(1, calls);
	POINTERS_EQUAL(&data, last_data);
}

TEST(RakTimer, create_stops_a_running_timer) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, count_call, RAK_TIMER_PERIODIC));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 10, nullptr));
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, count_call, RAK_TIMER_ONESHOT));
	delay(50);
	LONGS_EQUAL(0, calls);
}

TEST(RakTimer, handler_can_stop_its_own_timer) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, stop_itself, RAK_TIMER_PERIODIC));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 10, nullptr));
	delay(60);
	LONGS_EQUAL(1, calls);
}

TEST(RakTimer, handler_can_restart_its_own_timer) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, restart_and_block, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 10, nullptr));
	delay(100);
	LONGS_EQUAL(2, calls);
}

// Timer 0 expires while the handler of timer 4 keeps the work queue busy
TEST(RakTimer, stop_drops_a_due_call) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_4, block, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, count_call, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_4, 5, nullptr));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 10, nullptr));
	delay(20);
	CHECK_TRUE(api.system.timer.stop(RAK_TIMER_0));
	delay(50);
	LONGS_EQUAL(0, calls);
}

TEST(RakTimer, handler_can_format_and_block) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, print_and_wait, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 10, nullptr));
	delay(50);
	LONGS_EQUAL(1, calls);
}

TEST(RakTimer, runs_during_a_sleep) {
	unsigned long start = millis();

	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, count_call, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 10, nullptr));
	api.system.sleep.cpu(50);
	LONGS_EQUAL(1, calls);
	CHECK_TRUE(millis() - start >= 50);
}

#endif /* CONFIG_RAK_RUI_API */
