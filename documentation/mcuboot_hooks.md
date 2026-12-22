# MCUboot hooks

Arduino-specific MCUboot behaviour lives in the core, in `mcuboot/hooks/`, built into an
unmodified upstream MCUboot as an extra Zephyr module. MCUboot itself is pinned in `west.yml`
(Arduino tag `v2.5.1-arduinoN`: upstream + simulator support, no boot-path changes).

Related: [MCUboot update flows](mcuboot_update_flows.md),
[MCUboot simulator](native_sim.md#6-mcuboot-simulator).

## Build integration

```mermaid
flowchart LR
  V["variant sysbuild.conf<br/>SB_CONFIG_BOOTLOADER_MCUBOOT=y"] --> SB["loader/sysbuild.cmake"]
  SB -- "mcuboot_APPLICATION_CONFIG_DIR" --> CFG["mcuboot/prj.conf<br/>+ mcuboot/boards/&lt;board&gt;.conf/.overlay"]
  SB -- "mcuboot_EXTRA_ZEPHYR_MODULES" --> MOD["mcuboot/hooks/<br/>zephyr/module.yml"]
  CFG --> MB["MCUboot image"]
  MOD --> MB
```

- `zephyr/module.yml` registers the directory as module `arduino_mcuboot_hooks` (CMake + Kconfig).
- `CMakeLists.txt` builds a library only when a hook is enabled, linked against
  `MCUBOOT_BOOTUTIL`. The module is never part of the loader image.

## Files and options

| File | Enabled by | Hook points | Purpose |
|---|---|---|---|
| `boot_hooks.c` | `CONFIG_BOOT_IMAGE_ACCESS_HOOKS` (MCUboot) | `boot_image_check_hook()` + required no-op stubs | permanent request → overwrite, test → swap |
| `dfu_boot_mode.c` | `CONFIG_ARDUINO_MCUBOOT_DFU_BOOT_MODE` | `boot_go_hook()`, `mcuboot_status_change()` | USB DFU on boot mode request, DFU on no image, failed-revert confirm, fade LED |
| `double_tap.c` | `CONFIG_ARDUINO_MCUBOOT_DOUBLE_TAP` | `SYS_INIT` (PRE_KERNEL_1 + APPLICATION) | second RESET press within 500 ms → USB DFU or serial recovery |
| `dfu_msosv2.c` | `CONFIG_USB_DFU_WINUSB_MSOS2` | `SYS_INIT` (APPLICATION) | Microsoft OS 2.0 descriptors: WinUSB driverless on Windows |

| Kconfig (MCUboot image) | Depends on / selects | Notes |
|---|---|---|
| `ARDUINO_MCUBOOT_DFU_BOOT_MODE` | `BOOT_USB_DFU`, `RETENTION_BOOT_MODE`; selects `BOOT_GO_HOOKS`, `MCUBOOT_ACTION_HOOKS`, `BOOT_USB_DFU_PERMANENT_DOWNLOAD`, `REBOOT` | downloads are always permanent |
| `ARDUINO_MCUBOOT_DOUBLE_TAP` | DFU boot mode or `BOOT_SERIAL_BOOT_MODE` + DT node `double_tap_ret` | |
| `ARDUINO_MCUBOOT_DOUBLE_TAP_INIT_PRIORITY` | default 1 | must be `> CONFIG_RETAINED_MEM_INIT_PRIORITY` (build assert) |
| `ARDUINO_MCUBOOT_DFU_FADE_LED` | DT alias `mcuboot-fade-led0`; selects `PWM` | |

Devicetree requirements: `zephyr,boot-mode` chosen retention area (shared with the loader),
`double_tap_ret` (4 bytes, in the same retained-RAM device) for the double tap,
`mcuboot-fade-led0` (PWM LED) for the fade.

## `boot_hooks.c`: update policy

```c
fih_ret boot_image_check_hook(int img_index, int slot) {
	if (slot == BOOT_SLOT_PRIMARY && permanent_update_pending(img_index))
		FIH_RET(FIH_FAILURE);          /* slot0 "invalid" → bootstrap copy */
	FIH_RET(FIH_BOOT_HOOK_REGULAR);
}
```

`permanent_update_pending()` reads the slot1 swap state: magic GOOD, `image_ok` SET and
`swap_type == BOOT_SWAP_TYPE_PERM`. The swap-type check keeps swap-move's revert marker (magic +
`image_ok`, no type) a revert. Requires `CONFIG_BOOT_BOOTSTRAP=y` in a swap mode; mechanism and
safety argument in [MCUboot update flows](mcuboot_update_flows.md#bootstrap-and-swap-in-one-build).

The other image access hooks (`boot_read_image_header_hook`, `boot_perform_update_hook`,
`boot_copy_region_pre_hook`/`_post_hook`, `boot_read_swap_state_primary_slot_hook`) are mandatory
with `BOOT_IMAGE_ACCESS_HOOKS` and return "regular".

## `dfu_boot_mode.c`: DFU entry and recovery

| Hook | Behaviour |
|---|---|
| `boot_go_hook()` | if boot mode is `BOOT_MODE_TYPE_BOOTLOADER`: clear it; if a swap is in progress (`boot_check_for_updates()`) skip DFU; else start USB DFU and `boot_usb_dfu_wait(K_FOREVER)` (upstream loop feeds the watchdog). Then, if boot mode is the loader's `LOADER_DFU_BOOT_MODE` (120), slot0 is in a trial and no swap is pending: `boot_set_confirmed()`, so the loader's USB upload is not preceded by a revert swap (the boot mode is left for the loader). `boot_go()` then installs the download in the same boot. |
| `mcuboot_status_change(NO_BOOTABLE_IMAGE_FOUND)` | set boot mode `BOOTLOADER`, warm reboot → DFU (upstream would panic after DFU) |
| `mcuboot_status_change(BOOTABLE_IMAGE_FOUND)` | if slot0 was in a trial (`copy_done` SET, `image_ok` UNSET, no new test swap) and is still in it after `boot_go()`, the revert failed (slot1 overwritten): `boot_set_confirmed()` |

Other boot mode values are left for the loader.

## `double_tap.c`: double tap

```mermaid
sequenceDiagram
  participant R as RESET
  participant P as PRE_KERNEL_1 (prio 1)
  participant A as APPLICATION init
  R->>P: reset #1
  P->>P: cookie ≠ "DTAP" → write "DTAP"
  P->>A: 
  A->>A: pin reset? wait 500 ms, clear cookie
  R->>P: reset #2 (inside 500 ms)
  P->>P: cookie == "DTAP" → tapped, clear
  P->>A: 
  A->>A: bootmode_set(BOOTLOADER) → boot_go_hook() opens DFU
```

- Armed right after the retained-RAM driver, before clock bring-up (which can take hundreds of ms):
  set `CONFIG_RETAINED_MEM_INIT_PRIORITY=0`. Boards whose retained RAM comes up later (backup SRAM
  at 95) set the hook priority to the next value (96).
- Window opened only on a button reset. PIC32CK: `RSTC_RCAUSE.EXT` (no hwinfo RSTC node). Others:
  hwinfo `RESET_PIN` without software/watchdog/POR/brownout/low-power bits, then
  `hwinfo_clear_reset_cause()` (STM32 sets PIN on every reset and accumulates flags).
- Software and watchdog resets (uploads, OTA, trial-window revert) never wait 500 ms, and never
  count as the second tap.

## Enabling on a new board

1. Variant `sysbuild.conf`: `SB_CONFIG_BOOTLOADER_MCUBOOT=y`, a swap mode, signature type,
   optional `SB_CONFIG_BOOT_WATCHDOG_TIMEOUT_MS`.
2. `mcuboot/boards/<board>.conf`:

   ```ini
   CONFIG_BOOT_BOOTSTRAP=y
   CONFIG_BOOT_IMAGE_ACCESS_HOOKS=y
   CONFIG_BOOT_USB_DFU_VID=0x2341
   CONFIG_BOOT_USB_DFU_PID=<bootloader PID>
   CONFIG_RETAINED_MEM_INIT_PRIORITY=0
   CONFIG_ARDUINO_MCUBOOT_DOUBLE_TAP=y
   CONFIG_ARDUINO_MCUBOOT_DFU_FADE_LED=y      # optional
   CONFIG_USB_DFU_WINUSB_MSOS2=y             # optional
   ```

   `ARDUINO_MCUBOOT_DFU_BOOT_MODE` comes from `mcuboot/prj.conf`.
3. Devicetree (board or `mcuboot/boards/<board>.overlay`): `zephyr,boot-mode`, `double_tap_ret`,
   `mcuboot-fade-led0`.
4. Check the reset-cause path of `reset_by_button()` for the SoC; add a SoC branch if hwinfo
   lacks the reset cause.

## Changing a hook

- MCUboot hook signatures follow the pinned MCUboot; a new mandatory hook (e.g.
  `boot_copy_region_pre_hook`) breaks the build until stubbed here.
- The hooks also compile in the MCUboot simulator against Zephyr stand-ins. A new Zephyr API in a
  hook needs a stand-in in the Arduino MCUboot fork (`sim/mcuboot-sys/csupport/arduino_zephyr/`),
  a new fork tag and a `west.yml` bump. See [MCUboot simulator](native_sim.md#6-mcuboot-simulator).
- Run `tests/mcuboot/run_sim.sh` locally before pushing.
