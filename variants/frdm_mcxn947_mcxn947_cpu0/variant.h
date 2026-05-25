/*
 * Copyright (c) 2022 Dhruva Gole
 *
 * SPDX-License-Identifier: Apache-2.0
 */

// TODO: correctly handle these legacy defines
#define MOSI    0
#define MISO    0
#define SCK     0
#define SS      0
#define SDA     0
#define SCL     0

#ifdef ZARD_GLOBAL_GPIO_OFFSET
/*
 * SW2 and SW3 would better describe these on-board buttons.
 * Keep the D16 and D17 names for compatibility with existing sketches.
 */
#define D16 (ZARD_GLOBAL_GPIO_OFFSET(DT_GPIO_CTLR(DT_ALIAS(sw0), gpios)) + \
             DT_GPIO_PIN(DT_ALIAS(sw0), gpios))
#define D17 (ZARD_GLOBAL_GPIO_OFFSET(DT_GPIO_CTLR(DT_ALIAS(sw1), gpios)) + \
             DT_GPIO_PIN(DT_ALIAS(sw1), gpios))
#endif
