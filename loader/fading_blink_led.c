/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifdef CONFIG_USE_DFU_FADING_BLINK

#include <zephyr/kernel.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(fading_blink_led);

#include "fading_blink_led.h"

static const struct pwm_dt_spec pwm_led = PWM_DT_SPEC_GET(DT_ALIAS(fade_led));

#define FADE_DELAY_MS 10
#define FADE_STEPS    50

static uint32_t fade_pulse;
static uint32_t fade_step;
static bool fade_increasing;

static void fade_led_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(fade_led_work, fade_led_work_handler);

static void fade_led_work_handler(struct k_work *work) {
	ARG_UNUSED(work);

	int ret = pwm_set_pulse_dt(&pwm_led, fade_pulse);
	if (ret < 0) {
		LOG_ERR("Error %d: failed to set pulse width", ret);
		return;
	}

	if (fade_increasing) {
		fade_pulse += fade_step;

		if (fade_pulse >= pwm_led.period) {
			fade_pulse = pwm_led.period;
			fade_increasing = false;
		}
	} else if (fade_pulse <= fade_step) {
		fade_pulse = 0;
		fade_increasing = true;
	} else {
		fade_pulse -= fade_step;
	}

	k_work_reschedule(&fade_led_work, K_MSEC(FADE_DELAY_MS));
}

void fading_blink_led_start(void) {
	if (!pwm_is_ready_dt(&pwm_led)) {
		LOG_ERR("Error: PWM device %s is not ready", pwm_led.dev->name);
		return;
	}

	fade_pulse = 0;
	fade_step = pwm_led.period / FADE_STEPS;
	fade_increasing = true;
	k_work_reschedule(&fade_led_work, K_NO_WAIT);
}

void fading_blink_led_stop(void) {
	struct k_work_sync sync;

	if (!pwm_is_ready_dt(&pwm_led)) {
		return;
	}

	k_work_cancel_delayable_sync(&fade_led_work, &sync);

	int ret = pwm_set_pulse_dt(&pwm_led, 0);
	if (ret < 0) {
		LOG_ERR("Error %d: failed to turn off LED", ret);
	}
}

#endif /* CONFIG_USE_DFU_FADING_BLINK */
