/*
 * Copyright (c) 2022 Dhruva Gole
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "pure_analog_pins.h"

// TODO: correctly handle these legacy defines
#define MOSI    0
#define MISO    0
#define SCK     0
#define SS      0
#define SDA     0
#define SCL     0

/* A0/A1 have no gpio-map entries. Reserve IDs outside the digital pin range. */
#undef ZARD_ARDUINO_HEADER_R3_PIN_NAME_A_0
#undef ZARD_ARDUINO_HEADER_R3_PIN_NAME_A_1
#define FRDM_ANALOG_ONLY_PIN(n) (NUM_OF_DIGITAL_PINS + (n))
#define ZARD_ARDUINO_HEADER_R3_PIN_NAME_A_0 FRDM_ANALOG_ONLY_PIN(0)
#define ZARD_ARDUINO_HEADER_R3_PIN_NAME_A_1 FRDM_ANALOG_ONLY_PIN(1)

#define ZARD_PWM_PERIOD_NS PWM_HZ(500)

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
