# native_sim

How sketches run on the host, without a board: the `native_sim` target runs the loader as a Linux
process, and the sketch is a static binary that it maps into its address space. It is a CI and
development target only. It covers the host side of the loader (`loader/native_sim/`), the
variant (`variants/native_sim_native_64/`), the board entry in `boards.txt`, the tests
(`tests/native_sim/`) and the workflow that runs them (`.github/workflows/test_native_sim.yml`).

| Piece | Where | Role |
|---|---|---|
| Loader | `firmwares/native_sim_native_64/loader.exe` | the loader built for `native_sim/native/64`, a host executable |
| Sketch | `<sketch>.ino.bin-zsk.bin` | the sketch linked in static mode for a fixed address, as for the boards |
| Core | `native_sim` board, FQBN `arduino-git:zephyr:native_sim` | compiles the sketch against the loader's symbols |

## Running a sketch

```
firmwares/native_sim_native_64/loader.exe --sketch=<sketch>.bin-zsk.bin [--gpio_irq=<list>]
```

The usual `native_sim` options (`-stop_at`, `-seed`, ...) apply too. `Serial` and `printk` both
write to stdout. The exit status is the one the sketch gives to `exit()`: the loader replaces
picolibc's `_exit` stub, which spins forever, with `posix_exit`.

| Option | Effect |
|---|---|
| `--sketch=<path>` | file to map at `CONFIG_ARDUINO_NATIVE_SKETCH_BASE` and run as the sketch |
| `--gpio_irq=<list>` | drive emulated GPIO inputs at simulated times, so that `attachInterrupt()` handlers run |

`--gpio_irq` takes comma-separated `<pin>@<ms>:<level>` items, with the pin as an Arduino pin
number and `<ms>` the simulated time after the loader starts, non-decreasing along the list. For
example `2@100:1,2@250:0` raises pin 2 at 100 ms and lowers it at 250 ms.

The simulated time runs as fast as the host allows. A busy `loop()` does not advance it, which
is why a test cannot rely on `-stop_at` to end a sketch that never exits.

## 1. From sketch to output

```mermaid
flowchart TD
  C(["arduino-cli compile -b arduino-git:zephyr:native_sim"]) --> LNK["static link for the sketch address,<br/>symbols from the loader (libc.a, syms-static.ld)"]
  LNK --> CHK["check_command: only symbols exported<br/>by the loader, as in the dynamic link mode"]
  CHK --> BIN["sketch.ino.bin-zsk.bin"]

  BIN --> RUN(["loader.exe --sketch=..."])
  RUN --> OPT["PRE_BOOT_1: sketch_native_options()<br/>registers --sketch"]
  OPT --> MAP["PRE_BOOT_2: sketch_native_load()<br/>sketch_native_map()"]
  MAP -- "file unreadable, larger than<br/>CONFIG_ARDUINO_NATIVE_SKETCH_MAX_SIZE,<br/>or address busy" --> EXIT1(["error on stderr, exit 1"])
  MAP -- ok --> LDR["loader main(): sketch header read<br/>from the mapped memory, not from flash"]
  LDR --> SK(["sketch runs in the loader process"])
```

- `sketch_native_host.c` is built in the native simulator runner context, with the host C
  library. It maps `CONFIG_ARDUINO_NATIVE_SKETCH_MAX_SIZE` bytes (4 MiB by default) readable,
  writable and executable at `CONFIG_ARDUINO_NATIVE_SKETCH_BASE`, then copies the file there.
- The default base, `0x60000000`, is above the random offset of up to 1 GiB that Linux gives the
  heap of a 64-bit process after the executable, and below 2 GiB, as the default code model of the
  static sketches needs.
- The sketch is not loaded into flash: there is no MCUboot and no slot on this target, and the
  loader skips its flash and OTA steps (`CONFIG_ARCH_POSIX` in `loader/main.c`).

## 2. Posing as another board

native_sim can pose as any other board of the core, to build the sketches of that board on the
host with the board's own defines. `extra/build.sh` generates one entry of the `mimic` menu for
each board with a `build.board` in `boards.txt`:

| Menu field | Value |
|---|---|
| `menu.mimic.<board>` | the board's name |
| `menu.mimic.<board>.build.board` | the board's `build.board`, for its `ARDUINO_<BOARD>` define |
| `menu.mimic.<board>.build.posed_variant_flags` | `-DARDUINO_POSED_VARIANT_H="<platform>/variants/<variant>/variant.h"` |

The default option, `native_sim`, keeps the identity of the host target. `variant.h` of
`native_sim_native_64` includes `ARDUINO_POSED_VARIANT_H` when it is defined, and otherwise
defines the few pins the examples need (`MOSI`, `MISO`, `SCK`, `SS`, `SDA`, `SCL`).

```
arduino-cli compile -b arduino-git:<arch>:native_sim:mimic=<board> <sketch>
```

Static link mode also runs the dynamic mode's check (`build.check_command-static` in
`boards.txt`): native_sim stands in for the llext boards, so a sketch that uses a symbol the
loader does not export fails to compile here too.

## 3. What the host provides

The variant (`variants/native_sim_native_64/`) enables the emulated buses and devices that the
examples of the core use. Their sources are in `loader/native_sim/`, and their devicetree nodes
in the variant overlay.

| Feature | Source | Behavior |
|---|---|---|
| ADC | `adc_const.c` | channel n reads `1650 + 100 * n` mV: A0 is half of the 3300 mV reference |
| GPIO outputs | `gpio_log.c` | prints the level of an output pin when it is written or configured |
| GPIO inputs | `emul_gpio_irq.c` | `--gpio_irq` events |
| I2C sensors | `emul_i2c_regs.c` | devices with a register file, constant values (`arduino,emul-i2c-regs`) |
| ATECC608 | `emul_atecc608.c` | the commands needed to start and read data, no keys or signatures |
| SPI EEPROM | `emul_m95m01.c` | ST M95M01, a command starts at each falling edge of its chip select |
| RTC | `rtc_set.c` | starts set at 2025-10-21 12:00:00, as on a board with a backup battery |
| Pin control | `pinctrl/` | a no-op driver, so that the pinctrl nodes of the boards build |

- The bindings are in `dts/bindings/emul/`.
- The device values are constant on purpose: the expect scripts of the tests check them.
- Pins configured both as input and output are turned into plain outputs, because `gpio_emul`
  does not report writes to them.

## 4. Tests

```
tests/native_sim/
  run_sketches.sh   compile sketches, run the ones with expect logic, check the output
  run_tests.sh      the loader tests: run_sketches.sh on tests/native_sim/loader/*
  common.sh         environment and helpers, sourced by the runners and the expect scripts
  expect/           expect scripts of sketches of the core, its libraries and the examples
  loader/           the sketches of the loader tests: blink, cpp, exit3, interrupt, libc
```

`run_sketches.sh` builds each sketch with `arduino-cli`, then sources the first of these found,
with `SKETCH` set to the built binary:

1. `<sketch dir>/test.sh`
2. `expect/<sketch id>.sh`, the sketch name with `/` replaced by `_`

A sketch with no expect script is only compiled. It writes a report in the format of
`compile-sketches` (`-r <file>` or `$SKETCH_REPORT`), tests up to `-j` sketches in parallel, and
lists the sketches that native_sim cannot build (`-u`) without trying them. Exit code 1 if any
compile or check failed.

| Helper (`common.sh`) | Use |
|---|---|
| `compile <dir>` | build a sketch and set `SKETCH` |
| `run <exit code> <description> [args]` | run the loader and check its exit status |
| `run_until <regex> <description> [args]` | run until a line of the output matches, for sketches that never exit |
| `expect <description> <stdout\|stderr> <regex>` | check the output of the last run |
| `expect_none <description> <stdout\|stderr> <regex>` | check that no line matches |

| Variable | Default |
|---|---|
| `FQBN` | `arduino-git:zephyr:native_sim` |
| `CORE_DIR` | the root of the core, with the built loader |
| `VARIANT` | `native_sim_native_64` |
| `ARDUINO_CLI_FLAGS` | none: extra arguments for `arduino-cli compile` |
| `RUN_TIMEOUT` | 10 seconds a loader run may take |

To run them locally, build the loader (`extra/build.sh` for the `native_sim` board, which also
generates the variant files that the sketches link against) and have the core installed as
`arduino-git:zephyr`, then:

```
tests/native_sim/run_tests.sh                                  # the loader tests
tests/native_sim/run_sketches.sh -n . libraries/RTC/examples/SimpleRTC
```

The known issues of the variant (`known_example_issues*.txt` in `variants/native_sim_native_64/`)
list the sketches that fail on the board too. They follow the format of the other variants and
are not counted as failures.

## 5. CI

```mermaid
flowchart TD
  CALL(["package_core.yml"]) --> B

  subgraph B["build"]
    BE["restore the build environment"] --> FT["fetch the test data"]
    FT --> BP["build and package native_sim"]
    BP --> LST["collect the test lists of each board<br/>(ci_native_sim_lists.sh)"]
    LST --> MX["compute the test matrix<br/>(ci_native_sim_matrix.sh)"]
  end

  MX --> T

  subgraph T["test: one job per group"]
    TL["loader:<br/>tests/native_sim/run_tests.sh"]
    TM["mcuboot-&lt;mode&gt;:<br/>tests/mcuboot/run_sim.sh"]
    TB["&lt;board&gt;: run_sketches.sh on the board's list,<br/>native_sim posing as that board"]
  end

  T --> S["summarize: collected data and short summary<br/>for the report of the calling run"]
```

- Each test job ends with `ci_check_test_report.py`, which fails the job on the results that are not
  known issues of the board (the variant's, or the board native_sim poses as). It also runs when
  the tests failed, and the report is archived either way.
- The jobs run the package built by the `build` job, installed as a sketchbook platform, also under
  the architecture names of the boards (`setup-native-sim` action).
- For each board of the core artifacts, `ci_native_sim_lists.sh` writes the same list that
  `test-core` builds for the real board, in `<list dir>/<board>/`:

| File | Content |
|---|---|
| `tests.txt`, `libraries.txt` | the sketches to run, and the libraries they need |
| `unsupported.txt` | sketches in the known issues of the board: they fail on it too |
| `unavailable.txt` | sketches of the core not in the native_sim package (`native_sim.exc`) |
| `failed` | only if the lists of the board could not be written: its job fails |

- The `unsupported` and `unavailable` sketches are not built, only reported.
- A board's job runs with `FQBN=arduino-git:<arch>:native_sim:mimic=<board>`, so the sketches see
  the board's defines and variant header.
- The test data (`test-data`) is also published for `test_core.yml`, which reuses it.
