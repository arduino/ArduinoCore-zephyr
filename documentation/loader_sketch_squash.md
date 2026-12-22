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

### Configuration

The core's MCUboot boards use **swap-using-offset with bootstrap**, one image pair, ECDSA-P256,
set in the variant's `sysbuild.conf`
([sysbuild](https://docs.zephyrproject.org/latest/build/sysbuild/index.html)) and in
`mcuboot/boards/<board>.conf`:

| Option | Why |
|---|---|
| `SB_CONFIG_MCUBOOT_MODE_SWAP_USING_OFFSET` | OTA updates run as a test and are reverted unless confirmed; the image starts one sector into slot1 |
| `CONFIG_BOOT_BOOTSTRAP` | USB uploads overwrite slot0 instead of swapping (see [MCUboot update flows](mcuboot_update_flows.md)) |
| `CONFIG_BOOT_IMAGE_ACCESS_HOOKS` | core hook that picks overwrite (permanent request) or swap (test request) |
| `CONFIG_UPDATEABLE_IMAGE_NUMBER=1` | loader and sketch are one image (below) |
| `SB_CONFIG_BOOT_SIGNATURE_TYPE_ECDSA_P256` | see [MCUboot signing key](mcuboot_signing_key.md) |
| `CONFIG_BOOT_MAX_IMG_SECTORS` | slot size / sector size: the sectors MCUboot tracks per slot |
| Slots | `boot_partition`, `slot0_partition`, `slot1_partition` of equal size, no scratch |

MCUboot offers other upgrade modes (`SB_CONFIG_MCUBOOT_MODE_*`,
[MCUboot design](https://docs.mcuboot.com/design.html)): swap-using-move (one extra sector
in the primary, moved up before the swap) and swap-scratch (swap through a `scratch_partition`)
also revert; overwrite-only copies the secondary over the primary with no revert; direct-XIP runs
the newer slot in place; RAM-load copies the newer image
to RAM; single-app has only the primary slot, updated by MCUboot's serial/USB recovery or an
updater app.

## Squashed image

On MCUboot boards (`CONFIG_USE_LOADER_AND_BINARY_SQUASHED`) the loader and the sketch are one
signed MCUboot image in `slot0_partition`, instead of a loader partition plus a `user_sketch`
partition. MCUboot verifies, installs and reverts them together.

### Flash layout

```mermaid
block-beta
  columns 3
  a0["boot partition"] BP["MCUboot"]:2
  space:3
  a1["slot0 + 0"] H["MCUboot header (32 B)"]:2
  a2["slot0 + 32"] R["layout record (16 B)"]:2
  a3["slot0 + 48"] P["zero padding up to CONFIG_ROM_START_OFFSET"]:2
  a4["slot0 + ROM_START_OFFSET"] L["loader code<br/>(+ optional 0xFF padding to erase block)"]:2
  a5["slot0 + sketch_offset"] SK["sketch"]:2
  a6["after the sketch"] T["TLVs: SHA-256 + ECDSA signature (≤ 512 B)"]:2
  a7[" "] FR["free"]:2
  a8["slot0 end"] TR["MCUboot trailer / update footer"]:2
  space:3
  b0["slot1 + 0"] O["one erased sector (swap-using-offset)"]:2
  b1["slot1 + sector"] I["staged image: same layout as slot0<br/>header + record, loader, sketch, TLVs"]:2
  b2[" "] F1["free"]:2
  b3["slot1 end"] T1["MCUboot trailer: upgrade request (test / permanent)"]:2
  style a0 fill:transparent,stroke:transparent
  style a1 fill:transparent,stroke:transparent
  style a2 fill:transparent,stroke:transparent
  style a3 fill:transparent,stroke:transparent
  style a4 fill:transparent,stroke:transparent
  style a5 fill:transparent,stroke:transparent
  style a6 fill:transparent,stroke:transparent
  style a7 fill:transparent,stroke:transparent
  style a8 fill:transparent,stroke:transparent
  style b0 fill:transparent,stroke:transparent
  style b1 fill:transparent,stroke:transparent
  style b2 fill:transparent,stroke:transparent
  style b3 fill:transparent,stroke:transparent
  style H fill:#f8cecc,stroke:#b85450,color:#000000
  style R fill:#e1d5e7,stroke:#9673a6,color:#000000
  style P fill:#dae8fc,stroke:#6c8ebf,color:#000000
  style T fill:#e1d5e7,stroke:#9673a6,color:#000000
  style L fill:#dae8fc,stroke:#6c8ebf,color:#000000
  style SK fill:#dae8fc,stroke:#6c8ebf,color:#000000
  style I fill:#dae8fc,stroke:#6c8ebf,color:#000000
  style TR fill:#f8cecc,stroke:#b85450,color:#000000
  style BP fill:#f8cecc,stroke:#b85450,color:#000000
  style T1 fill:#f8cecc,stroke:#b85450,color:#000000
  style FR fill:#ffffff,stroke:#bbbbbb,color:#000000
  style O fill:#f8cecc,stroke:#b85450,color:#000000
  style F1 fill:#ffffff,stroke:#bbbbbb,color:#000000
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

slot1 holds an update with the same layout. With swap-using-offset MCUboot expects it one sector
into the slot; the first sector is left erased and is used by the swap. That is why USB DFU
uploads use `<sketch>.ino.signed.dfu.bin` (one 0xFF sector + the image), while OTA writes
`<sketch>.ino.signed.bin` at the offset itself. The slot1 trailer carries the upgrade request.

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
  - `_sketch_max_size` = slot − update footer − DFU offset − trailer block (no footer) − loader −
    512 B TLVs: the update starts one sector into slot1 in swap-using-offset, so the signed image
    must end that much earlier, the same limit as the loader DFU and OTA (`slot1_max_image_size()`);
  - `build.squash.*` for the sketch build: header size (`CONFIG_ROM_START_OFFSET`, ≥ 48), erase
    size, slot size (slot − update footer − DFU offset), DFU offset (one erase block in
    swap-using-offset, else 0), image version.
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
- Uploads always carry the whole image; the loader DFU can avoid rewriting the loader range,
  see below.

### Sketch-only or full upload

The upload file is always the full signed image. What changes is how much of it is written:

```mermaid
flowchart TD
  U(["arduino-cli upload"]) --> P{"board port?"}
  P -- "none: board in MCUboot DFU" --> FULL0["MCUboot DFU<br/>full image into slot1"]
  P -- "DFU port" --> FULL
  P -- "serial port" --> V{"port property configuration<br/>== core version?"}
  V -- "no: loader changed" --> FULL["loader DFU, alt 0 complete_image<br/>full image into slot1"]
  V -- "yes: same loader" --> SK["loader DFU, alt 1 sketch<br/>loader range skipped if slot0 and slot1<br/>SHA-256 TLVs match, else written"]
  FULL0 --> M["MCUboot verifies the whole image<br/>and installs it"]
  FULL --> M
  SK --> M
```

- **Host decision** (`platform.txt`, `flash-loader-condition`): the running image reports its
  build version as the USB configuration string (`APP_BUILD_VERSION`,
  `cores/arduino/usb_device_descriptor.c`), which port discovery exposes as
  `upload.port.properties.configuration`. Equal to the core `{version}`: the board runs the same
  loader, upload the sketch alternate. Different (or unknown): upload the complete image.
- **Loader side** (`loader/dfu_flash_updates.c`): the sketch alternate receives the whole image.
  It skips the loader range (header to `sketch_offset`) when the incoming layout matches the
  running loader and the SHA-256 TLV of the slot0 image equals the one in slot1: after a USB
  update MCUboot copies slot1 to slot0 and leaves it there, so slot1 already holds that loader.
  Otherwise (after an OTA swap, an erased or scrambled slot1) the whole image is written. The
  skipped bytes are not checked against the stream.
