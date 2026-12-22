# MCUboot update flows

How a board booted by MCUboot gets a new image: USB uploads overwrite, OTA updates are swapped and
can be reverted, from one MCUboot build, in swap-using-offset mode.

Related: [MCUboot hooks](mcuboot_hooks.md), [MCUboot simulator](native_sim.md#6-mcuboot-simulator),
[Burn Bootloader](burn_bootloader.md).

## Components

| Component | Source | Role |
|---|---|---|
| MCUboot | upstream (`west.yml` pin) | validates slot1, installs it into slot0, boots slot0 |
| MCUboot hooks | `mcuboot/hooks/` | update policy, USB DFU on boot mode, double tap |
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

The MCUboot documentation presents swap and overwrite as two upgrade strategies, one of which is
selected at build time ([image slots](https://docs.mcuboot.com/design.html#image-slots)).
`CONFIG_BOOT_BOOTSTRAP` is described as a way to fill an empty primary slot from the secondary
one.

In a swap build with bootstrap enabled, MCUboot can also overwrite. Before installing an update,
`boot_perform_update()` (`boot/bootutil/src/loader.c`) checks the primary slot: if it is valid,
MCUboot swaps the two images; if it is empty or not valid, MCUboot copies the secondary image
over it.

```c
#elif defined(MCUBOOT_BOOTSTRAP)
    FIH_CALL(boot_validate_slot, fih_rc, state, BOOT_SLOT_PRIMARY, bs, 0);
    if (boot_check_header_erased(state, BOOT_SLOT_PRIMARY) || FIH_NOT_EQ(fih_rc, FIH_SUCCESS)) {
        rc = boot_copy_image(state, bs);   /* overwrite */
    } else {
        rc = boot_swap_image(state, bs);   /* swap */
    }
```

The core uses this to give each kind of update the behaviour it needs. `boot_validate_slot()`
calls `boot_image_check_hook()` (`CONFIG_BOOT_IMAGE_ACCESS_HOOKS`), and the core's hook
(`mcuboot/hooks/boot_hooks.c`) reports the primary slot as not valid while a permanent
request is pending in slot1. A permanent update (USB upload) is therefore copied, and a test
update (OTA) is still swapped and can be reverted. MCUboot itself is not modified.

```mermaid
flowchart TD
  P["boot_perform_update()"] --> V["boot_validate_slot(PRIMARY)<br/>→ boot_image_check_hook()"]
  V --> H{"slot1 trailer:<br/>magic GOOD, image_ok SET,<br/>swap_type PERM?"}
  H -- yes --> F["hook: FIH_FAILURE<br/>(slot0 'invalid')"] --> C["boot_copy_image()<br/>overwrite slot0"]
  H -- no --> R["regular check"] --> OK{"slot0 valid?"}
  OK -- yes --> S["boot_swap_image()<br/>swap, revertable"]
  OK -- "no / erased" --> C
```

This stays safe because:

- **The new image is checked first.** MCUboot verifies the hash and signature of slot1 before
  `boot_perform_update()`. An invalid upload is erased together with its trailer, the hook no
  longer matches, and the running image keeps booting.
- **The request is cleared after the copy.** `boot_copy_image()` writes the slot0 trailer
  (`image_ok`, `copy_done`) and erases the slot1 trailer at the end, so on the next boot the
  primary slot is checked as usual.
- **An interrupted copy is repeated.** After a power loss the request is still in the slot1
  trailer, and the next boot copies the image again. With swap-using-offset, `boot_copy_image()`
  takes the one-sector offset of the secondary image into account (`swap_offset.c`).
- **Reverts keep working.** swap-move starts a revert by writing `magic` and `image_ok` in the
  slot1 trailer (`fixup_revert()`) without a swap type. The hook reacts only to
  `swap_type == BOOT_SWAP_TYPE_PERM`, which only `boot_set_pending()` writes.
- **A partly written trailer is handled.** If power is lost between the last trailer writes,
  slot0 has `magic` but neither `image_ok` nor `copy_done`: the image boots but looks
  unconfirmed. `mcuboot_confirm.c` confirms it at `APPLICATION` init (no `copy_done`, so it
  cannot be reverted). The write order is also being fixed upstream (mcu-tools/mcuboot#2976).

The hook adds about 600 bytes to MCUboot. In exchange, a USB upload is a single copy instead of a
full swap, and the board runs the new sketch about 5 seconds after the download ends.

Configuration (`mcuboot/boards/<board>.conf` + variant `sysbuild.conf`):

```ini
SB_CONFIG_MCUBOOT_MODE_SWAP_USING_OFFSET=y   # or swap-using-move / swap-scratch
CONFIG_BOOT_BOOTSTRAP=y
CONFIG_BOOT_IMAGE_ACCESS_HOOKS=y
CONFIG_BOOT_USB_DFU_PERMANENT_DOWNLOAD=y     # MCUboot's own DFU writes PERMANENT
```

## Entry points

| I want to… | Do this | What happens |
|---|---|---|
| Upload a sketch | Select the port, click Upload | 1200-bps touch or `dfu-util -e` (DFU DETACH): the loader sets boot mode `LOADER_DFU_BOOT_MODE` (120) and resets into its USB DFU. `dfu-util` writes alt 1 into slot1, the loader requests a PERMANENT upgrade, MCUboot copies slot1 over slot0 ([USB upload](#usb-upload-permanent)) |
| Install a new loader (after a core update) | Click Upload as usual | The board's USB configuration string (`APP_BUILD_VERSION`) differs from `{version}` (`flash-loader-condition`), so the IDE writes alt 0: the whole signed loader + sketch image, then the same PERMANENT path ([details](loader_sketch_squash.md#sketch-only-or-full-upload)) |
| Upload when no port shows up | Double tap RESET, then Upload with no port selected | `double_tap.c` sets boot mode `BOOTLOADER`; MCUboot starts its USB DFU (`CONFIG_BOOT_USB_DFU_PID`, no timeout). The IDE finds it through `pid=none` and `dfu-util` writes the full image into slot1; MCUboot overwrites slot0 on reset |
| Recover a board that does not start | Double tap RESET, then Upload | Same as above: MCUboot DFU does not depend on the loader or the sketch |
| Update over the network | The sketch calls `ota_sketch_ready()` then `ota_sketch_start()` | The sketch has written slot1; `ota_mcuboot.c` calls `boot_request_upgrade(BOOT_UPGRADE_TEST)`, cold reboots. MCUboot swaps slot0/slot1; the new sketch must call `ota_confirm()` within `CONFIG_LOADER_TRIAL_WINDOW_MS` (60 s) or the next reset swaps back ([OTA update](#ota-update-test--confirm)) |

Automatic cases, nothing to do but upload:

- slot0 empty or invalid: `mcuboot_status_change()` sets boot mode `BOOTLOADER` and warm reboots
  into MCUboot USB DFU.
- Loader valid, sketch header invalid: with `CONFIG_WAIT_FOR_DFU_IF_SKETCH_IS_NOT_VALID` the
  loader stays in its USB DFU.

To replace the bootloader itself see [Burn Bootloader](burn_bootloader.md).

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
  M->>M: slot0 in an OTA trial? confirm it (hook)
  M->>S: no request, boot slot0
  S->>S: boot mode 120 → loader USB DFU
  H->>S: download (alt 0 complete image, alt 1 sketch)
  S->>S: confirm a trial image, erase slot1 trailer<br/>write slot1 (+1 sector, swap-offset)<br/>boot_request_upgrade(PERMANENT), reboot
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

During an OTA trial a USB upload first confirms the image on trial, at two points, so that the
upload runs as it does outside the trial:

- MCUboot, on a reset with boot mode `LOADER_DFU_BOOT_MODE` (1200-bps touch or DFU DETACH, from
  the loader or the sketch): `dfu_boot_mode.c` confirms the trial image, unless a swap is pending
  or interrupted. Without it, MCUboot would swap the previous image back first and the upload
  would land on that one.
- The loader, before its first write into slot1 (`slot1_erase_trailer()` →
  `mcuboot_keep_test_image()`): the trial window would otherwise reboot the board in the middle
  of the download, and MCUboot would swap a partial image in as the revert.

The trial window then only applies to the boot right after an OTA swap. MCUboot's own DFU (double
tap) needs neither: it runs before `boot_go()`, and the revert follows only when nothing was
downloaded.

## OTA update (test + confirm)

```mermaid
sequenceDiagram
  participant K as Sketch
  participant L as Loader (ota_mcuboot.c)
  participant M as MCUboot
  K->>L: ota_write_begin(type, size)
  L->>L: refuse if running image unconfirmed (-EBUSY)<br/>check size ≤ slot1 trailer − img_start, erase slot1 trailer
  K->>L: ota_write() … ota_write_end()
  K->>L: ota_sketch_ready()
  L->>L: check MCUboot header, boot_request_upgrade(TEST)
  K->>L: ota_sketch_start() → cold reboot
  M->>M: swap: slot0 = new, slot1 = old
  M->>K: new image runs unconfirmed
  alt ota_confirm() within the trial window
    K->>L: boot_write_img_confirmed()
  else no confirm / crash / hang
    L->>M: warm reboot at 60 s (or the MCUboot watchdog)
    M->>M: revert swap
  end
```

| Setting | Default | Meaning |
|---|---|---|
| `CONFIG_OTA_BACKEND_MCUBOOT` | `y` under `BOOTLOADER_MCUBOOT` | stage into `slot1_partition` (stream_flash, progressive erase) |
| `CONFIG_LOADER_TRIAL_WINDOW_MS` | 60000 with swap-using-offset | time for `ota_confirm()` |
| `SB_CONFIG_BOOT_WATCHDOG_TIMEOUT_MS` | per variant `sysbuild.conf` | MCUboot starts the watchdog, the loader feeds it |

OTA file: `<sketch>.ino.signed.elf-zsk.bin` (loader + sketch, signed, no DFU padding). On MCUboot
boards `OTA_SKETCH` and `OTA_LOADER` stage the same full image.

## Mixed cases

| Situation | Result |
|---|---|
| USB upload during an OTA trial | trial image confirmed first (MCUboot on boot mode 120, loader before writing slot1), then overwrite: new image installed for good, no revert swap |
| Bad / aborted MCUboot DFU (double tap) upload during a trial | slot1 (the revert image) destroyed: `dfu_boot_mode.c` confirms the trial image instead of reverting into nothing. Through the loader's DFU the trial image was already confirmed before the first write |
| OTA during a trial | refused by `ota_write_begin()` (`-EBUSY`) |
| Double tap during a trial, no download | DFU, then the revert |
| Double tap while a swap is interrupted | swap finished first, DFU skipped, request cleared |
| Alt 1 upload after an OTA swap | slot1 holds the previous image: hashes differ, loader range written from the stream |

## Known limitations

- A torn write of the slot0 **magic** during a bootstrap of an empty slot0 leaves `magic=bad`:
  MCUboot boots it, `boot_write_img_confirmed()` writes nothing, and the trial window reboots it
  every 60 s. Fix pending (trial window only when MCUboot
  can revert: magic GOOD, `copy_done` SET, `image_ok` UNSET).
- The MCUboot simulator covers USB requests and double tap at bootutil level only: the loader, the
  OTA library, the trial window and hung sketches are not simulated.
