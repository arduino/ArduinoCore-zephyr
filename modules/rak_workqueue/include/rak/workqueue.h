/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __RAK_WORKQUEUE_H__
#define __RAK_WORKQUEUE_H__

#include <zephyr/kernel.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Use the functions below instead. */
extern struct k_work_q rak_work_queue;

/** See k_work_submit(). */
static inline int rak_work_submit(struct k_work *work) {
	return k_work_submit_to_queue(&rak_work_queue, work);
}

/** See k_work_schedule(). */
static inline int rak_work_schedule(struct k_work_delayable *dwork, k_timeout_t delay) {
	return k_work_schedule_for_queue(&rak_work_queue, dwork, delay);
}

/** See k_work_reschedule(). */
static inline int rak_work_reschedule(struct k_work_delayable *dwork, k_timeout_t delay) {
	return k_work_reschedule_for_queue(&rak_work_queue, dwork, delay);
}

#ifdef __cplusplus
}
#endif

#endif /* __RAK_WORKQUEUE_H__ */
