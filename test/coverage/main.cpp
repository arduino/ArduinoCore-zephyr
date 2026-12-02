/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

// Built as a Zephyr application, not a sketch, so that twister --coverage works

#include <cpputest_sketch.h>

#include <zephyr/logging/log.h>

// The loader registers this module for sketches; the core code logs to it
LOG_MODULE_REGISTER(sketch);
