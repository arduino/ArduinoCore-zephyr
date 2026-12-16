/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/hci_vs.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>

#include <rzi/err.h>
#include <rzi/lorawan/lorawan.h>

#include <rak/ble.h>
#include <rak/workqueue.h>

LOG_MODULE_DECLARE(rak_settings);

BUILD_ASSERT(RAK_BLE_NAME_MAX_LEN <= CONFIG_BT_DEVICE_NAME_MAX);

/* The handle of the only advertising set */
#define ADV_HANDLE 0

#define ADV_DATA(name)                                                                             \
	{                                                                                              \
		BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),                      \
		BT_DATA(BT_DATA_NAME_COMPLETE, name, strlen(name)),                                        \
	}

static void adv_timeout(struct k_work *work);

static K_MUTEX_DEFINE(lock);
static K_WORK_DELAYABLE_DEFINE(adv_timeout_work, adv_timeout);

static int8_t tx_power = CONFIG_BT_CTLR_TX_PWR_DBM;
static uint32_t adv_interval_ms = 300;
static uint8_t adv_timeout_sec;

static enum {
	ADV_OFF,
	ADV_ON,
	ADV_PAUSED, /* by a connection: starts again when it ends */
} adv_state;

static void set_default_name(void) {
	char name[sizeof("RAK.XXXXXX")];
	uint8_t dev_eui[8] = {0};

	/* Without a DevEUI the name is RAK.000000 */
	int rc = rzi_lorawan_get_dev_eui(dev_eui, sizeof(dev_eui));
	if (rc != 0 && rc != -RZI_ERR_NO_DATA) {
		LOG_ERR("Failed to read the DevEUI: %s", rzi_err_str(rc));
	}

	snprintf(name, sizeof(name), "RAK.%02X%02X%02X", dev_eui[5], dev_eui[6], dev_eui[7]);
	(void)bt_set_name(name);
}

static int start_stack(void) {
	int rc = bt_enable(NULL);
	if (rc != 0) {
		LOG_ERR("Failed to start Bluetooth: %d", rc);
		return rc;
	}

	set_default_name();

	return 0;
}

SYS_INIT(start_stack, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int write_tx_power(uint8_t handle_type, uint16_t handle, int8_t dbm) {
	struct bt_hci_cp_vs_write_tx_power_level *cp;
	struct bt_hci_rp_vs_write_tx_power_level *rp;
	struct net_buf *buf = bt_hci_cmd_alloc(K_FOREVER);
	struct net_buf *rsp;

	cp = net_buf_add(buf, sizeof(*cp));
	cp->handle_type = handle_type;
	cp->handle = sys_cpu_to_le16(handle);
	cp->tx_power_level = dbm;

	int rc = bt_hci_cmd_send_sync(BT_HCI_OP_VS_WRITE_TX_POWER_LEVEL, buf, &rsp);
	if (rc != 0) {
		LOG_ERR("Failed to set the Bluetooth TX power: %d", rc);
		return rc;
	}

	/* The controller takes the closest power that it supports */
	rp = (void *)rsp->data;
	rc = rp->selected_tx_power == dbm ? 0 : -EINVAL;
	net_buf_unref(rsp);

	return rc;
}

static int start_adv(void) {
	const uint32_t interval = BT_GAP_MS_TO_ADV_INTERVAL(adv_interval_ms);
	const struct bt_le_adv_param param =
		BT_LE_ADV_PARAM_INIT(BT_LE_ADV_OPT_CONN, interval, interval, NULL);
	const char *name = bt_get_name();
	const struct bt_data ad[] = ADV_DATA(name);

	int rc = bt_le_adv_start(&param, ad, ARRAY_SIZE(ad), NULL, 0);
	if (rc != 0) {
		LOG_ERR("Failed to start the advertising: %d", rc);
		return rc;
	}

	adv_state = ADV_ON;

	return 0;
}

static int stop_adv(void) {
	if (adv_state == ADV_OFF) {
		return 0;
	}

	int rc = bt_le_adv_stop();
	if (rc != 0) {
		LOG_ERR("Failed to stop the advertising: %d", rc);
		return rc;
	}

	adv_state = ADV_OFF;

	return 0;
}

static void adv_timeout(struct k_work *work) {
	ARG_UNUSED(work);

	k_mutex_lock(&lock, K_FOREVER);

	/* The advertising may have ended, or a connection paused it */
	if (adv_state == ADV_ON) {
		(void)stop_adv();
	}

	k_mutex_unlock(&lock);
}

static void connected(struct bt_conn *conn, uint8_t err) {
	uint16_t handle;

	if (err != 0) {
		LOG_ERR("Failed to connect: %u", err);
		return;
	}
	k_mutex_lock(&lock, K_FOREVER);

	/* Otherwise the sketch advertises with the Zephyr API */
	if (adv_state == ADV_ON) {
		(void)k_work_cancel_delayable(&adv_timeout_work);
		adv_state = ADV_PAUSED;

		/* Every connection starts at the default power */
		if (bt_hci_get_conn_handle(conn, &handle) == 0) {
			(void)write_tx_power(BT_HCI_VS_LL_HANDLE_TYPE_CONN, handle, tx_power);
		}
	}

	k_mutex_unlock(&lock);
}

/* Called when a connection ends, but also when the advertising stops */
static void recycled(void) {
	k_mutex_lock(&lock, K_FOREVER);

	if (adv_state == ADV_PAUSED && start_adv() == 0 && adv_timeout_sec != 0) {
		(void)rak_work_reschedule(&adv_timeout_work, K_SECONDS(adv_timeout_sec));
	}

	k_mutex_unlock(&lock);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.recycled = recycled,
};

int rak_ble_set_tx_power(int8_t dbm) {
	k_mutex_lock(&lock, K_FOREVER);

	int rc = write_tx_power(BT_HCI_VS_LL_HANDLE_TYPE_ADV, ADV_HANDLE, dbm);
	if (rc != 0) {
		goto unlock;
	}

	tx_power = dbm;

unlock:
	if (rc == -EINVAL) {
		(void)write_tx_power(BT_HCI_VS_LL_HANDLE_TYPE_ADV, ADV_HANDLE, tx_power);
	}

	k_mutex_unlock(&lock);
	return rc;
}

int8_t rak_ble_get_tx_power(void) {
	return tx_power;
}

int rak_ble_set_adv_interval(uint32_t ms) {
	if (ms < RAK_BLE_ADV_INTERVAL_MIN_MS || ms > RAK_BLE_ADV_INTERVAL_MAX_MS) {
		return -EINVAL;
	}

	adv_interval_ms = ms;

	return 0;
}

uint32_t rak_ble_get_adv_interval(void) {
	return adv_interval_ms;
}

int rak_ble_set_name(const char *name) {
	size_t len = name != NULL ? strlen(name) : 0;

	if (len == 0 || len > RAK_BLE_NAME_MAX_LEN) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);

	int rc = bt_set_name(name);
	if (rc != 0) {
		goto unlock;
	}

	if (adv_state == ADV_ON) {
		const struct bt_data ad[] = ADV_DATA(name);

		rc = bt_le_adv_update_data(ad, ARRAY_SIZE(ad), NULL, 0);
	}

unlock:
	k_mutex_unlock(&lock);
	return rc;
}

int rak_ble_get_name(char *buf, size_t size) {
	if (size <= RAK_BLE_NAME_MAX_LEN) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	snprintf(buf, size, "%s", bt_get_name());
	k_mutex_unlock(&lock);

	return 0;
}

int rak_ble_adv_start(uint8_t seconds) {
	struct k_work_sync sync;

	if (seconds > RAK_BLE_ADV_TIME_MAX_S) {
		return -EINVAL;
	}

	/* Before the lock: this waits for a running adv_timeout() work, which takes it */
	(void)k_work_cancel_delayable_sync(&adv_timeout_work, &sync);

	k_mutex_lock(&lock, K_FOREVER);

	adv_timeout_sec = seconds;

	int rc = stop_adv();
	if (rc != 0) {
		goto unlock;
	}

	rc = start_adv();
	if (rc != 0) {
		goto unlock;
	}

	(void)k_work_cancel_delayable(&adv_timeout_work);

	if (seconds != 0) {
		(void)rak_work_reschedule(&adv_timeout_work, K_SECONDS(seconds));
	}

unlock:
	k_mutex_unlock(&lock);
	return rc;
}

int rak_ble_adv_stop(void) {
	k_mutex_lock(&lock, K_FOREVER);

	int rc = stop_adv();

	k_mutex_unlock(&lock);

	return rc;
}

bool rak_ble_adv_is_running(void) {
	return adv_state == ADV_ON;
}

int rak_ble_get_mac(char *buf, size_t size) {
	bt_addr_le_t addr = {0};
	size_t count = 1;

	if (size <= RAK_BLE_MAC_LEN) {
		return -EINVAL;
	}

	buf[0] = '\0';

	bt_id_get(&addr, &count);
	if (count == 0) {
		return -EAGAIN;
	}

	snprintf(buf, size, "%02X%02X%02X%02X%02X%02X", addr.a.val[5], addr.a.val[4], addr.a.val[3],
			 addr.a.val[2], addr.a.val[1], addr.a.val[0]);

	return 0;
}

EXPORT_SYMBOL(rak_ble_set_tx_power);
EXPORT_SYMBOL(rak_ble_get_tx_power);
EXPORT_SYMBOL(rak_ble_set_adv_interval);
EXPORT_SYMBOL(rak_ble_get_adv_interval);
EXPORT_SYMBOL(rak_ble_set_name);
EXPORT_SYMBOL(rak_ble_get_name);
EXPORT_SYMBOL(rak_ble_adv_start);
EXPORT_SYMBOL(rak_ble_adv_stop);
EXPORT_SYMBOL(rak_ble_adv_is_running);
EXPORT_SYMBOL(rak_ble_get_mac);
