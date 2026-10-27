/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>

/* Returns true (and clears the request) if the sketch asked for DFU mode */
bool check_dfu_mode_requested(void);

/* Blocking: serves DFU updates until one is applied, then reboots */
void wait_for_dfu_update(void);
