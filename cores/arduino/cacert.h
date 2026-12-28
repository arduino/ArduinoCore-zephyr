/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#if CONFIG_ARDUINO_CACERT_LOCATION_LOADER

#ifdef __cplusplus
extern "C" {
#endif

extern const unsigned char global_cacert[];
extern const unsigned int global_cacert_len;

#ifdef __cplusplus
}
#endif

#endif
