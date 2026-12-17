# Copyright (c) Arduino s.r.l. and/or its affiliated companies
# Copyright (c) 2026 RAKwireless Technology Limited
# SPDX-License-Identifier: Apache-2.0

#set(DTC_OVERLAY_FILE ${BOARD}.overlay)

cmake_minimum_required(VERSION 3.20.0)

# get value of NORMALIZED_BOARD_TARGET early
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE} COMPONENTS basic_settings yaml boards)

set(DTC_OVERLAY_FILE ${CMAKE_CURRENT_LIST_DIR}/../variants/${NORMALIZED_BOARD_TARGET}/${NORMALIZED_BOARD_TARGET}.overlay)
set(EXTRA_CONF_FILE ${CMAKE_CURRENT_LIST_DIR}/../variants/${NORMALIZED_BOARD_TARGET}/${NORMALIZED_BOARD_TARGET}.conf)

# Add dts/bindings to DTS_ROOT for custom bindings
list(APPEND DTS_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

# Pad the loader image, as selected by CONFIG_LOADER_PADDING_*
if(NOT CONFIG_LOADER_PADDING_NONE)
    zephyr_linker_sources(SECTIONS SORT_KEY zzz_flash_padding flash_padding.ld)
endif()

project(app LANGUAGES C CXX)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/blobs)
add_subdirectory_ifdef(CONFIG_OTA ${CMAKE_CURRENT_SOURCE_DIR}/ota)
add_subdirectory_ifdef(CONFIG_ARCH_POSIX ${CMAKE_CURRENT_SOURCE_DIR}/native_sim/pinctrl)

# Memory region relocation based on Kconfig
# Relocate LLEXT heap if region specified
if(NOT "${CONFIG_LLEXT_HEAP_REGION}" STREQUAL "")
    zephyr_code_relocate(FILES ${ZEPHYR_BASE}/subsys/llext/llext_kheap.c
                         LOCATION ${CONFIG_LLEXT_HEAP_REGION}_BSS_NOINIT)
endif()

# Relocate main stack if region specified
if(NOT "${CONFIG_MAIN_STACK_REGION}" STREQUAL "")
    zephyr_code_relocate(FILES ${ZEPHYR_BASE}/kernel/init.c
                         LOCATION ${CONFIG_MAIN_STACK_REGION}_BSS_NOINIT)
endif()


# for USB device stack NEXT
target_sources_ifdef(CONFIG_USB_DEVICE_STACK_NEXT app PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../cores/arduino/usb_device_descriptor.c
)

FILE(GLOB app_sources *.c)
target_sources(app PRIVATE ${app_sources})

# MCUboot trailer API (bootutil_public.h), used by mcuboot_confirm.c in the swap modes.
if(CONFIG_MCUBOOT_IMG_MANAGER AND (CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_USING_OFFSET OR
   CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_USING_MOVE OR CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_SCRATCH))
    if(NOT TARGET MCUBOOT_BOOTUTIL)
        message(FATAL_ERROR "mcuboot_confirm.c needs the MCUboot bootutil library")
    endif()
    target_link_libraries(app PRIVATE MCUBOOT_BOOTUTIL)
endif()
target_compile_definitions(app PUBLIC _XOPEN_SOURCE=700)
target_compile_definitions(app PUBLIC _GNU_SOURCE)

if(CONFIG_ARCH_POSIX)
    # native_sim/board_irq.h includes ../common/irq/board_irq.h: export that
    # directory in the EDK too (it only exports the include directories)
    zephyr_include_directories(${ZEPHYR_BASE}/boards/native/common)
    zephyr_linker_sources(NOINIT native_sim/llext_heap_noinit.ld)
    target_sources(app PRIVATE native_sim/sketch_native_impl.c native_sim/gpio_log.c
        native_sim/adc_const.c native_sim/emul_i2c_regs.c native_sim/emul_m95m01.c
        native_sim/emul_atecc608.c native_sim/emul_gpio_irq.c native_sim/rtc_set.c)
    target_include_directories(app PRIVATE native_sim)
    target_sources(native_simulator INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/native_sim/sketch_native_host.c)
    target_compile_options(native_simulator INTERFACE
        -I${CMAKE_CURRENT_SOURCE_DIR}/native_sim)
endif()

target_link_libraries(app PUBLIC blobs)
target_link_libraries_ifdef(CONFIG_OTA app PUBLIC ota)
