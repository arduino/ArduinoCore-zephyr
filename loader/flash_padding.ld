/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/devicetree.h>

#if defined(CONFIG_LINKER_LAST_SECTION_ID)
    #error "Padding failed: it requires CONFIG_LINKER_LAST_SECTION_ID=n!"
#endif

#if defined(CONFIG_LOADER_PADDING_ERASE_BLOCK)
    #if !DT_NODE_EXISTS(DT_NODELABEL(slot0_partition))
        #error "Padding failed: no 'slot0_partition' node defined in Devicetree!"
    #endif

    /* The flash node containing slot0_partition must have the erase-block-size property */
    #if !DT_NODE_HAS_PROP(DT_GPARENT(DT_NODELABEL(slot0_partition)), erase_block_size)
        #error "Padding failed: the flash node of slot0_partition is missing 'erase-block-size'!"
    #endif

    #define PADDING_DIM DT_PROP(DT_GPARENT(DT_NODELABEL(slot0_partition)), erase_block_size)

#elif defined(CONFIG_LOADER_PADDING_CUSTOM)
    #define PADDING_DIM CONFIG_LOADER_PADDING_CUSTOM_SIZE
#endif

/* Pad the final image to an exact multiple of PADDING_DIM.
 *
 * zephyr_linker_sources(SECTIONS SORT_KEY zzz_flash_padding ...) (see
 * loader/CMakeLists.txt) places this section last among all
 * SECTIONS-injected snippets, and CONFIG_LINKER_LAST_SECTION_ID=n guarantees
 * that Zephyr's own mandatory ".last_section", which always follows, stays
 * empty. That makes this section the true end of the image.
 *
 * BYTE(0xFF) forces the section to contain real data (PROGBITS); a section
 * made up solely of a location-counter advance would be emitted as NOBITS
 * and silently dropped from the final .bin/.hex. FILL(0xFF) then pads
 * everything up to the next PADDING_DIM boundary with 0xFF.
 *
 * As the byte is always emitted, the image always grows to the next boundary
 * above its size: if it already is a multiple of PADDING_DIM, a full block of
 * padding is added.
 */
SECTION_PROLOGUE(.flash_padding,,)
{
    FILL(0xFF);
    BYTE(0xFF);
    . = ALIGN(PADDING_DIM);
} GROUP_LINK_IN(ROMABLE_REGION)
