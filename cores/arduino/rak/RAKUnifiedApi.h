/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKUnifiedApi.h
 * @brief The RUI @c api object.
 */

#ifndef __RAK_UNIFIED_API_H__
#define __RAK_UNIFIED_API_H__

#include <rak/RAKSystem.h>

namespace rak {

/**
 * @brief Root of the RUI API, reached as @c api.
 */
class RAKUnifiedApi {
public:
	RAKSystem system; /**< System functions, reached as @c api.system. */
};

/**
 * @brief The RUI API object
 */
extern RAKUnifiedApi api;

} // namespace rak

#endif /* __RAK_UNIFIED_API_H__ */
