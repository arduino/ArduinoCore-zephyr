/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKSystemInfo.h
 * @brief Version strings the loader provides, exported to sketches.
 *
 * The functions are defined in modules/rak_settings. Each returns a static
 * string, empty if the loader cannot tell.
 */

#ifndef __RAK_SYSTEM_INFO_H__
#define __RAK_SYSTEM_INFO_H__

#ifdef __cplusplus
extern "C" {
#endif

/** The loader's build version, for example "1.1.1-0.wip.261202t0832z+g75e0dfc3". */
const char *rak_system_build_version(void);

/** The loader's build time in UTC, for example "20261202-083215". */
const char *rak_system_build_time(void);

/** The LoRaWAN stack version, for example "LoRaWAN 1.0.4 (LBM 4.9.0)". */
const char *rak_system_lorawan_version(void);

#ifdef __cplusplus
}
#endif

#endif /* __RAK_SYSTEM_INFO_H__ */
