/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#ifdef CONFIG_USE_DFU_FADING_BLINK

void fading_blink_led_start(void);
void fading_blink_led_stop(void);

#else

static inline void fading_blink_led_start(void) {
}

static inline void fading_blink_led_stop(void) {
}

#endif
