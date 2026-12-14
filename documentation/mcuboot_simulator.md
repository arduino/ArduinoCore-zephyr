# MCUboot simulators

Two host simulators test the MCUboot update policy without hardware:

| | MCUboot simulator | native_sim OTA simulator |
|---|---|---|
| Runs | bootutil + core hooks, in MCUboot's Rust sim | MCUboot **and** the loader + a sketch, as two native_sim executables |
| Covers | permanent/test requests, power loss at every flash op, DFU boot mode, double tap, bad uploads | OTA library, trial window, confirm, revert, power loss during staging/swap/revert/copy |
| Not covered | loader, OTA library, trial window | USB, double tap, 1200 bps, hung sketch |
| Source | Arduino MCUboot fork (`sim/`, feature `arduino-hooks`) + `loader/mcuboot_hooks/` | `loader/native_sim/ota_sim/` |
| Entry | `extra/ci_mcuboot_sim.sh` | `loader/native_sim/ota_sim/tests/run_tests.sh` |
| CI | `Native / Test mcuboot-<mode>` | — |

Related: [MCUboot hooks](mcuboot_hooks.md), [MCUboot update flows](mcuboot_update_flows.md).

## MCUboot simulator

```mermaid
flowchart LR
  W["west.yml<br/>mcuboot revision"] --> S["extra/ci_mcuboot_sim.sh"]
  S -- "fetch + checkout" --> B["build/mcuboot-sim/sim"]
  H["loader/mcuboot_hooks<br/>(ARDUINO_MCUBOOT_HOOKS)"] --> B
  ST["csupport/arduino_zephyr/<br/>Zephyr stand-ins"] --> B
  B --> T["cargo test<br/>--test core --test arduino"]
  T --> J["JSON report<br/>(SKETCH_REPORT)"]
```

- The script reads the MCUboot remote and revision from `west.yml`, fetches it into
  `build/mcuboot-sim`, and runs `cargo test` in `sim/` with
  `ARDUINO_MCUBOOT_HOOKS=<core>/loader/mcuboot_hooks`.
- Feature `arduino-hooks` compiles the core's `boot_hooks.c`, `dfu_boot_mode.c` and
  `double_tap.c` into the simulator (`csupport/arduino_boot.c`), against stand-ins for hwinfo,
  retained_mem, bootmode, reboot, USB DFU (`csupport/arduino_zephyr/sim_arduino.h`).
  `arduino_boot.c` replays one boot in the order of `boot/zephyr/main.c`: double tap `SYS_INIT`s,
  `boot_go_hook()`, `boot_go()`, `mcuboot_status_change()`.
- Features per mode: `<mode>,sig-ecdsa,bootstrap,validate-primary-slot,arduino-hooks`.
- `--test core`: upstream MCUboot tests with the hooks built in (the hooks must not break stock
  behaviour). `--test arduino`: hook tests.

### Usage

```sh
# from the core root; needs git, cargo, jq, a C compiler
extra/ci_mcuboot_sim.sh                       # swap-offset swap-move overwrite-only
extra/ci_mcuboot_sim.sh swap-offset           # one mode
extra/ci_mcuboot_sim.sh -f swap-move          # -f: skip the slow power-loss sweeps
SKETCH_REPORT=report.json extra/ci_mcuboot_sim.sh
```

Modes: `swap-offset`, `swap-move`, `overwrite-only`, `swap-scratch`. Slow tests run unless `-f`
(`MCUBOOT_RUN_SLOW_TESTS=1`). `overwrite-only` skips `oversized_bootstrap`, which upstream never
runs in that mode and fails there.

Manual run, inside the fork's `sim/`:

```sh
ARDUINO_MCUBOOT_HOOKS=<core>/loader/mcuboot_hooks MCUBOOT_RUN_SLOW_TESTS=1 \
  cargo test --release --features swap-offset,sig-ecdsa,bootstrap,validate-primary-slot,arduino-hooks \
  --test core --test arduino
```

### Hook tests (`sim/tests/arduino.rs`, `sim/src/arduino.rs`)

| Test | Checks |
|---|---|
| `arduino_perm_copy_with_fails` | permanent request overwrites slot0 (no swap), interrupted at every flash op, never reverted |
| `arduino_dfu_boot_mode` | boot mode → DFU once, download installed in the same boot; no request → no DFU; request during an interrupted swap → swap first, request cleared; no image → reboot into DFU |
| `arduino_double_tap` | one press boots; second press in window → DFU once; software/watchdog resets never wait |
| `arduino_bad_uploads` | corrupted / truncated permanent upload not installed and does not invalidate slot0; torn request settles |
| `arduino_upload_scenarios` | USB upload during/after an OTA trial; empty/oversized request; loader boot mode left alone; bad DFU download with no image; DFU during a trial; bad upload during a trial → trial image confirmed; OTA during a trial |

### Adding a Zephyr API used by a hook

1. Add the stand-in to `sim/mcuboot-sys/csupport/arduino_zephyr/sim_arduino.h` as a new commit on
   the fork branch `arduino-v2.5.1` (`-Werror -std=c99`).
2. Tag it (`v2.5.1-arduinoN+1`). Never move or amend an existing tag: released cores pin it.
3. Bump the `mcuboot` revision in `west.yml` to the new tag.

## native_sim OTA simulator

```mermaid
flowchart LR
  R["ota_sim.py"] -- "power-on" --> M["MCUboot<br/>(native_sim)"]
  M -- "SIM-BOOT: ver=…<br/>exit 0 / 3 (no image)" --> R
  R -- "start, commands on stdin" --> L["loader native_sim_ota<br/>+ ota_flow sketch"]
  L -- "reboot: exit 100<br/>power cut: exit 102" --> R
  F[("flash.bin<br/>eeprom.bin")] --- M
  F --- L
```

- MCUboot and the loader are separate executables sharing `--flash` and `--eeprom` files; a
  reboot is the end of one process and the start of the next.
- `mcuboot_sim_boot.c`: `boot_image_jump_hook()` prints the decision and exits.
- `mcuboot_sim_loader.c`: `sys_arch_reboot()` wrapped (`--wrap`) to exit 100; starts the counter
  watchdog as MCUboot does on the board.
- `power_cut.c`: counts flash ops (flash simulator stats); `--power_cut_after=<n>
  [--power_cut_torn]` stops at op n (torn: partly written), exit 102.
- `retained_mem_eeprom.c`: boot mode and bootloader info in the simulated EEPROM.
- `ota_sim.overlay`, `mcuboot.conf`, `loader.conf`: XL Link layout and config, no USB; sketch at
  0x60000000 (the default 0x10000000 collides with the randomized host heap ~1/100 runs).
- Loader runs with `--no-rt`: the 60 s trial window takes milliseconds.

### Usage

```sh
./extra/build.sh native_sim_ota
FQBN=<pkg>:native_sim_ota loader/native_sim/ota_sim/tests/run_tests.sh [-w <dir>] [<scenario>...]
```

`-w` keeps flash, EEPROM and log per scenario. Full suite ≈100 s, mostly power-cut sweeps.

### Scenarios (`tests/ota_sim.py`)

All start from v1 programmed over SWD (no trailer).

| Scenario | Checks |
|---|---|
| `confirmed` | OTA → test swap → `ota_confirm()` → kept |
| `not_confirmed` | no confirm → reboot at 60 s → revert |
| `update_while_testing` | `ota_write_begin()` refused before confirm (`-EBUSY`) |
| `bad_signature`, `bad_hash` | MCUboot rejects, v1 stays |
| `truncated` | refused by `ota_*_ready()` |
| `truncated_tlv` | staged, MCUboot rejects |
| `permanent` | permanent request overwrites slot0 |
| `power_cut_{swap,revert,staging,permanent,bootstrap}` | cut at every flash op, clean and torn: correct image byte for byte, no reboot loop |

`power_cut_bootstrap` is an expected failure (`KNOWN_FAILURES`, XFAIL): torn slot0 magic → 60 s
reboot loop, see [known limitations](mcuboot_update_flows.md#known-limitations).
