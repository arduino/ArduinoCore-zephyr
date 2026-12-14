# MCUboot update flows

How a board booted by MCUboot gets a new image: USB uploads overwrite, OTA updates are swapped and
can be reverted, from one MCUboot build. Reference board: Nano XL Link (swap-using-offset,
1 MiB slots, 4 KiB sectors, 16 s MCUboot watchdog).

Related: [MCUboot hooks](mcuboot_hooks.md), [MCUboot simulators](mcuboot_simulator.md),
[Burn Bootloader](burn_bootloader.md).

## Components

| Component | Source | Role |
|---|---|---|
| MCUboot | upstream (`west.yml` pin) | validates slot1, installs it into slot0, boots slot0 |
| MCUboot hooks | `loader/mcuboot_hooks/` | update policy, USB DFU on boot mode, double tap |
| Loader USB DFU | `loader/dfu_flash_updates.c` | USB uploads into slot1 + permanent request |
| OTA backend | `loader/ota/ota_mcuboot.c` | `ota_write()` into slot1 + test request |
| Trial window | `loader/watchdog_feed_thread.c` | reboots an unconfirmed test image after `CONFIG_LOADER_TRIAL_WINDOW_MS` |
| Confirm fixup | `loader/mcuboot_confirm.c` | confirms an image MCUboot cannot revert |

Every update is staged in slot1 and installed by MCUboot on the next boot. The request type
written in the slot1 trailer selects how:

| Request | Written by | `image_ok` in slot1 | MCUboot action | Revertable |
|---|---|---|---|---|
| `PERMANENT` | loader USB DFU, MCUboot USB DFU (`BOOT_USB_DFU_PERMANENT_DOWNLOAD`) | set | **overwrite** slot0 (bootstrap copy) | no |
| `TEST` | OTA (`ota_sketch_ready()` / `ota_loader_ready()`) | unset | **swap** slot0 ↔ slot1 | yes, until confirmed |

## Bootstrap and swap in one build

MCUboot documents the upgrade strategy as a build-time choice: *"The bootloader supports either
swap- or overwrite-based image upgrades, but must be configured at build time to choose one of
these two strategies"* (`docs/design.md`, *Image slots*). `CONFIG_BOOT_BOOTSTRAP` is documented
only as initializing an erased primary slot. Read literally, a swap build never overwrites.

The code allows more. With `MCUBOOT_BOOTSTRAP` in a swap build, `boot_perform_update()`
(`boot/bootutil/src/loader.c`) picks the strategy **per update, at runtime**:

```c
#elif defined(MCUBOOT_BOOTSTRAP)
    FIH_CALL(boot_validate_slot, fih_rc, state, BOOT_SLOT_PRIMARY, bs, 0);
    if (boot_check_header_erased(state, BOOT_SLOT_PRIMARY) || FIH_NOT_EQ(fih_rc, FIH_SUCCESS)) {
        rc = boot_copy_image(state, bs);   /* overwrite */
    } else {
        rc = boot_swap_image(state, bs);   /* swap */
    }
```

`boot_validate_slot()` calls `boot_image_check_hook()` (`CONFIG_BOOT_IMAGE_ACCESS_HOOKS`). The
core's hook (`loader/mcuboot_hooks/boot_hooks.c`) reports slot0 as invalid while slot1 carries a
permanent request, so MCUboot takes the copy branch. No MCUboot source is patched.

```mermaid
flowchart TD
  P["boot_perform_update()"] --> V["boot_validate_slot(PRIMARY)<br/>→ boot_image_check_hook()"]
  V --> H{"slot1 trailer:<br/>magic GOOD, image_ok SET,<br/>swap_type PERM?"}
  H -- yes --> F["hook: FIH_FAILURE<br/>(slot0 'invalid')"] --> C["boot_copy_image()<br/>overwrite slot0"]
  H -- no --> R["regular check"] --> OK{"slot0 valid?"}
  OK -- yes --> S["boot_swap_image()<br/>swap, revertable"]
  OK -- "no / erased" --> C
```

Why it is safe:

- **Slot1 is validated first.** The secondary image's hash and signature are checked before
  `boot_perform_update()`; a bad upload is erased with its trailer, the hook stops matching, and
  slot0 boots unchanged. The hook only lies about slot0, never about slot1.
- **The copy clears the condition.** `boot_copy_image()` writes the slot0 trailer (`image_ok`,
  `copy_done`) and erases the slot1 trailer at the end. Next boot: no request, slot0 is checked
  normally.
- **Interrupted copy resumes.** Power loss mid-copy leaves the request in slot1: the next boot
  copies again from the start. Swap-using-offset: `boot_copy_image()` handles the one-sector
  offset of the secondary image (`swap_offset.c`, under `MCUBOOT_BOOTSTRAP`).
- **Reverts are not mistaken for permanent requests.** swap-move starts a revert by writing magic
  and `image_ok` in slot1 (`fixup_revert()`) without a swap type. The hook requires
  `swap_type == BOOT_SWAP_TYPE_PERM`, which only `boot_set_pending()` writes.
- **Torn trailer.** A copy interrupted between its last trailer writes leaves slot0 with magic but
  neither `image_ok` nor `copy_done`: MCUboot boots it for good but it reads as unconfirmed.
  `mcuboot_confirm.c` confirms it at `APPLICATION` init (no `copy_done` → not revertable).
  Upstream fix of the write order: mcu-tools/mcuboot#2976.

Cost: +616 B of MCUboot on the XL Link. Gain: a USB upload copies once (≈5 s from end of download
to loader running) instead of a three-way swap.

Configuration (`mcuboot/boards/<board>.conf` + variant `sysbuild.conf`):

```
SB_CONFIG_MCUBOOT_MODE_SWAP_USING_OFFSET=y   # or swap-using-move / swap-scratch
CONFIG_BOOT_BOOTSTRAP=y
CONFIG_BOOT_IMAGE_ACCESS_HOOKS=y
CONFIG_BOOT_USB_DFU_PERMANENT_DOWNLOAD=y     # MCUboot's own DFU writes PERMANENT
```

## Entry points

| Trigger | Mechanism | Ends in |
|---|---|---|
| Upload with a serial port (`dfu-util -e`, or 1200-bps touch) | DFU DETACH / 1200 bps → boot mode `LOADER_DFU_BOOT_MODE` (120), reset | loader USB DFU (PID `0x007E`) |
| Upload without a port (`pid=none`) | — | MCUboot USB DFU (PID `0x017E`), board already in it |
| Double tap of RESET (pin reset only) | `double_tap.c` → boot mode `BOOTLOADER` | MCUboot USB DFU, no timeout |
| No bootable image in slot0 | `mcuboot_status_change()` → boot mode `BOOTLOADER`, warm reboot | MCUboot USB DFU |
| Invalid sketch header (`CONFIG_WAIT_FOR_DFU_IF_SKETCH_IS_NOT_VALID`) | — | loader USB DFU |
| Sketch calls `ota_sketch_ready()` + `ota_sketch_start()` | test request, cold reboot | MCUboot swap |

## Boot decision (every reset)

```mermaid
flowchart TD
  RST(["reset"]) --> DT{"double tap?<br/>(pin reset, cookie in double_tap_ret)"}
  DT -- "2nd tap < 500 ms" --> SETBM["boot mode = BOOTLOADER"] --> BGH
  DT -- no --> BGH{"boot_go_hook():<br/>boot mode BOOTLOADER?<br/>(read + cleared)"}
  BGH -- yes --> UPD{"swap in progress?"}
  UPD -- yes --> GO
  UPD -- no --> MDFU["MCUboot USB DFU<br/>forever, watchdog fed"] --> GO
  BGH -- no --> GO
  GO{"slot1 request?"}
  GO -- PERMANENT --> BS["hook → bootstrap copy<br/>slot1 trailer erased"]
  GO -- TEST --> SW["swap slot0 ↔ slot1<br/>copy_done set"]
  GO -- REVERT --> RV["swap back"]
  GO -- none --> VAL
  BS --> VAL{"slot0 hash + signature?"}
  SW --> VAL
  RV --> VAL
  VAL -- bad --> NOB["boot mode = BOOTLOADER,<br/>warm reboot"] --> RST
  VAL -- ok --> LDR(["jump to loader"])
```

## USB upload (permanent)

```mermaid
sequenceDiagram
  participant H as Host (dfu-util)
  participant S as Sketch / loader
  participant M as MCUboot
  H->>S: DFU DETACH (or 1200 bps)
  S->>S: boot mode 120, reset
  M->>S: no request, boot slot0
  S->>S: boot mode 120 → loader USB DFU
  H->>S: download (alt 0 complete image, alt 1 sketch)
  S->>S: write slot1 (+1 sector, swap-offset)<br/>boot_request_upgrade(PERMANENT), reboot
  M->>M: hook → copy slot1 over slot0
  M->>S: boot new image (confirmed)
```

DFU alternates of the loader:

| Alt | Payload | Writes |
|---|---|---|
| 0 `complete_image` | loader + sketch, signed | whole image into slot1. Used when the loader version differs. |
| 1 `sketch` | same file | header + sketch; the loader range is skipped when the slot0 and slot1 SHA-256 TLVs match (slot1 already holds the running loader), else written from the stream |

The upload file is `<sketch>.ino.signed.dfu.bin`: the signed image after one erased sector, so
MCUboot's DFU (which writes from the start of slot1) places it at the swap-using-offset start. The
loader drops that sector itself.

Failures: a truncated or wrongly signed upload is erased by MCUboot, the old image keeps running.
No backup is kept: an overwritten image cannot be reverted.

## OTA update (test + confirm)

```mermaid
sequenceDiagram
  participant K as Sketch
  participant L as Loader (ota_mcuboot.c)
  participant M as MCUboot
  K->>L: ota_write_begin(type, size)
  L->>L: refuse if running image unconfirmed (-EBUSY)<br/>check size vs slot1, erase slot1 trailer
  K->>L: ota_write() … ota_write_end()
  K->>L: ota_sketch_ready()
  L->>L: check MCUboot header, boot_request_upgrade(TEST)
  K->>L: ota_sketch_start() → cold reboot
  M->>M: swap: slot0 = new, slot1 = old
  M->>K: new image runs unconfirmed
  alt ota_confirm() within the trial window
    K->>L: boot_write_img_confirmed()
  else no confirm / crash / hang
    L->>M: warm reboot at 60 s (or MCUboot watchdog 16 s)
    M->>M: revert swap
  end
```

| Setting | Default | Meaning |
|---|---|---|
| `CONFIG_OTA_BACKEND_MCUBOOT` | `y` under `BOOTLOADER_MCUBOOT` | stage into `slot1_partition` (stream_flash, progressive erase) |
| `CONFIG_LOADER_TRIAL_WINDOW_MS` | 60000 with swap-using-offset | time for `ota_confirm()` |
| `SB_CONFIG_BOOT_WATCHDOG_TIMEOUT_MS` | 16000 (XL Link) | MCUboot starts the watchdog, the loader feeds it |

OTA file: `<sketch>.ino.signed.elf-zsk.bin` (loader + sketch, signed, no DFU padding). On MCUboot
boards `OTA_SKETCH` and `OTA_LOADER` stage the same full image.

## Mixed cases

| Situation | Result |
|---|---|
| USB upload during an OTA trial | overwrite: new image installed for good |
| Bad / aborted USB upload during a trial | slot1 (the revert image) destroyed: `dfu_boot_mode.c` confirms the trial image instead of reverting into nothing |
| OTA during a trial | refused by `ota_write_begin()` (`-EBUSY`) |
| Double tap during a trial, no download | DFU, then the revert |
| Double tap while a swap is interrupted | swap finished first, DFU skipped, request cleared |
| Alt 1 upload after an OTA swap | slot1 holds the previous image: hashes differ, loader range written from the stream |

## Known limitations

- A torn write of the slot0 **magic** during a bootstrap of an empty slot0 leaves `magic=bad`:
  MCUboot boots it, `boot_write_img_confirmed()` writes nothing, and the trial window reboots it
  every 60 s. Found by the native_sim OTA simulator; fix pending (trial window only when MCUboot
  can revert: magic GOOD, `copy_done` SET, `image_ok` UNSET).
- USB, double tap and hung sketches are not covered by the native_sim OTA simulator; the MCUboot
  simulator covers USB requests and double tap at bootutil level.
