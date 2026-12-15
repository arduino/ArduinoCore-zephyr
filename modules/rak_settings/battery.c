/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/adc/voltage_divider.h>
#include <zephyr/kernel.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/sys/util.h>

#include <rak/battery.h>

#if DT_NODE_EXISTS(DT_NODELABEL(rak_vbatt))

#define ADC_BUSY_RETRIES 100

static const struct voltage_divider_dt_spec vbatt =
	VOLTAGE_DIVIDER_DT_SPEC_GET(DT_NODELABEL(rak_vbatt));

int rak_battery_get_mv(void) {
	int16_t raw = 0;
	struct adc_sequence sequence = {
		.buffer = &raw,
		.buffer_size = sizeof(raw),
	};

	if (!adc_is_ready_dt(&vbatt.port)) {
		return -ENODEV;
	}

	/* Every time: analogRead() on the same pin sets the channel up again */
	int rc = adc_channel_setup_dt(&vbatt.port);

	/* Busy for about 50 us while another thread is in analogRead() */
	for (int i = 0; rc == -EBUSY && i < ADC_BUSY_RETRIES; i++) {
		k_busy_wait(10);
		rc = adc_channel_setup_dt(&vbatt.port);
	}

	if (rc != 0) {
		return rc;
	}

	(void)adc_sequence_init_dt(&vbatt.port, &sequence);

	rc = adc_read_dt(&vbatt.port, &sequence);
	if (rc != 0) {
		return rc;
	}

	/* Noise makes a pin at 0 V read slightly negative */
	int32_t mv = MAX(raw, 0);

	rc = adc_raw_to_millivolts_dt(&vbatt.port, &mv);
	if (rc != 0) {
		return rc;
	}

	rc = voltage_divider_scale_dt(&vbatt, &mv);

	return rc != 0 ? rc : mv;
}

#else

int rak_battery_get_mv(void) {
	return -ENOTSUP;
}

#endif

EXPORT_SYMBOL(rak_battery_get_mv);
