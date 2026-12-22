# Development setup

How to work on the core from its sources: set up the Zephyr build environment, build and flash
the loader, use the development core in the Arduino software, and add a new board.

## Shortcut: using the Core in Arduino IDE/CLI without installing Zephyr

> [!TIP]
>
> If you are only interested in developing features in the [core](/cores/arduino)
> or [libraries](/libraries), and do not want to set up a full Zephyr build
> environment, you can use the [`sync-zephyr-artifacts`](/tools/sync-zephyr-artifacts)
> utility to download a pre-built version of the files needed to compile
> sketches and flash the loader.
>
> To do so, after cloning this repo, compile the `sync-zephyr-artifacts`
> utility via `go build` and run it as `sync-zephyr-artifacts <path-to-core>`
> to retrieve the precompiled files for the current revision of the core.
>
> Next, follow the instructions in
> [Using the Core in Arduino IDE/CLI](#using-the-core-in-arduino-idecli) or
> [Using the Core in the Arduino App Lab](#using-the-core-in-the-arduino-app-lab) to start using the
> core in your preferred Arduino software. Remember to
> [update the loader on your board](#flash-the-loader) as well.

## Setup a Zephyr build environment

In this section, we’ll guide you through setting up your environment to work on and update the
Zephyr core.

Shell scripts are available to simplify the installation process (Windows is not directly supported
at the moment 😔, but there are some tricks - see below).

### Prerequisites

Before running the installation script, ensure that Python, `pip` and `venv` are installed on your
system. The script will automatically install `west` and manage the necessary dependencies.

#### On Ubuntu or similar apt-based distros

```bash
sudo apt install python3-pip python3-setuptools python3-venv build-essential git cmake ninja-build zstd jq rsync
```

#### On macOS

Make sure you have Homebrew installed. Then run:

```bash
# Install Xcode Command Line Tools (needed for compilers and make)
xcode-select --install

# Install required tools and libraries
brew install python cmake ninja zstd jq git
```

Note: Homebrew’s Python installation already includes `pip`, `setuptools` and `venv`.

#### On Windows

Building natively on Windows is not currently supported; however, it is possible to setup and build
the loader using [WSL](https://learn.microsoft.com/windows/wsl/about). Once you have that installed,
you will need to follow these instructions as if you had Ubuntu.

There are two strategies to set up the sources for building the loader on Windows:

1) Install the sources in the native Windows filesystem (NTFS, FAT32, etc) and within WSL, cd to the
   root directory where you installed your sources, like: `/mnt/d/github/ArduinoCore-zephyr`.
2) Install the sources within the WSL file system, like: `~/git/ArduinoCore-zephyr`

There are pros and cons to both strategies:

1) Builds on the native Windows file system are relatively very slow, but once done, you can use the
   results directly within the Arduino IDE.
2) Builds on WSL's file system are a lot faster, however, you need to copy the resulting build back
   to somewhere in your Windows directory structure. Use this location in the Arduino IDE as
   mentioned below in the [Using the Core in Arduino IDE/CLI](#using-the-core-in-arduino-idecli)
   section.

### Run the `bootstrap` script

```bash
cd ArduinoCore-zephyr
./extra/bootstrap.sh
```

This will take care of installing `west`, the Zephyr build tool. It will then
download all packages required for a Zephyr build in addition to the toolchains
in the Zephyr SDK.

> [!NOTE]
> `bootstrap.sh` installs, for each toolchain the boards need, the Zephyr SDK version the core is
> validated with, as listed in the `toolsDependencies` of `extra/artifacts/_common.json`.

## Regenerate the compiled core files

### Build the Loader

The loader is compiled for each board by running the `./extra/build.sh` script.
The target can be specified either with the Arduino board name (as defined in
boards.txt), or with the Zephyr board name and any additional arguments that
may be required by the Zephyr build system.

For example, to build for the Arduino Portenta H7, you can use either the
Arduino name:

```bash
./extra/build.sh portentah7
```

or the Zephyr board target:

```bash
./extra/build.sh arduino_portenta_h7//m7
```

The firmwares will be copied to the [firmwares](/firmwares)/`<variant>` folder, and the
associated variant will be updated.

### Flash the Loader

To flash the loader, run:

```bash
west flash -d build/<variant-name>
```

The `<variant-name>` appears in the build output when you run the build script. For example:

```bash
% ./extra/build.sh portentah7

Build target: arduino_portenta_h7@1.0.0//m7
Build variant: arduino_portenta_h7_stm32h747xx_m7
-- west build: generating a build system
...
```

In this case, you would flash with:

```bash
west flash -d build/arduino_portenta_h7_stm32h747xx_m7
```

With the core properly installed, as detailed below, uploading any sketch from
the IDE/CLI also flashes the new loader, since its version differs from the one
on the board.

### Boards with MCUboot

A variant enables MCUboot with `SB_CONFIG_BOOTLOADER_MCUBOOT=y` in its
`variants/<variant>/sysbuild.conf`. `./extra/build.sh` then also builds MCUboot
as a sysbuild image, in `build/<variant>/mcuboot`, and saves it as
`firmwares/<variant>/mcuboot.hex`. The MCUboot configuration is in
[mcuboot](/mcuboot): `prj.conf` for every board, and the board's own
`boards/<board>.conf` and `.overlay`.

MCUboot only boots signed images. Pass the signing key with `--key`:

```bash
./extra/build.sh <board> --key <path/to/key.pem>
```

Without it, the publicly known MCUboot development key is used, which is not
suitable for production. The key is copied to `firmwares/<variant>/` and
set as `build.signing_key`, to sign the sketches as well. See
[MCUboot signing key](mcuboot_signing_key.md), [MCUboot update flows](mcuboot_update_flows.md)
and [Loader + sketch squashing](loader_sketch_squash.md).

### Build the Bootloader Updater

For boards with a separate bootloader (`firmwares/<variant>/bootloader.hex`, or
MCUboot enabled in sysbuild), `./extra/build.sh` also builds the firmware
uploaded by the `Zephyr burner app` programmer from [burner](/burner), as the
`burner` sysbuild image in `build/<variant>/burner`, and saves it as
`firmwares/<variant>/burner.bin` (`burner.signed.bin` under MCUboot, which
only boots signed images). The burner embeds the MCUboot image built by
sysbuild, if any, or else the prebuilt `bootloader.hex`. See [Burn Bootloader](burn_bootloader.md).

### Using the Core in Arduino IDE/CLI

After running the `bootstrap.sh` script, you can create a symlink from the
`ArduinoCore-zephyr` folder to `${sketchbook}/hardware/arduino-git/zephyr`,
or manually copy the whole folder to that location.

> [!IMPORTANT]
> Make sure the final location of the `boards.txt` file is exactly
> `${sketchbook}/hardware/arduino-git/zephyr/boards.txt`.
>
> The `zephyr` folder name above is used as part of the FQBN architecture
> (`packager:architecture:board`) and is considered for library
> compatibility checks.
> Using a different architecture folder name may result in:
>
> - an unsupported FQBN (e.g. `arduino-git:wrong_zephyr_folder:unoq`)
> - architecture-specific libraries (e.g. `architectures=zephyr`) not being selected

Once this is done, your development folder will appear in the IDE/CLI package
list as `arduino-git:zephyr`, and the Fully Qualified Board Name (FQBN) to use
will be `arduino-git:zephyr:name_from_boards_txt`.

Remember to also install and/or update the officially published core in the IDE Board Manager to get
the latest tools and dependencies. See [Installation](../README.md#️-installation).

### Using the Core in the Arduino App Lab

> [!WARNING]
> Arduino App Lab expects a hardcoded FQBN (`arduino:zephyr:unoq` for the UNO Q), so the
> [technique used for Arduino IDE/CLI](#using-the-core-in-arduino-idecli) **does not** work. A small
> workaround is required.

1. Disable the release core

```bash
mv ~/.arduino15/packages/arduino/hardware/zephyr ~/.arduino15/packages/arduino/hardware/zephyr.disable
```

This ensures the installation of the development version of the core will be used instead of the
release installation.

1. Install your custom core

Place your custom core in the following path:

```bash
~/Arduino/hardware/arduino/zephyr
```

1. Flash the new loader

Build the loader from your custom core, then upload any sketch: the loader
version differs from the release one, so it is flashed together with the
sketch. For example, on UNO Q:

```bash
arduino-cli compile -u -b arduino:zephyr:unoq -p <port> <sketch>
```

#### Revert to release core

If you want to use the official core again, change the directory names so the one in `~/.arduino15`
is `zephyr`, and the one in your sketchbook's hardware folder is `zephyr.disable`:

```bash
mv ~/.arduino15/packages/arduino/hardware/zephyr.disable ~/.arduino15/packages/arduino/hardware/zephyr
mv ~/Arduino/hardware/arduino/zephyr ~/Arduino/hardware/arduino/zephyr.disable
```

## Adding a new target

> [!TIP]
>
> While Zephyr supports a lot of different hardware targets, only the few
> currently used by the Arduino core are installed by default. To add the
> support for every Zephyr target to your workspace, run the following
> commands:
>
> ```bash
> . venv/bin/activate
> west config -d manifest.project-filter
> west sdk install
> west update
> ```

To add a new board that is already supported by mainline Zephyr with the target `$your_board`,
follow these steps:

- Get the variant name from your board by running `extra/get_variant_name.sh $your_board`.
- Create a folder in the [`variants/`](/variants) directory with the same name as the variant for
  your new board.
- Create the DTS `<variant>.overlay` and Kconfig `<variant>.conf` files in that directory.

  The overlay must include:
  - A flash partition called `user_sketch`, typically located near the end of the flash.
  - A `zephyr,user` section containing the description for GPIOs, Analog, UART, SPI and I2C devices.
    Feel free to leave some fields empty in case Zephyr support is missing. This will result in some
    APIs not being available at runtime (eg. `analogWrite` if PWM section is empty).

  The Kconfig file must include any board-specific options required by this target.
- Build the Loader: run `./extra/build.sh $your_board` (with any additional arguments as required)
  and start debugging the errors. :grin:
- Update the `boards.txt`: add an entry for your board, manually filling the required fields.

  Make sure to set:
  - `build.zephyr_target` and `build.zephyr_args` to the arguments used in the `build.sh` call;
  - `build.zephyr_hals` to the (space-separated list of) HAL modules required by the board;
  - `build.variant` to the variant name identified above.
- Implement touch support: if your board supports the "1200bps touch" method, implement
  `_on_1200_bps` in a file located inside the variant folder of your board.

See [Adding custom boards/variants](variants.md) for the overlay and the pin map in detail.
