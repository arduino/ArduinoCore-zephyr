/*
 * Copyright (c) 2022 Dhruva Gole
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "pure_analog_pins.h"

// SPI2 and I2C3 (primary SPI/Wire) pins; indices match digital-pin-gpios
#define MOSI        D8  /* PC_3 */
#define MISO        D10 /* PC_2 */
#define SCK         D9  /* PI_1 */
#define SS          D7  /* PI_0 */
#define SDA         D11 /* PH_8 */
#define SCL         D12 /* PH_7 */

// RGB LED (indices match digital-pin-gpios; LED_BUILTIN is auto-defined to LEDG)
#define LEDR        D23 /* PK_5 */
#define LEDG        D24 /* PK_6 */
#define LEDB        D25 /* PK_7 */

#define SE05X_ENABLE_GPIO (26u)

// Portenta Vision Shield LoRa (Murata CMWX1ZZABZ modem, used by MKRWAN)
#define SerialLoRa    Serial3 /* uart8: PJ_8 TX, PJ_9 RX */
#define LORA_BOOT0    D3      /* PG_7 */
#define LORA_RESET    D4      /* PC_7 */
#define LORA_IRQ_DUMB D2      /* PJ_11 */
