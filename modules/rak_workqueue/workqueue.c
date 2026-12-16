/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include <rak/workqueue.h>

static K_KERNEL_STACK_DEFINE(rak_work_queue_stack, CONFIG_RAK_WORKQUEUE_STACK_SIZE);

struct k_work_q rak_work_queue;

static int rak_work_queue_init(void) {
	const struct k_work_queue_config config = {
		.name = "rakworkq",
		.no_yield = IS_ENABLED(CONFIG_RAK_WORKQUEUE_NO_YIELD),
	};

	k_work_queue_start(&rak_work_queue, rak_work_queue_stack,
					   K_KERNEL_STACK_SIZEOF(rak_work_queue_stack), CONFIG_RAK_WORKQUEUE_PRIORITY,
					   &config);

	return 0;
}

SYS_INIT(rak_work_queue_init, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);
