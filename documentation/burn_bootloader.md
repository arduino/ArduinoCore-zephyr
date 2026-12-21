# Burn Bootloader

"Burn Bootloader" writes a new first-stage bootloader (MCUboot, or a prebuilt one) into the boot
partition. With a debug probe (`-P jlink`, `cmsis-dap`, `stlink`) the probe writes it directly.
Without one (`-P burner_app`) the **burner** does it from the board itself.

## Burner

The burner is a small Zephyr application (`burner/`) that embeds the bootloader image: the MCUboot
image built with the loader, or `firmwares/<variant>/bootloader.hex`. It is uploaded like a
loader, runs from the loader partition, and rewrites the boot partition in front of it.

On MCUboot boards the burner is a signed image and reaches slot0 like any upload: see
[MCUboot update flows](mcuboot_update_flows.md). It must be signed with the key of the MCUboot
installed on the board, see [MCUboot signing key](mcuboot_signing_key.md).

## Runtime (`burner/src/main.c`)

```mermaid
flowchart TD
  B(["bootloader boots the burner"]) --> W["watchdog_init():<br/>channel on the bootloader's watchdog"]
  W -- error --> WF["rc < 0: boot partition untouched"]
  W --> D["disable DWT watchpoints<br/>(loader's null-pointer guard survives reset)"]
  D --> C{"boot partition == embedded image?"}
  C -- yes --> DONE
  C -- no --> E["erase boot partition"] --> WR["write"] --> VF{"verify"}
  VF -- ok --> DONE["rc = 0"]
  VF -- bad --> FAIL["rc = -EIO"]
  E -- error --> FAIL
  DONE --> BM["boot mode = BOOTLOADER<br/>(boot-mode boards)"]
  FAIL --> BM
  WF --> BM
  BM --> LED["LED: 1 s blink ok, 100 ms fail"]
  LED -- "RESET / 1200 bps" --> MD(["bootloader USB DFU:<br/>upload a sketch"])
```

- **Compare first:** an identical bootloader is not rewritten.
- **No backup:** power loss between erase and verify leaves no first stage; recovery needs SWD.
- **Size check:** an image larger than the boot partition fails with `-EFBIG`, nothing erased.
- **RAM copy:** the image array is not `const`, so it runs from RAM; some flash controllers cannot
  be read while programming.
- **Watchdog:** fed before each erase/write/verify phase and while blinking; each phase must fit
  in one timeout (`CONFIG_WATCHDOG_KEEPALIVE_MS`, from `SB_CONFIG_BOOT_WATCHDOG_TIMEOUT_MS`).
  If no watchdog channel can be installed, the burner writes nothing and blinks the failure
  pattern.
- **Afterwards:** on boards with a `zephyr,boot-mode` area the burner sets
  `BOOT_MODE_TYPE_BOOTLOADER`, so the next reset (or a 1200-bps touch, with
  `CONFIG_BURNER_USB_TOUCH`) stays in the bootloader's USB DFU. Other boards: double-tap RESET.
  The loader was replaced by the burner: upload a sketch to reinstall it.
- **Board specifics** (boot-area write protection, stale flash error flags) live in
  `burner/src/main.c` under SoC guards and in `burner/boards/`.

## Usage

Arduino IDE:

1. **Tools > Board**: select the board.
2. **Tools > Programmer**: *Zephyr burner app (no programmer needed)*, or a probe
   (*JLink*, *ARM CMSIS-DAP compatible*, *STMicroelectronics STLINK*).
3. **Tools > Port**: the board's port, if one is shown (burner app only).
4. **Tools > Burn Bootloader**. Wait for the LED: 1 s blink is ok, 100 ms is a failure.
5. Double-tap RESET.
6. Upload any sketch to reinstall the loader.

arduino-cli:

```sh
arduino-cli burn-bootloader -b <fqbn> -P burner_app [-p <port>]   # no probe
arduino-cli burn-bootloader -b <fqbn> -P jlink                     # probe
arduino-cli upload -b <fqbn> [-p <port>] <sketch>                  # then reinstall the loader
```
