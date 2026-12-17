/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT rak_emul_bt_hci

#include <string.h>

#include <zephyr/bluetooth/buf.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/hci_vs.h>
#include <zephyr/device.h>
#include <zephyr/drivers/bluetooth.h>
#include <zephyr/kernel.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>

#include <rak/emul_bt_hci.h>

/* Room for the longest return parameters, those the emulator does not set are 0 */
#define MAX_RETURN_LEN 65

static const struct device *const controller = DEVICE_DT_INST_GET(0);

/* RAK_EMUL_BT_HCI_MAC, the least significant byte first */
static const bt_addr_t mac = {.val = {0xE5, 0xD4, 0xC3, 0xB2, 0xA1, 0xD3}};

static struct rak_emul_bt_hci_state state;
static bool fail_next_adv;
static uint32_t next_adv_delay_ms;

/* The power levels of the nRF52840: its controller takes the next lower one */
static int8_t supported_tx_power(int8_t dbm) {
	static const int8_t levels[] = {8, 7, 6, 5, 4, 3, 2, 0, -4, -8, -12, -16, -20};

	ARRAY_FOR_EACH (levels, i) {
		if (dbm >= levels[i]) {
			return levels[i];
		}
	}

	return -40;
}

static void send_event(uint8_t code, const void *data, uint8_t len) {
	struct net_buf *buf = bt_buf_get_evt(code, false, K_FOREVER);
	struct bt_hci_evt_hdr *hdr = net_buf_add(buf, sizeof(*hdr));

	hdr->evt = code;
	hdr->len = len;
	net_buf_add_mem(buf, data, len);

	bt_hci_recv(controller, buf);
}

static void set_adv_enable(const uint8_t *param, uint8_t *status) {
	if (param[0] == BT_HCI_LE_ADV_ENABLE && next_adv_delay_ms != 0) {
		const uint32_t ms = next_adv_delay_ms;

		next_adv_delay_ms = 0;
		k_msleep(ms);
	}

	if (param[0] == BT_HCI_LE_ADV_ENABLE && fail_next_adv) {
		fail_next_adv = false;
		*status = BT_HCI_ERR_CMD_DISALLOWED;
		return;
	}

	state.adv_enabled = param[0] == BT_HCI_LE_ADV_ENABLE;
}

static void set_tx_power(const struct bt_hci_cp_vs_write_tx_power_level *cp,
						 struct bt_hci_rp_vs_write_tx_power_level *rp) {
	rp->handle_type = cp->handle_type;
	rp->handle = cp->handle;
	rp->selected_tx_power = supported_tx_power(cp->tx_power_level);

	if (cp->handle_type == BT_HCI_VS_LL_HANDLE_TYPE_ADV) {
		state.adv_tx_power = rp->selected_tx_power;
	} else {
		state.conn_tx_power = rp->selected_tx_power;
	}
}

/* The return parameters start with a status, where 0 is success */
static void run_command(uint16_t opcode, const void *param, uint8_t *ret) {
	switch (opcode) {
	case BT_HCI_OP_READ_LOCAL_FEATURES:
		/* LE supported, BR/EDR not supported */
		((struct bt_hci_rp_read_local_features *)ret)->features[4] = BIT(6) | BIT(5);
		break;
	case BT_HCI_OP_READ_BD_ADDR:
		((struct bt_hci_rp_read_bd_addr *)ret)->bdaddr = mac;
		break;
	case BT_HCI_OP_LE_READ_BUFFER_SIZE: {
		struct bt_hci_rp_le_read_buffer_size *rp = (void *)ret;

		rp->le_max_len = sys_cpu_to_le16(27);
		rp->le_max_num = 4;
		break;
	}
	case BT_HCI_OP_LE_SET_ADV_PARAM:
		state.adv_interval =
			sys_le16_to_cpu(((const struct bt_hci_cp_le_set_adv_param *)param)->min_interval);
		break;
	case BT_HCI_OP_LE_SET_ADV_DATA: {
		const struct bt_hci_cp_le_set_adv_data *cp = param;

		state.adv_data_len = cp->len;
		memcpy(state.adv_data, cp->data, sizeof(state.adv_data));
		break;
	}
	case BT_HCI_OP_LE_SET_ADV_ENABLE:
		set_adv_enable(param, ret);
		break;
	case BT_HCI_OP_VS_WRITE_TX_POWER_LEVEL:
		set_tx_power(param, (void *)ret);
		break;
	default:
		break;
	}
}

static int emul_open(const struct device *dev) {
	ARG_UNUSED(dev);

	return 0;
}

static int emul_send(const struct device *dev, struct net_buf *buf) {
	struct {
		struct bt_hci_evt_cmd_complete evt;
		uint8_t ret[MAX_RETURN_LEN];
	} __packed complete = {.evt.ncmd = 1};

	ARG_UNUSED(dev);

	if (net_buf_pull_u8(buf) == BT_HCI_H4_CMD) {
		const struct bt_hci_cmd_hdr *hdr = net_buf_pull_mem(buf, sizeof(*hdr));

		complete.evt.opcode = hdr->opcode;
		run_command(sys_le16_to_cpu(hdr->opcode), buf->data, complete.ret);
		send_event(BT_HCI_EVT_CMD_COMPLETE, &complete, sizeof(complete));
	}

	net_buf_unref(buf);

	return 0;
}

const struct rak_emul_bt_hci_state *rak_emul_bt_hci_get_state(void) {
	return &state;
}

void rak_emul_bt_hci_fail_next_adv(void) {
	fail_next_adv = true;
}

void rak_emul_bt_hci_delay_next_adv(uint32_t ms) {
	next_adv_delay_ms = ms;
}

void rak_emul_bt_hci_connect(uint16_t handle) {
	struct {
		struct bt_hci_evt_le_meta_event meta;
		struct bt_hci_evt_le_conn_complete evt;
	} __packed complete = {
		.meta.subevent = BT_HCI_EVT_LE_CONN_COMPLETE,
		.evt =
			{
				.handle = sys_cpu_to_le16(handle),
				.role = BT_HCI_ROLE_PERIPHERAL,
				.peer_addr = {.type = BT_ADDR_LE_RANDOM, .a.val = {handle, 0, 0, 0, 0, 0xC0}},
				.interval = sys_cpu_to_le16(40),
				.supv_timeout = sys_cpu_to_le16(400),
			},
	};

	state.adv_enabled = false;
	state.conn_tx_power = 0;
	send_event(BT_HCI_EVT_LE_META_EVENT, &complete, sizeof(complete));
}

void rak_emul_bt_hci_disconnect(uint16_t handle) {
	const struct bt_hci_evt_disconn_complete evt = {
		.handle = sys_cpu_to_le16(handle),
		.reason = BT_HCI_ERR_REMOTE_USER_TERM_CONN,
	};

	send_event(BT_HCI_EVT_DISCONN_COMPLETE, &evt, sizeof(evt));
}

EXPORT_SYMBOL(rak_emul_bt_hci_get_state);
EXPORT_SYMBOL(rak_emul_bt_hci_fail_next_adv);
EXPORT_SYMBOL(rak_emul_bt_hci_delay_next_adv);
EXPORT_SYMBOL(rak_emul_bt_hci_connect);
EXPORT_SYMBOL(rak_emul_bt_hci_disconnect);

static DEVICE_API(bt_hci, emul_api) = {
	.open = emul_open,
	.send = emul_send,
};

static struct bt_hci_driver_data emul_data;
static const struct bt_hci_driver_config emul_config = BT_DT_HCI_DRIVER_CONFIG_INST_GET(0);

DEVICE_DT_INST_DEFINE(0, NULL, NULL, &emul_data, &emul_config, POST_KERNEL,
					  CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &emul_api);
