/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifdef CONFIG_USE_NETWORK_LED_TRACKER

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/net_stats.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(network_leds);

/* Track the interface types the core has and the board has an LED for */
#if defined(CONFIG_NET_L2_ETHERNET) && DT_NODE_EXISTS(DT_ALIAS(led_ethernet))
#define TRACK_ETHERNET 1
#endif
#if defined(CONFIG_WIFI) && DT_NODE_EXISTS(DT_ALIAS(led_wifi))
#define TRACK_WIFI 1
#endif
#if !defined(TRACK_ETHERNET) && !defined(TRACK_WIFI)
#error "USE_NETWORK_LED_TRACKER: no led-ethernet or led-wifi alias for the interfaces"
#endif

#define POLL_PERIOD K_MSEC(100)

struct iface_activity_tracker {
	const char *name;
	struct net_if *(*get_iface)(void);
	struct gpio_dt_spec led;
	struct net_if *iface;
	bool led_ready;
	uint64_t last_tx;
	uint64_t last_rx;
};

static struct iface_activity_tracker trackers[] = {
#if defined(TRACK_ETHERNET)
	{
		.name = "Ethernet",
		.get_iface = net_if_get_first_ethernet,
		.led = GPIO_DT_SPEC_GET(DT_ALIAS(led_ethernet), gpios),
	},
#endif
#if defined(TRACK_WIFI)
	{
		.name = "Wi-Fi",
		.get_iface = net_if_get_wifi_sta,
		.led = GPIO_DT_SPEC_GET(DT_ALIAS(led_wifi), gpios),
	},
#endif
};

static void poll_net_activity_handler(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(net_poll_work, poll_net_activity_handler);

/* Light the LED while the interface sent or received data in the last period */
static void update_iface_led(struct iface_activity_tracker *trk) {
	struct net_stats stats;
	bool activity = false;

	if (trk->iface && net_mgmt(NET_REQUEST_STATS_GET_ALL, trk->iface, &stats, sizeof(stats)) == 0) {
		if (stats.bytes.sent != trk->last_tx || stats.bytes.received != trk->last_rx) {
			activity = true;
			trk->last_tx = stats.bytes.sent;
			trk->last_rx = stats.bytes.received;
		}
	}

	if (trk->led_ready) {
		gpio_pin_set_dt(&trk->led, activity ? 1 : 0);
	}
}

static void poll_net_activity_handler(struct k_work *work) {
	ARG_UNUSED(work);

	ARRAY_FOR_EACH_PTR (trackers, trk) {
		update_iface_led(trk);
	}

	k_work_reschedule(&net_poll_work, POLL_PERIOD);
}

void start_network_led_monitor(void) {
	ARRAY_FOR_EACH_PTR (trackers, trk) {
		trk->iface = trk->get_iface();
		if (!trk->iface) {
			LOG_WRN("%s interface not found", trk->name);
		}

		trk->led_ready = gpio_is_ready_dt(&trk->led) &&
						 gpio_pin_configure_dt(&trk->led, GPIO_OUTPUT_INACTIVE) == 0;
		if (!trk->led_ready) {
			LOG_ERR("%s LED not available", trk->name);
		}
	}

	k_work_schedule(&net_poll_work, K_NO_WAIT);
}

#endif /* CONFIG_USE_NETWORK_LED_TRACKER */
