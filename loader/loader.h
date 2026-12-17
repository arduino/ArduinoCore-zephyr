/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

// Definitions that are used by the loader

#ifndef LOADER_H
#define LOADER_H

#if defined(CONFIG_SOC_SERIES_RP2040) || defined(CONFIG_SOC_FAMILY_MICROCHIP_PIC32CK_SG_GC) ||     \
	defined(CONFIG_SOC_SERIES_MPS2)
extern uint32_t SystemCoreClock;
#endif

#endif /* LOADER_H */
