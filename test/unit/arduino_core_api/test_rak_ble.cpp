/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#ifdef CONFIG_RAK_EMUL_BT_HCI
#include <errno.h>
#include <string.h>

#include <CppUTest/TestHarness.h>
#include <rak/emul_bt_hci.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>

static const struct rak_emul_bt_hci_state *const radio = rak_emul_bt_hci_get_state();

static int sketch_connected;
static int sketch_disconnected;

static void on_connected(struct bt_conn *, uint8_t) {
	sketch_connected++;
}

static void on_disconnected(struct bt_conn *, uint8_t) {
	sketch_disconnected++;
}

static void block(void *) {
	delay(1000);
}

// Flags (general discoverable, no BR/EDR), then the complete name
static void check_advertised_name(const char *name) {
	uint8_t expected[31] = {2, 0x01, 0x06, (uint8_t)(strlen(name) + 1), 0x09};

	memcpy(&expected[5], name, strlen(name));
	LONGS_EQUAL(5 + strlen(name), radio->adv_data_len);
	MEMCMP_EQUAL(expected, radio->adv_data, radio->adv_data_len);
}

static void check_advertising(bool expected) {
	CHECK_EQUAL(expected, api.ble.advertise.status());
	CHECK_EQUAL(expected, radio->adv_enabled);
}

TEST_GROUP(RakBle) {
	uint16_t connections = 0;

	void connect() {
		rak_emul_bt_hci_connect(++connections);
		delay(50);
	}

	void disconnect() {
		rak_emul_bt_hci_disconnect(connections--);
		delay(50);
	}

	// The loader waits for the controller to start the advertising again
	void disconnect_with_slow_restart() {
		rak_emul_bt_hci_delay_next_adv(200);
		disconnect();
		check_advertising(false);
	}

	void teardown() override {
		api.ble.advertise.stop();
		while (connections > 0) {
			disconnect();
		}
		api.ble.settings.txPower.set(0);
	}
};

// First in this file: the other tests change the settings. The mps2 flash simulator has no DevEUI.
TEST(RakBle, defaults) {
	STRCMP_EQUAL("RAK.000000", api.ble.settings.broadcastName.get());
	LONGS_EQUAL(300, api.ble.settings.advertiseInterval.get());
	LONGS_EQUAL(0, api.ble.settings.txPower.get());
	check_advertising(false);
}

TEST(RakBle, stack_runs_since_boot) {
	LONGS_EQUAL(-EALREADY, bt_enable(nullptr));
}

TEST(RakBle, mac) {
	STRCMP_EQUAL(RAK_EMUL_BT_HCI_MAC, api.ble.mac.get());
	STRCMP_EQUAL("D3", api.ble.mac.get(0));
	STRCMP_EQUAL("E5", api.ble.mac.get(5));
	STRCMP_EQUAL("", api.ble.mac.get(6));
	STRCMP_EQUAL("", api.ble.mac.get(255));
}

TEST(RakBle, interval_limits) {
	CHECK_TRUE(api.ble.settings.advertiseInterval.set(20));
	CHECK_TRUE(api.ble.settings.advertiseInterval.set(10240));
	CHECK_FALSE(api.ble.settings.advertiseInterval.set(19));
	CHECK_FALSE(api.ble.settings.advertiseInterval.set(10241));
	CHECK_FALSE(api.ble.settings.advertiseInterval.set(-1));
	LONGS_EQUAL(10240, api.ble.settings.advertiseInterval.get());
}

TEST(RakBle, interval_is_used_at_the_next_start) {
	CHECK_TRUE(api.ble.settings.advertiseInterval.set(2000));
	CHECK_TRUE(api.ble.advertise.start(0));
	LONGS_EQUAL(3200, radio->adv_interval);

	CHECK_TRUE(api.ble.settings.advertiseInterval.set(100));
	LONGS_EQUAL(3200, radio->adv_interval);
	CHECK_TRUE(api.ble.advertise.start(0));
	LONGS_EQUAL(160, radio->adv_interval);
	check_advertising(true);
}

TEST(RakBle, name_length) {
	// RUI sketches pass the length with or without the terminating NUL
	CHECK_TRUE(api.ble.settings.broadcastName.set("RAKBLE", 6));
	STRCMP_EQUAL("RAKBLE", api.ble.settings.broadcastName.get());
	CHECK_TRUE(api.ble.settings.broadcastName.set("RAKBLE", sizeof("RAKBLE")));
	STRCMP_EQUAL("RAKBLE", api.ble.settings.broadcastName.get());
	CHECK_TRUE(api.ble.settings.broadcastName.set("RAKBLE", 3));
	STRCMP_EQUAL("RAK", api.ble.settings.broadcastName.get());

	CHECK_FALSE(api.ble.settings.broadcastName.set(nullptr, 3));
	CHECK_FALSE(api.ble.settings.broadcastName.set("RAKBLE", 0));
	CHECK_FALSE(api.ble.settings.broadcastName.set("", 1));
	CHECK_FALSE(api.ble.settings.broadcastName.set("123456789012345678901234567", 27));
	STRCMP_EQUAL("RAK", api.ble.settings.broadcastName.get());
}

TEST(RakBle, name_is_advertised) {
	CHECK_TRUE(api.ble.settings.broadcastName.set("first", 5));
	CHECK_TRUE(api.ble.advertise.start(0));
	check_advertised_name("first");

	CHECK_TRUE(api.ble.settings.broadcastName.set("12345678901234567890123456", 26));
	check_advertised_name("12345678901234567890123456");
	check_advertising(true);
}

TEST(RakBle, unsupported_tx_power_keeps_the_old_one) {
	CHECK_TRUE(api.ble.settings.txPower.set(8));
	LONGS_EQUAL(8, radio->adv_tx_power);

	CHECK_FALSE(api.ble.settings.txPower.set(1));
	CHECK_FALSE(api.ble.settings.txPower.set(9));
	CHECK_FALSE(api.ble.settings.txPower.set(-50));
	LONGS_EQUAL(8, api.ble.settings.txPower.get());
	LONGS_EQUAL(8, radio->adv_tx_power);

	CHECK_TRUE(api.ble.settings.txPower.set(-40));
	LONGS_EQUAL(-40, api.ble.settings.txPower.get());
	LONGS_EQUAL(-40, radio->adv_tx_power);
}

TEST(RakBle, connection_uses_the_tx_power) {
	CHECK_TRUE(api.ble.settings.txPower.set(4));
	CHECK_TRUE(api.ble.advertise.start(0));
	connect();
	LONGS_EQUAL(4, radio->conn_tx_power);
}

TEST(RakBle, start_and_stop) {
	CHECK_TRUE(api.ble.advertise.stop());
	CHECK_FALSE(api.ble.advertise.start(181));
	check_advertising(false);

	CHECK_TRUE(api.ble.advertise.start(180));
	check_advertising(true);
	CHECK_TRUE(api.ble.advertise.stop());
	check_advertising(false);
}

TEST(RakBle, advertising_ends_after_its_time) {
	CHECK_TRUE(api.ble.advertise.start(1));
	delay(900);
	check_advertising(true);
	delay(200);
	check_advertising(false);
}

TEST(RakBle, start_again_replaces_the_time) {
	CHECK_TRUE(api.ble.advertise.start(1));
	delay(700);
	CHECK_TRUE(api.ble.advertise.start(1));
	delay(700);
	check_advertising(true);

	CHECK_TRUE(api.ble.advertise.start(0));
	delay(1500);
	check_advertising(true);
}

TEST(RakBle, stop_drops_the_time) {
	CHECK_TRUE(api.ble.advertise.start(1));
	CHECK_TRUE(api.ble.advertise.stop());
	CHECK_TRUE(api.ble.advertise.start(0));
	delay(1500);
	check_advertising(true);
}

// The first time expires while a timer handler keeps the RAK work queue busy
TEST(RakBle, start_again_drops_a_late_timeout) {
	CHECK_TRUE(api.system.timer.create(RAK_TIMER_0, block, RAK_TIMER_ONESHOT));
	CHECK_TRUE(api.system.timer.start(RAK_TIMER_0, 500, nullptr));
	CHECK_TRUE(api.ble.advertise.start(1));
	delay(1200);
	check_advertising(true);

	CHECK_TRUE(api.ble.advertise.start(10));
	delay(1000);
	check_advertising(true);
}

TEST(RakBle, failed_start) {
	rak_emul_bt_hci_fail_next_adv();
	CHECK_FALSE(api.ble.advertise.start(0));
	check_advertising(false);

	CHECK_TRUE(api.ble.advertise.start(0));
	check_advertising(true);
}

TEST(RakBle, advertising_restarts_after_a_disconnect) {
	CHECK_TRUE(api.ble.advertise.start(0));
	connect();
	check_advertising(false);
	disconnect();
	check_advertising(true);
}

TEST(RakBle, disconnect_starts_the_time_again) {
	CHECK_TRUE(api.ble.advertise.start(1));
	connect();
	delay(1500);
	check_advertising(false);

	disconnect();
	delay(700);
	check_advertising(true);
	delay(400);
	check_advertising(false);
}

// The restart schedules the old time while start() waits for it
TEST(RakBle, start_during_a_restart_replaces_the_time) {
	CHECK_TRUE(api.ble.advertise.start(1));
	connect();
	disconnect_with_slow_restart();
	CHECK_TRUE(api.ble.advertise.start(3));
	delay(1500);
	check_advertising(true);
	delay(2000);
	check_advertising(false);
}

TEST(RakBle, start_during_a_restart_drops_the_time) {
	CHECK_TRUE(api.ble.advertise.start(1));
	connect();
	disconnect_with_slow_restart();
	CHECK_TRUE(api.ble.advertise.start(0));
	delay(1500);
	check_advertising(true);
}

TEST(RakBle, stop_during_a_connection) {
	CHECK_TRUE(api.ble.advertise.start(0));
	connect();
	CHECK_TRUE(api.ble.advertise.stop());
	disconnect();
	check_advertising(false);
}

TEST(RakBle, start_during_a_connection) {
	CHECK_TRUE(api.ble.advertise.start(0));
	connect();
	CHECK_TRUE(api.ble.advertise.start(0));
	check_advertising(true);

	connect();
	check_advertising(false);
	disconnect();
	check_advertising(true);
	disconnect();
	check_advertising(true);
}

// The handlers of the sketch and of the loader both run
TEST(RakBle, sketch_connection_handlers) {
	static struct bt_conn_cb callbacks = {
		.connected = on_connected,
		.disconnected = on_disconnected,
	};

	LONGS_EQUAL(0, bt_conn_cb_register(&callbacks));
	CHECK_TRUE(api.ble.advertise.start(0));
	connect();
	LONGS_EQUAL(1, sketch_connected);
	check_advertising(false);
	disconnect();
	LONGS_EQUAL(1, sketch_disconnected);
	check_advertising(true);
}

TEST(RakBle, zephyr_advertising_is_left_alone) {
	LONGS_EQUAL(0, bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, nullptr, 0, nullptr, 0));
	CHECK_FALSE(api.ble.advertise.status());
	CHECK_TRUE(api.ble.advertise.stop());
	CHECK_TRUE(radio->adv_enabled);

	connect();
	disconnect();
	check_advertising(false);
}

#endif /* CONFIG_RAK_EMUL_BT_HCI */
