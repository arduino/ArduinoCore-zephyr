# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

# get value of NORMALIZED_BOARD_TARGET early
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE} COMPONENTS basic_settings yaml boards shields)

# The shields' devicetree is needed, as the variant overlay refers to it, but
# not their Kconfig fragments: they set up drivers the burner does not use.
set(shield_conf_files)

# Same devicetree as the loader, so the updater is linked where the loader lives
set(DTC_OVERLAY_FILE ${CMAKE_CURRENT_LIST_DIR}/../variants/${NORMALIZED_BOARD_TARGET}/${NORMALIZED_BOARD_TARGET}.overlay)
list(APPEND DTS_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)

# USB identity of the loader: the variant's CONFIG_USB_DEVICE_* settings, as
# CONFIG_BURNER_USB_* (no dependencies, so burners without USB are unaffected),
# which the burner's USB port uses (see Kconfig)
set(variant_conf ${CMAKE_CURRENT_LIST_DIR}/../variants/${NORMALIZED_BOARD_TARGET}/${NORMALIZED_BOARD_TARGET}.conf)
if(EXISTS ${variant_conf})
  # reconfigure when the variant's settings change
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${variant_conf})
  file(STRINGS ${variant_conf} usb_identity
       REGEX "^CONFIG_USB_DEVICE_(VID|PID|MANUFACTURER|PRODUCT)=")
  if(usb_identity)
    list(TRANSFORM usb_identity REPLACE "^CONFIG_USB_DEVICE_" "CONFIG_BURNER_USB_")
    list(JOIN usb_identity "\n" usb_identity)
    file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/usb_identity.conf
         CONTENT "${usb_identity}\n" @ONLY)
    list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_BINARY_DIR}/usb_identity.conf)
  endif()
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(burner LANGUAGES C)

# custom pinctrl state used by the variant overlays, see the core CMakeLists.txt
zephyr_compile_options(-DPINCTRL_STATE_ARDUINO=PINCTRL_STATE_PRIV_START)

# The bootloader image: the MCUboot image built by sysbuild (before the
# burner, see loader/sysbuild.cmake), if any, or else the prebuilt
# firmwares/<variant>/bootloader.hex.
zephyr_get(BOOTLOADER_MCUBOOT_DIR SYSBUILD LOCAL)
if(BOOTLOADER_MCUBOOT_DIR)
	set(BOOTLOADER_HEX ${BOOTLOADER_MCUBOOT_DIR}/zephyr/zephyr.hex)
else()
	set(BOOTLOADER_HEX ${CMAKE_CURRENT_LIST_DIR}/../firmwares/${NORMALIZED_BOARD_TARGET}/bootloader.hex)
	if(NOT EXISTS ${BOOTLOADER_HEX})
		message(FATAL_ERROR "No bootloader image for ${NORMALIZED_BOARD_TARGET}: ${BOOTLOADER_HEX}")
	endif()
endif()

dt_nodelabel(boot_partition NODELABEL boot_partition REQUIRED)
dt_reg_size(boot_partition_size PATH ${boot_partition})

set(bootloader_bin ${ZEPHYR_BINARY_DIR}/bootloader.bin)
set(gen_dir ${ZEPHYR_BINARY_DIR}/include/generated)

add_custom_command(
	OUTPUT ${bootloader_bin}
	COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/scripts/hex2bin.py
		${BOOTLOADER_HEX} ${bootloader_bin} ${boot_partition_size}
	DEPENDS ${BOOTLOADER_HEX} ${CMAKE_CURRENT_LIST_DIR}/scripts/hex2bin.py
)
generate_inc_file_for_target(app ${bootloader_bin} ${gen_dir}/bootloader.bin.inc)

target_sources(app PRIVATE src/main.c)

# MCUboot in swap-using-offset mode expects the update one sector into the
# secondary slot, while its USB DFU writes from the start of the slot: also
# write a DFU copy of the signed burner, starting with one erased sector.
if(CONFIG_BOOTLOADER_MCUBOOT AND CONFIG_MCUBOOT_BOOTLOADER_MODE_SWAP_USING_OFFSET)
	dt_nodelabel(slot1_partition NODELABEL slot1_partition REQUIRED)
	dt_reg_size(slot1_size PATH ${slot1_partition})
	# the partition's grandparent is the flash device
	get_filename_component(slot1_flash ${slot1_partition} DIRECTORY)
	get_filename_component(slot1_flash ${slot1_flash} DIRECTORY)
	dt_prop(slot1_erase_size PATH ${slot1_flash} PROPERTY erase-block-size REQUIRED)

	set(signed_bin ${ZEPHYR_BINARY_DIR}/${KERNEL_NAME}.signed.bin)
	set(dfu_bin ${ZEPHYR_BINARY_DIR}/${KERNEL_NAME}.signed.dfu.bin)
	add_custom_command(
		OUTPUT ${dfu_bin}
		COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/scripts/dfu_pad.py
			${signed_bin} ${dfu_bin} ${slot1_erase_size} ${slot1_size}
		DEPENDS zephyr_final ${CMAKE_CURRENT_LIST_DIR}/scripts/dfu_pad.py
		VERBATIM
	)
	add_custom_target(burner_dfu ALL DEPENDS ${dfu_bin})
endif()
