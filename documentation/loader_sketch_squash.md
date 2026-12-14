# Loader + sketch squashing

## MCUboot slots in Zephyr

MCUboot runs from the boot partition and boots an image from the **primary slot**. An update is
written to the **secondary slot** and installed by MCUboot at the next boot
([MCUboot design: image slots](https://docs.mcuboot.com/design.html#image-slots)). In Zephyr the
slots are devicetree `fixed-partitions` with the labels `boot_partition`, `slot0_partition`
(primary), `slot1_partition` (secondary) and, for swap-using-scratch, `scratch_partition`; the
application is linked into `slot0_partition` (`zephyr,code-partition`)
([MCUboot on Zephyr](https://docs.mcuboot.com/readme-zephyr.html),
[Zephyr DFU](https://docs.zephyrproject.org/latest/services/device_mgmt/dfu.html)).

Each image starts with an MCUboot header (`CONFIG_ROM_START_OFFSET` reserved by the application)
and ends with TLVs (hash, signature); MCUboot keeps its swap state in a trailer at the end of each
slot ([image trailer](https://docs.mcuboot.com/design.html#image-trailer)).

The upgrade mode is chosen in the variant's `sysbuild.conf`
([sysbuild](https://docs.zephyrproject.org/latest/build/sysbuild/index.html)):

| `SB_CONFIG_MCUBOOT_MODE_*` | Slots | Update | Revert |
|---|---|---|---|
| `SWAP_USING_OFFSET` | primary + secondary (image one sector into the secondary) | swap, sector by sector | yes |
| `SWAP_USING_MOVE` | primary (one extra sector) + secondary | swap, moving the primary up first | yes |
| `SWAP_SCRATCH` | primary + secondary + scratch | swap through the scratch area | yes |
| `OVERWRITE_ONLY` | primary + secondary | copy secondary over primary | no |
| `DIRECT_XIP[_WITH_REVERT]` | two equal slots, each linked for its own address | boot the newer slot in place | optional |
| `RAM_LOAD[_WITH_REVERT]` | two slots | copy the newer image to RAM, run there | optional |
| `SINGLE_APP` / `FIRMWARE_UPDATER` | primary only (+ updater) | done by MCUboot's serial/USB recovery or an updater app | no |

Other options that shape the slots: `SB_CONFIG_BOOT_SIGNATURE_TYPE_*` (key type, see
[MCUboot signing key](mcuboot_signing_key.md)), `CONFIG_BOOT_MAX_IMG_SECTORS` (sectors per slot),
`CONFIG_UPDATEABLE_IMAGE_NUMBER` (image pairs), `CONFIG_BOOT_BOOTSTRAP` (fill an empty primary from
the secondary). The core's boards use swap-using-offset (see
[MCUboot update flows](mcuboot_update_flows.md)).

## Squashed image

On MCUboot boards (`CONFIG_USE_LOADER_AND_BINARY_SQUASHED`) the loader and the sketch are one
signed MCUboot image in `slot0_partition`, instead of a loader partition plus a `user_sketch`
partition. MCUboot verifies, installs and reverts them together.

### Flash layout

```mermaid
flowchart LR
  BP["boot partition<br/>MCUboot"]
  subgraph S0["slot0_partition: one signed MCUboot image"]
    direction LR
    H["header 32 B<br/>+ layout record 16 B<br/>+ zero pad"] --> L["loader<br/>(+ 0xFF pad)"] --> S["sketch<br/>@ sketch_offset"] --> T["TLVs<br/>hash + signature"] --> F["free"] --> TR["MCUboot<br/>trailer"]
  end
  S1["slot1_partition<br/>staging"]
  BP --- S0 --- S1
```

| Offset in slot0 | Size | Content | Written by |
|---|---|---|---|
| `0` | 32 | MCUboot `image_header` | `zephyr-sketch-tool -squash` |
| `32` | 16 | layout record (`struct squashed_layout_info`) | `zephyr-sketch-tool -squash` |
| `48` | up to `CONFIG_ROM_START_OFFSET` | zero padding of the header | loader build |
| `CONFIG_ROM_START_OFFSET` | loader | loader code (vectors first), optional 0xFF padding | loader build (`loader.bin`) |
| `sketch_offset` = loader size | sketch | sketch (`<sketch>.ino.bin`) | sketch build |
| after the sketch | ≤ 512 | TLV area: SHA-256, ECDSA-P256 signature | `zephyr-sketch-tool -squash` |
| end of slot | trailer / update footer | MCUboot swap state | MCUboot |

The header and the layout record are inside the hashed region: the signature covers them.

### Layout record (`loader/sketch_layout.h`)

| Field | Meaning |
|---|---|
| `sketch_offset` | sketch header offset from the start of the image (= `loader.bin` size) |
| `erase_size` | flash erase block size |
| `sketch_blocks` | erase blocks used by sketch + TLVs, rounded up |
| `align_flag` | `2`: sketch starts on an erase block boundary; `1`: shares its first block with the loader |

At boot `retrieve_flash_info()` reads it from slot0, checks it (offset inside the slot, non-zero
erase size, block count within the slot, valid flag) and fills `sketch_layout`. An invalid record
leaves no sketch offset: the sketch header is not found and the loader reports the error.

### Build

```mermaid
flowchart LR
  LB["loader build<br/>loader.bin: blank header + code"] --> ZST
  SK["sketch build<br/>&lt;sketch&gt;.ino.bin"] --> ZST["zephyr-sketch-tool -squash"]
  KEY["build.signing_key"] --> ZST
  ZST --> SI["&lt;sketch&gt;.ino.signed.bin<br/>(slot0 image, OTA)"]
  ZST --> SD["&lt;sketch&gt;.ino.signed.dfu.bin<br/>(+ dfu_offset of 0xFF, USB DFU)"]
```

- **Loader** (`extra/build.sh`): the loader exports `squash_slot_addr`, `squash_slot_size`,
  `squash_erase_size` (from the devicetree). `build.sh` derives:
  - `_sketch_start = slot0 address + loader size` (static link mode links the sketch there);
  - `_sketch_max_size = slot − update footer − trailer block (no footer) − loader − 512 B TLVs`;
  - `build.squash.*` for the sketch build: header size (`CONFIG_ROM_START_OFFSET`, ≥ 48), erase
    size, slot size (slot − update footer), DFU offset (one erase block in swap-using-offset,
    else 0), image version.
- **Sketch** (`platform.txt`, `tools.patterns.zsk_squash_args`): `zephyr-sketch-tool -squash`
  concatenates the unsigned `loader.bin` and the sketch, refuses a non-blank header, writes the
  header and layout record, appends the TLVs (hash + signature) and checks the result fits
  `-slot_size`.
- **Padding** (`CONFIG_LOADER_PADDING_*`, `loader/flash_padding.ld`): pads `loader.bin` with 0xFF
  to a multiple of the erase size (or a custom size), so the sketch starts on an erase block
  boundary (`align_flag = 2`). Needs `CONFIG_LINKER_LAST_SECTION_ID=n`; an already aligned image
  still gets one full block.

### Consequences

- One hash and signature for loader + sketch: any byte change in either needs a new signature,
  so every sketch build produces a full signed image.
- The sketch position depends on the loader size: a sketch is built for one loader build
  (`loader.bin` in `firmwares/<variant>/`).
- Uploads always carry the whole image; the loader DFU can skip rewriting the loader range when
  slot1 already holds the same loader (see [MCUboot update flows](mcuboot_update_flows.md)).
