/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include <rak/timer.h>
#include <rak/workqueue.h>

struct rak_timer {
	struct k_timer timer;
	struct k_work work;
	rak_timer_handler_t handler;
	void *data;
	atomic_t due;
	bool periodic;
};

static struct rak_timer timers[RAK_TIMER_COUNT];

static void timer_expired(struct k_timer *timer) {
	struct rak_timer *t = CONTAINER_OF(timer, struct rak_timer, timer);

	atomic_set(&t->due, 1);
	(void)rak_work_submit(&t->work);
}

static void timer_work(struct k_work *work) {
	struct rak_timer *t = CONTAINER_OF(work, struct rak_timer, work);

	if (atomic_clear(&t->due) != 0) {
		t->handler(t->data);
	}
}

static bool is_created(unsigned int id) {
	return id < ARRAY_SIZE(timers) && timers[id].handler != NULL;
}

static void stop(struct rak_timer *t) {
	k_timer_stop(&t->timer);
	/* Not k_work_cancel(): it refuses a new submit until a running handler ends */
	atomic_clear(&t->due);
}

int rak_timer_create(unsigned int id, rak_timer_handler_t handler, bool periodic) {
	if (id >= ARRAY_SIZE(timers) || handler == NULL) {
		return -EINVAL;
	}

	struct rak_timer *t = &timers[id];

	if (is_created(id)) {
		stop(t);
	} else {
		k_timer_init(&t->timer, timer_expired, NULL);
		k_work_init(&t->work, timer_work);
	}

	t->handler = handler;
	t->periodic = periodic;

	return 0;
}

int rak_timer_start(unsigned int id, uint32_t ms, void *data) {
	if (!is_created(id) || ms == 0) {
		return -EINVAL;
	}

	struct rak_timer *t = &timers[id];

	stop(t);
	t->data = data;
	k_timer_start(&t->timer, K_MSEC(ms), t->periodic ? K_MSEC(ms) : K_NO_WAIT);

	return 0;
}

int rak_timer_stop(unsigned int id) {
	if (!is_created(id)) {
		return -EINVAL;
	}

	stop(&timers[id]);

	return 0;
}

EXPORT_SYMBOL(rak_timer_create);
EXPORT_SYMBOL(rak_timer_start);
EXPORT_SYMBOL(rak_timer_stop);
