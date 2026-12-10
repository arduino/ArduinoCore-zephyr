/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>

/* True between ota_write_begin() and ota_write_end(): the staged file is incomplete. */
bool ota_write_pending(void);

#if defined(CONFIG_SOC_SERIES_STM32H7X)
/* Clear the bootloader request set by ota_loader_ready(). */
void ota_loader_unready(void);
#endif
