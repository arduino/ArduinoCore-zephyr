[![Default branch status](https://github.com/arduino/ArduinoCore-zephyr/actions/workflows/package_core.yml/badge.svg?branch=main&event=push)](https://github.com/arduino/ArduinoCore-zephyr/actions/workflows/package_core.yml)
![Tool status](https://img.shields.io/endpoint?url=https://arduino.github.io/core-ci-builds/badges/arduino_zephyr_main_tools.json)

# 🪁 Arduino Core for Zephyr

This repository is a downstream fork of the [Arduino Core for Zephyr RTOS-based
boards](https://github.com/zephyrproject-rtos/arduino-core-zephyr) that
includes support for Arduino software tools, allowing it to be seamlessly used
by the [Arduino IDE](https://docs.arduino.cc/software/ide/),
[Arduino CLI](https://docs.arduino.cc/arduino-cli/) and
[Arduino App Lab](https://docs.arduino.cc/software/app-lab/).

This core is designed to replace the [mbed OS-based Arduino
Core](https://github.com/arduino/ArduinoCore-mbed) on all the devices it
supported, and to provide a more modern and flexible foundation for current and
future Arduino boards by allowing the use of Zephyr RTOS features and APIs.

## 🧐 What is Zephyr?

[Zephyr RTOS](https://zephyrproject.org/) is an open-source, real-time operating system designed for
low-power, resource-constrained devices. It's modular, scalable, and supports multiple
architectures.

![Zephyr RTOS Logo](doc/zephyr_logo.jpg)

## ⚙️ Installation

Install the core and its toolchains via Board Manager:

* Download and install the latest [Arduino IDE](https://www.arduino.cc/en/software) (only versions
  `2.x.x` are supported).
* Open the *'Settings / Preferences'* window.
* Open the *'Boards Manager'* from the side menu and search for *'Zephyr'*.
* Install the *'Arduino Zephyr Boards'* platform (or the *'Arduino Uno Q Boards'* platform if you
  have an Arduino UNO Q).

## 🏗️ First Use

The first time you use a Zephyr board, the *Zephyr loader* must be installed on
the board. Since release 0.90.0 this procedure is fully automated and the
loader will be installed automatically when you upload your first sketch.

> [!NOTE]
> The Arduino Portenta C33 needs a bootloader update to work with the Zephyr
> core. For this board, the update *must be performed manually* the first time,
> as described in [Update the board bootloader](#update-the-board-bootloader).

> [!NOTE]
> After the initial setup, future sketches will be loaded automatically without
> needing to reset the board. Each sketch update will also reflash the loader
> if a different version is detected.

### Update the board bootloader

The board bootloader can be restored or updated as follows:

* Put the board in bootloader mode by double-clicking the RESET button.
* Select `Zephyr burner app (no programmer needed)` from the `Programmers` menu.
* Run the `Burn Bootloader` option from the IDE/CLI.

This uploads a *bootloader updater* ("burner app"), which rewrites the original bootloader without
the need for a hardware programmer. The LED blinks slowly on success, fast on failure; the loader is
then installed by the next sketch upload. For more information, see the
[Bootloader Updater README](burner/README.md) and
[Updater design](documentation/burn_bootloader.md).

> [!NOTE]
> Selecting a hardware programmer (CMSIS-DAP, STLINK, J-Link) instead makes
> `Burn Bootloader` restore the board's original bootloader via SWD, as in the
> Mbed core.

## 📚 Libraries

A number of libraries are bundled with the core, and many more external
[Arduino libraries](https://github.com/arduino-libraries) are already compatible
with it, with the list growing all the time.

If you find a library that does not work as expected, please report it in
[this discussion](https://github.com/arduino/ArduinoCore-zephyr/discussions/496)
or [open an issue](https://github.com/arduino/ArduinoCore-zephyr/issues).

## 🧢 Under the hood

Unlike traditional Arduino implementations, where the final output is a standalone binary loaded by
a bootloader, this core generates a freestanding `elf` file. This file is dynamically loaded by a
precompiled Zephyr firmware, referred to as the `loader`.

The `loader` is responsible for managing the interaction between your sketches and the underlying
Zephyr system. After the initial bootloader installation, the `loader` takes over the sketch loading
process automatically.

To ensure flexibility, the `loader` project is designed to be generic. Any necessary modifications
for specific boards should be made in the corresponding "DTS overlay" or a special "fixup" file,
using appropriate guards to maintain compatibility.

The behavior of the `loader` can be adjusted through the `Mode` menu of the IDE:

* `Standard`: The sketch is loaded automatically.
* `Debug`: The user must type `sketch` in Zephyr's shell, which is accessible via the default
  Serial.

The most important components of this project are:

* [Zephyr based loader](/loader)
* [Actual core](/cores/arduino) with [variants](/variants) and the usual [platform](/platform.txt)
  and [boards](/boards.txt) TXT files
* The official [ArduinoCore-API](https://github.com/arduino/ArduinoCore-API)
* [LLEXT](https://docs.zephyrproject.org/latest/services/llext/index.html) as the glue layer between
  sketch and loader
* [zephyr-sketch-tool](/tools/zephyr-sketch-tool) for packaging the sketch binary

## 📖 Documentation

The [documentation](documentation) folder covers working on the core itself. Start from
[Development setup](documentation/development_setup.md): Zephyr build environment, loader build
and flash, using a development core in the Arduino IDE/CLI and App Lab, adding a new board.

* Boards: [Adding custom boards/variants](documentation/variants.md),
  [Dynamic pinmux](documentation/dynamic_pinmux.md),
  [Using external Arduino libraries](documentation/arduino_libs.md)
* MCUboot boards: [MCUboot update flows](documentation/mcuboot_update_flows.md),
  [MCUboot hooks](documentation/mcuboot_hooks.md),
  [MCUboot signing key](documentation/mcuboot_signing_key.md),
  [Loader + sketch squashing](documentation/loader_sketch_squash.md),
  [Burn Bootloader](documentation/burn_bootloader.md)
* Testing: [native_sim and the MCUboot simulator](documentation/native_sim.md)
* [Troubleshooting](documentation/troubleshooting.md)

## 🐛 Bug Reporting

Before filing a bug report, have a look at [Troubleshooting](documentation/troubleshooting.md)
for common issues and their solutions.

To report a bug, open the [issues](/../../issues) and follow the instructions. Any issue opened
without the needed information will be discarded.

## 🙌 Contributions

Contributions are always welcome. The preferred way to receive code contribution is by submitting a
[Pull request](/../../pulls).

## 🌟 Acknowledgments

This effort would have been very hard without the [GSoC project](/README.gsoc.md), the Zephyr
community and all the contributors to this repo. Thanks to everyone who has contributed to this
project!
