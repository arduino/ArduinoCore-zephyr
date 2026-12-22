/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#define LEDR        D34
#define LEDG        D35
#define LEDB        D36

#define SE05X_ENABLE_GPIO (92u)

// Portenta Vision Shield LoRa (Murata CMWX1ZZABZ modem, used by MKRWAN)
#define SerialLoRa    Serial3 /* uart6: P506 TX, P304 RX */
#define LORA_RESET    D2      /* P111 */
#define LORA_BOOT0    D3      /* P303 */
#define LORA_IRQ_DUMB D4      /* P401 */
