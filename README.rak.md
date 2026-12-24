# RAKwireless Port — Development Setup

This document describes how to set up a development environment for the RAKwireless
downstream port of [ArduinoCore-zephyr](https://github.com/arduino/ArduinoCore-zephyr).

## 1. Repository Setup (origin and upstream)

```shell
mkdir ~/rak-arduino-zephyr && cd ~/rak-arduino-zephyr
git clone https://github.com/srcnert/ArduinoCore-zephyr
cd ArduinoCore-zephyr

# Add Arduino's repository as upstream (to keep main in sync)
git remote add upstream https://github.com/arduino/ArduinoCore-zephyr
git fetch upstream

# Create the working branch
git checkout -b rak-main
```

Verify: `git remote -v` should show both `origin` (fork) and `upstream`
(arduino).

This setup is a common pattern for downstream ports: keep `main` as a pristine
mirror of upstream `arduino/ArduinoCore-zephyr` (so `git pull` syncs cleanly
with no local commits in the way), and do all RAKwireless work on `rak-main`,
periodically merging `main` into it.

## 2. Branch Sync

### Sync `main` with upstream

`main` must only fast-forward; if `--ff-only` fails, a local commit
leaked into `main` and should be moved to a feature branch instead.

Tags must be synced too: GitHub does not copy tags into a fork, and
`extra/get_core_version.sh` derives the core version from `git describe`
— without tags the rak-build CI job fails.

```shell
git fetch upstream --tags --force
git checkout main
git merge --ff-only upstream/main
git push origin main
git push origin --tags --force
```

### Bring upstream changes into rak-main
Always merge (never rebase): rak-main is a published, shared branch, and
rebasing it would rewrite history for everyone.

Note that `git merge main` merges your *local* `main`, so run the
"Sync `main` with upstream" steps above first — otherwise you merge a
stale `main`.

```shell
git checkout rak-main
git pull --ff-only
git merge main
# resolve conflicts if any, then:
git push origin rak-main
```

`--ff-only` means the pull only fast-forwards: your local rak-main should
never diverge from origin, and if it somehow has, the pull stops with an
error instead of silently creating a merge commit.

### Update a feature branch

As long as you are the only one working on the branch (pushed or not), rebase
is the cleanest way and keeps the history linear:

```shell
git checkout rak-main
git pull --ff-only
git checkout dev/<feature>
git rebase rak-main
git push --force-with-lease
```

Use `--force-with-lease` (not `--force`): it refuses to push if the remote has
commits you haven't fetched.

Safety nets: `git rebase --abort` restores the pre-rebase state; after a
finished rebase, `git reset --hard ORIG_HEAD` undoes it. Nothing is permanent
until you push.

If the rebase stops on a conflict, resolve it and continue:

```shell
git add <resolved_file>
git rebase --continue
```

If two people actively work on the same feature branch, either
coordinate the rebase (the other side runs `git pull --rebase`) or avoid
rewriting history and update the branch with a merge instead:

```shell
git checkout dev/<feature>
git merge rak-main
```

## 3. West Workspace Setup

```shell
# From the repo root: register the existing clone as the manifest repo
west init -l .
cd ..            # workspace root: ~/rak-arduino-zephyr
west update
```

### Fetch the Arduino API blob

The Arduino API sources are not a west project: upstream ships them as a
Zephyr *blob* (a downloaded archive) declared in this repo's
`zephyr/module.yml`, which is also what gives the module its name,
`arduino-api`. Without the blob every build stops at CMake configure time
with `Arduino API <version> must be downloaded with 'west blobs fetch'`.

```shell
west blobs fetch arduino-api
```

The blob lands in the repo itself, next to its `zephyr/module.yml`.

### Verification (from the workspace root)

```shell
west list | head           # zephyr + modules should be listed
west boards | grep -i rak  # rak4631 should appear
west blobs list arduino-api
cd ArduinoCore-zephyr
mkdir -p venv/bin && touch venv/bin/activate  # create an empty venv placeholder
# use a target defined in boards.txt
./extra/build.sh rak4631
```

### Loader snippets

List Zephyr snippets after `-S` to apply them to the loader: `debug`,
`rui-api` and `opt` come from `snippets/`. `rui-api` also brings in the RZI
stack and, on rak4631, the Zephyr BLE host: ArduinoBLE needs a loader without
it. `opt` shrinks the loader (SLID exports, no logging), so list `debug`
after it. On sysbuild boards such as rak4631 they reach the loader image only,
not MCUboot.

```shell
west patch clean
west patch -sm rzi clean
west patch -sm rzi -l zephyr/patches_arduino.yml apply
west patch apply
./extra/build.sh rak4631 -S rui-api       # RUI API and RZI (USP) LoRaWAN stack as well
./extra/build.sh rak4631 -S rui-api opt   # smaller loader
```

## 4. Memory Footprint Reports

```shell
west build -d build/rak4631_nrf52840 -t footprint
west build -d build/rak4631_nrf52840 -t ram_report
west build -d build/rak4631_nrf52840 -t rom_report
```

To save a report to a file:

```shell
west build -d build/rak4631_nrf52840 -t ram_report > ram_report.txt
```

## 5. Validation on RAK4631 + RAK19007

### Install arduino-cli

```shell
brew install arduino-cli
arduino-cli version   # verify the installation
```

### Install the Arduino Zephyr toolchain (one time)

```shell
arduino-cli core install arduino:zephyr_main@1.0.0
```

The official `arduino:zephyr_main` core supplies the cross compiler
referenced by `boards.txt` (`arm-zephyr-eabi` 1.0.1) and the
post-processing tools (`gen-rodata-ld`, `zephyr-sketch-tool`,
`zephyr-check-size`) that the `{runtime.tools.*}` recipes in
`platform.txt` resolve against.

### Build the llext-slid and mcuboot-serial tools (one time)

The official core does not ship `llext-slid`, which sketch builds run
after linking, or `mcuboot-serial`, which uploads use. Build them locally with
Go:

```shell
cd ~/rak-arduino-zephyr/ArduinoCore-zephyr
(cd tools/llext-slid && go build)
(cd tools/mcuboot-serial && go build)
```

`llext-slid` changes the sketch only when the loader was built with
the `opt` snippet, which exports the loader's symbols by SLID
(`CONFIG_LLEXT_EXPORT_BUILTINS_BY_SLID`). Point arduino-cli to both
tools in `platform.local.txt`:

```text
runtime.tools.llext-slid.path={runtime.platform.path}/tools/llext-slid
runtime.tools.mcuboot-serial.path={runtime.platform.path}/tools/mcuboot-serial
```

### Optional: use the in-repo host tools without installing core

To test the in-repo tools instead of the released binaries, build them
locally:

```shell
cd ~/rak-arduino-zephyr/ArduinoCore-zephyr
(cd tools/zephyr-sketch-tool && go build)
(cd tools/gen-rodata-ld && go build)
(cd tools/zephyr-check-size && go build)
```

Each binary is produced inside its own tool directory
(e.g. `tools/zephyr-sketch-tool/zephyr-sketch-tool`).

Then create a `platform.local.txt` file containing copies of the four
recipes from `platform.txt`, rewritten to use the in-repo binaries
instead of `{runtime.tools.*}`.
`arduino-cli` overrides the definitions in `platform.txt` with those in
`platform.local.txt`.

### Optional: use a local compiler via `boards.local.txt`

`./extra/build.sh` generates `boards.local.txt` (gitignored), which
`arduino-cli` merges over `boards.txt`. To compile with a locally
installed toolchain instead of the core-installed one, add:

```text
<board>.build.compiler_path=/path/to/zephyr-sdk/arm-zephyr-eabi/bin/
```

As with `platform.local.txt`, this override means local builds no
longer match CI.

### Register the core with arduino-cli (one time)

```shell
mkdir -p ~/Documents/Arduino/hardware/rak
ln -s ~/Documents/rak-arduino-zephyr/ArduinoCore-zephyr ~/Documents/Arduino/hardware/rak/zephyr
arduino-cli core list
```

The `rak:zephyr` core should now be listed.

### Build a sketch

```shell
cd ~/rak-arduino-zephyr/ArduinoCore-zephyr
./extra/build.sh rak4631
arduino-cli compile -b rak:zephyr:rak4631 -e sketch/blinky
```

This compiles `blinky.ino`.

Some sketches include third-party libraries. Install them once with
`arduino-cli lib install`. The RAK13800 library is installed from its git
repository, because the Library Manager only carries an old release. Git
installs are disabled by default, so enable them first:

```shell
arduino-cli config set library.enable_unsafe_install true
arduino-cli lib install "SparkFun SHTC3 Humidity and Temperature Sensor Library"
arduino-cli lib install ArduinoBLE
arduino-cli lib install --git-url https://github.com/RAKWireless/RAK13800-W5100S.git#1.0.4
```

If the Library Manager release was installed earlier, remove it first with
`arduino-cli lib uninstall RAK13800_W5100S`; otherwise arduino-cli finds two
copies of the same header.

### Flash layout

MCUboot, the loader and the sketch share the 1 MB flash of the RAK4631. The
layout is the same as in RZI:

| Partition | Address   | Size   | Contents                             |
| --------- | --------- | ------ | ------------------------------------ |
| mcuboot   | `0x00000` | 64 KB  | MCUboot                              |
| image-0   | `0x10000` | 384 KB | Loader, signed (image 1)             |
| image-1   | `0x70000` | 384 KB | Update slot for the loader (image 2) |
| user      | `0xd0000` | 160 KB | Sketch (image 3)                     |
| storage   | `0xf8000` | 32 KB  | Saved settings and LoRaWAN data      |

With `-S rui-api`, the last 8 KB of the storage (`0xfe000`) hold the LoRaWAN
context of RZI.

Uploads write the loader and the sketch directly to their partitions (single
bank). MCUboot can also install a signed loader from `image-1` (dual bank).
This slot is reserved for updates such as LoRaWAN FUOTA, which the core does
not support yet.

The layout is defined in
`variants/rak4631_nrf52840/rak4631_nrf52840_partitions.dtsi`.

### Flash with a RAKDAP1

A RAKDAP on the SWD pins can write MCUboot,
the loader and the sketch.

`./extra/build.sh` must have built the loader, because the commands take
MCUboot, the loader and the sketch address from that build. OpenOCD comes
with the core installed above. To use another one, set its folder in
`platform.local.txt`:

```text
runtime.tools.openocd-0.12.0-arduino1-static.path=/path/to/openocd
```

With `arduino-cli`:

```shell
# MCUboot
arduino-cli burn-bootloader -b rak:zephyr:rak4631 -P cmsis-dap

# Loader and sketch
arduino-cli compile -b rak:zephyr:rak4631 sketch/arduino_blinky
arduino-cli upload -b rak:zephyr:rak4631 -P cmsis-dap sketch/arduino_blinky
```

In the Arduino IDE, select the board and then
`Tools > Programmer > ARM CMSIS-DAP compatible`:

- `Tools > Burn Bootloader` writes MCUboot.
- `Sketch > Upload Using Programmer` writes the loader and the sketch. The
  normal `Upload` button still uses USB.

Each command leaves the other parts and the saved settings alone. The upload
writes the loader or the sketch only if it differs from the one on the board.
After a change of the flash map, write all three parts.

If OpenOCD reports `AP lock engaged`, the chip is locked, for example after a
failed MCUboot update. pyOCD unlocks it and writes MCUboot:

```shell
pyocd load -t nrf52840 firmwares/rak4631_nrf52840/mcuboot.hex
```

This erases the whole chip first, including the saved settings and the LoRaWAN
keys. Upload the loader and the sketch again afterwards.

### Update MCUboot over USB (burner app)

The burner app replaces the MCUboot on the board without a debug probe. It is
uploaded over USB in place of the loader, and then writes the MCUboot of the
last `./extra/build.sh` run. The sketch and the saved settings stay on the
board.

The board must already run an MCUboot built with the same signing key and
flash map. For the first install, or after a change of either, use a RAKDAP1.

Do not reset or unplug the board during the update: without a complete
MCUboot it no longer starts, and only a debug probe can recover it (see
"Flash with a RAKDAP1").

1. Upload the burner app:

   ```shell
   arduino-cli burn-bootloader -b rak:zephyr:rak4631 -P burner_app -p <port>
   ```

2. Wait for the green LED. If it changes once per second, MCUboot is up to
   date. If it blinks fast, the update failed: write MCUboot with a RAKDAP1.

3. Upload a sketch, which also puts back the loader that the burner app
   replaced. The port name may have changed:

   ```shell
   arduino-cli upload -b rak:zephyr:rak4631 -p <port> <sketch>
   ```

In the Arduino IDE, select the port and run `Tools > Burn Bootloader` with
`Tools > Programmer > Zephyr burner app (no programmer needed)`. When the LED
changes once per second, upload a sketch.

### Debug with a RAKDAP1

Breakpoints in a sketch need the static link mode: the debug file of a
dynamic sketch does not have the final addresses. In the Arduino IDE:

1. Select `Tools > Link mode > Static` and
   `Tools > Programmer > ARM CMSIS-DAP compatible`.
2. Turn on `Sketch > Optimize for Debugging`, which adds the debug info.
3. Run `Sketch > Upload Using Programmer`.
4. Click `Start Debugging`.

With `arduino-cli`:

```shell
arduino-cli compile -b rak:zephyr:rak4631:link_mode=static \
    --optimize-for-debug sketch/arduino_blinky
arduino-cli upload -b rak:zephyr:rak4631:link_mode=static -P cmsis-dap sketch/arduino_blinky
arduino-cli debug -b rak:zephyr:rak4631:link_mode=static -P cmsis-dap sketch/arduino_blinky
```

## 6. Building Zephyr Samples

```shell
west build -p -d samples/hello_arduino/build -b rak4631/nrf52840 samples/hello_arduino
```

## 7. How to use CI tools

The `extra/rak/` directory provides west commands that run the same checks as
the CI workflows, so problems can be caught locally before opening a PR.

### Install the required tools

```shell
${config:TOOLCHAIN_BASE}/bin/python3 -m pip install -r extra/rak/requirements.txt
brew install cppcheck  # rak-lint
brew install qemu      # rak-unit-check
```

### Local check commands

All commands compare the working tree against the merge-base of `rak-main` and
`HEAD`, so committed, staged, unstaged and untracked changes are all seen.

```shell
west rak-binary-check       # no unexpected binary files
west rak-black-check        # Python formatting (black)
west rak-clang-format       # C/C++ formatting (.clang-format style)
west rak-codespell          # spell check (codespell)
west rak-commit-check       # commit message format (commits since rak-main)
west rak-conflict-check     # no leftover merge conflict markers
west rak-editorconfig-check # .editorconfig compliance
west rak-license-check      # copyright + SPDX header check
west rak-lint -b build/<variant>  # cppcheck static analysis (C/C++)
west rak-newline-check      # files must end with a newline
west rak-ruff               # Python lint (ruff, .ruff.toml rules)
west rak-sample-check       # build the samples in samples/ (west build)
west rak-sketch-check       # compile the sketches in sketch/ (arduino-cli)
west rak-unit-check         # build/run the unit tests in test/unit (Twister)
west rak-whitespace-check   # no trailing whitespace
west rak-checkall           # all of the above + loader build
                            # (--quick skips build, lint, sketches, unit
                            # tests, samples)
```

`west rak-lint` requires a build directory: it checks the files found in its
`compile_commands.json` against the real Zephyr headers, Kconfig options and
devicetree macros of that build. Changed files not compiled in that build
(e.g. `cores/`, compiled per-sketch) are skipped with a warning. In
`west rak-checkall`, the lint therefore runs right after the loader build.

`west rak-sketch-check` compiles every sketch in `sketch/` with
`arduino-cli compile -b rak:zephyr:<board>` (default board: `rak4631`,
override with `-b`). It needs the setup of section 5: a built loader
(`./extra/build.sh <target>`), the in-repo host tools (`tools/*/go build`)
and the `rak:zephyr` core registered with arduino-cli. In
`west rak-checkall` it runs after the loader build with `-S rui-api`, again
after a rebuild without snippets, and for `rak4631` once more after a rebuild
with `-S rui-api opt`. The `rui-api` builds need the patches from "Loader
snippets" in section 3 to be applied first.

A sketch that needs a certain board or loader has a `sample.yaml`, in the same
format as in Zephyr:

```yaml
sample:
  name: rui_api_timer
tests:
  rak.sketch.rui_api_timer:
    platform_allow: rak4631/nrf52840
    filter: CONFIG_RAK_RUI_API
```

`west rak-sketch-check` skips the sketch if `platform_allow` does not list the
board, or if the Kconfig of the loader (`firmwares/<variant>/loader.config`)
does not match the `filter`. `platform_allow` takes the Zephyr board target
(`build.zephyr_target` in `boards.txt`), or several separated by spaces. A
sketch without a `sample.yaml` is always compiled.

The Arduino IDE and `arduino-cli compile` do not read this file: there, a
sketch that needs `rui-api` fails to compile against a loader without it.

`west rak-unit-check` runs `west twister -T test/unit` against the loader
last built for the board (default `mps2_an386`, override with `-b`), which
needs the cpputest snippet (`./extra/build.sh <target> -S cpputest`). Twister
runs the tests in QEMU on `mps2_an386` and only builds them on hardware
boards. `west rak-checkall` always runs them on `mps2_an386`, whatever `-b`
says: once with `-S cpputest` and once with `-S rui-api opt cpputest`. On
`mps2_an386` the rui-api snippet puts the SX1262 on emulated SPI and GPIO, so RZI
builds and boots but has no radio. The Zephyr Bluetooth host runs on an emulated
controller, where a test connects and disconnects with `rak/emul_bt_hci.h`.

Every command prints a summary line
(`Checked N file(s): X passed, Y failed - (Z ignored)`) and exits non-zero on
failure. Add `-v` to list the files being checked.

### CI workflows

The checks run automatically on GitHub for every pull request targeting
`rak-main` (nothing runs on local commits):

- `rak-checks` runs every `west rak-*` check (except `rak-lint`) as a
  separate step of a single job, so there is one checkout, one tool
  install (from `extra/rak/requirements.txt`) and one `west init` for
  all of them. Steps keep running after a failure, so a single CI run
  reports every problem at once. Adding a new check means adding one
  step to `.github/workflows/rak-checks.yml`.
- `rak-build` (PR + push to `rak-main`) builds the loader for
  target board in its own workflow: it needs the Zephyr
  toolchain container and takes far longer than the checks. It installs
  arduino-cli and the pinned `arduino:zephyr_main` core and builds the
  `llext-slid` tool first, then applies the RZI patches and then the
  core's own patches (`zephyr/patches.yml`). It builds the loader with
  `-S rui-api`, runs `west rak-lint` against the loader build's real
  headers and compiles the sketches in `sketch/` against that loader with
  `west rak-sketch-check`. It then rebuilds the `rak4631` loader without
  snippets and then with `-S rui-api opt`, and compiles the sketches again
  after each rebuild.
  Finally it builds the Zephyr samples with `west rak-sample-check`.
- `rak-unit-tests` (PR + push to `rak-main`) applies the same patches,
  builds the `mps2_an386` loader with `-S cpputest` and runs the unit
  tests in QEMU with `west rak-unit-check`, then repeats them with
  `-S rui-api opt cpputest`.

`rak-commit-check` requires every commit subject to match
`<scope>: <description>` (e.g. `variants: rak4631: add board defs`) and every
message line to be 10–80 characters long.

Upstream sync merges (section 2) are normally pushed directly to `rak-main`
and never see these PR checks. If branch protection ever forces the sync
through a PR, add the `upstream-sync` label to it: `rak-checks` skips labeled
sync PRs (upstream content follows Arduino's conventions, not the RAKwireless rules),
while `rak-build` still runs.

### Running the checks in Docker (CI parity)

To run the checks in the same container images the CI uses (instead of the
host toolchain), use the wrapper script:

```shell
./extra/rak/docker-check.sh              # full rak-checkall incl. loader build
./extra/rak/docker-check.sh --quick      # checks only, skip the build
./extra/rak/docker-check.sh rak-lint -v  # any single west command
```
