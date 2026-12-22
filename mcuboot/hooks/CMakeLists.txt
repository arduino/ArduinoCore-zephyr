# Copyright (c) Arduino s.r.l. and/or its affiliated companies
# SPDX-License-Identifier: Apache-2.0

# Built into MCUboot only (loader/sysbuild.cmake), for the hooks the
# board's MCUboot configuration (mcuboot/boards/) turns on.
if(CONFIG_BOOT_IMAGE_ACCESS_HOOKS OR CONFIG_ARDUINO_MCUBOOT_DFU_BOOT_MODE OR
   CONFIG_ARDUINO_MCUBOOT_DOUBLE_TAP OR
   CONFIG_USB_DFU_WINUSB_MSOS2 OR CONFIG_SOC_FAMILY_MICROCHIP_PIC32CK_SG_GC OR
   CONFIG_BINDESC_DEFINE)
  zephyr_library()
  zephyr_library_sources_ifdef(CONFIG_BOOT_IMAGE_ACCESS_HOOKS boot_hooks.c)
  zephyr_library_sources_ifdef(CONFIG_ARDUINO_MCUBOOT_DFU_BOOT_MODE dfu_boot_mode.c)
  zephyr_library_sources_ifdef(CONFIG_ARDUINO_MCUBOOT_DOUBLE_TAP double_tap.c)
  zephyr_library_sources_ifdef(CONFIG_USB_DFU_WINUSB_MSOS2 dfu_msosv2.c)
  if(CONFIG_BINDESC_DEFINE)
    # The version is the v<major>.<minor>.<patch>-arduino<N> tag pinned in
    # west.yml, as one number 0xMMmmppNN (BOOTLOADER_VERSION() in bootloader_info.h).
    set(arduino_west_yml ${CMAKE_CURRENT_LIST_DIR}/../../west.yml)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${arduino_west_yml})
    file(READ ${arduino_west_yml} arduino_west)
    if(NOT arduino_west MATCHES
       "name: mcuboot[^-]*revision: v([0-9]+)\\.([0-9]+)\\.([0-9]+)-arduino([0-9]+)\n")
      message(FATAL_ERROR "${arduino_west_yml} must pin MCUboot to a "
        "v<major>.<minor>.<patch>-arduino<N> tag: it is the MCUboot version")
    endif()
    set(arduino_version_code 0)
    foreach(field 1 2 3 4)
      if(CMAKE_MATCH_${field} GREATER 255)
        message(FATAL_ERROR "MCUboot tag in ${arduino_west_yml}: numbers above 255")
      endif()
      math(EXPR arduino_version_code "(${arduino_version_code} << 8) | ${CMAKE_MATCH_${field}}"
        OUTPUT_FORMAT HEXADECIMAL)
    endforeach()
    zephyr_library_compile_definitions(ARDUINO_MCUBOOT_VERSION=${arduino_version_code})
    zephyr_library_sources(bindesc_version.c)
  endif()
  # Same instruction cache setup as the loader.
  zephyr_library_sources_ifdef(CONFIG_SOC_FAMILY_MICROCHIP_PIC32CK_SG_GC ../../loader/cmcc_icache.c)
  zephyr_library_link_libraries(MCUBOOT_BOOTUTIL)
endif()
