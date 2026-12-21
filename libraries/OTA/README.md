# OTA

Downloads a firmware update over the network and installs it on an Arduino
board running the Zephyr core.  Two kinds of update:

- **Sketch only** — downloads the sketch binary and stores it on QSPI.  On
  the next boot the Zephyr loader replaces the running sketch with it.
- **Loader + sketch** (STM32H7 boards: GIGA R1, Portenta H7, Opta, Nicla
  Vision) — downloads a bundle with the Zephyr loader and the sketch.  On the
  next boot the Arduino bootloader (the one shipped with the board, also used
  by the mbed core) writes it to internal flash.  Use it when the core
  version changed, since a sketch must run on the loader it was built for.
- **MCUboot boards** — the sketch is part of the loader
  image, so sketch and full updates are the same: the examples stream the
  signed image into MCUboot's secondary slot and MCUboot installs it on the
  next boot.

This is a pull model: the sketch downloads the update when it decides to.
Nothing appears in the IDE port list, and the board only updates when your
sketch runs the OTA code.

## Requirements

- The examples download with the
  [ArduinoHttpClient](https://github.com/arduino-libraries/ArduinoHttpClient)
  library: install it from the Library Manager.
- The loader must be built with `CONFIG_OTA=y` (the default on the boards
  above).
- Except on MCUboot boards: run `FlashFormat` (in `libraries/Storage/examples/`)
  once before using OTA.
  It creates the MBR partition table and formats the FAT filesystems on QSPI
  that both the Zephyr loader and the bootloader depend on.

## Quick start

1. Build the update, e.g. the Blink example, with **Sketch > Export Compiled
   Binary** (or `arduino-cli compile -e`).  The update files land in
   `<sketch folder>/build/<fqbn>/` (see below).
2. Start an HTTP server that serves that folder (see below).
3. Open the OTA example and set:
   - `OTA_FULL`: `0` for a sketch-only update, `1` for loader + sketch;
   - `server`: the IP address of your computer (not the board).  The
     computer and the board must be on the same network, and the
     computer's firewall must allow incoming connections on port 8000;
   - `path`: the update file name, if it is not Blink;
   - the WiFi credentials in `arduino_secrets.h` (OTAWiFi only).
4. Upload the OTA example over USB, open the Serial Monitor and send `u`.  It
   downloads the update, reboots, and the board then runs Blink.

The downloaded sketch replaces the running one.  **A sketch without OTA code
cannot be updated over the air again**, so put the download code of the
example in your own sketch, behind a trigger of your choice (a button, a
Serial command as in the examples, an MQTT message, ...).  Don't download the
sketch that is already running from `setup()`: it would update itself again on
every boot.

## Update files

Every build writes these files to the build folder, named after the sketch:

| File | Use |
|---|---|
| `<sketch>.ino.elf-zsk.bin` | sketch-only update (`OTA_SKETCH`) |
| `<sketch>.ino.elf-zsk.bin-bundle.bin` | loader + sketch update (`OTA_LOADER`) |
| `<sketch>.ino.signed.elf-zsk.bin` | MCUboot boards, either type: loader + sketch, signed (`<sketch>.ino.signed.bin-zsk.bin` with `link_mode=static`) |
| `*.ota`, `*.lzss.ota` | Arduino Cloud OTA format, **not** used by these examples |

Serve the build folder directly and request `/<sketch>.ino.elf-zsk.bin` (or
`-bundle.bin`): no copying or renaming, just rebuild and trigger the update.

### Build with export, so the folder is known

Build with **Sketch > Export Compiled Binary** in the IDE, or with `-e`
(`--export-binaries`) on the command line:

```
arduino-cli compile -e -b arduino:zephyr_main:giga <sketch folder>
```

The build output is then copied to a fixed folder inside the sketch,
`<sketch folder>/build/<fqbn with ':' replaced by '.'>/`, e.g.
`MySketch/build/arduino.zephyr_main.giga/`.  Start the HTTP server on that
folder once and leave it running; every export overwrites the files in place.

A plain **Verify** (or `arduino-cli compile` without `-e`) builds in a
temporary folder whose name is a hash, e.g. on Windows
`C:\Users\<you>\AppData\Local\arduino\sketches\<hash>\`.  It is printed on
the `OTA:` line of the build output (enable **File > Preferences > Show
verbose output during compile** if it is not shown), and it changes when the
sketch path or the board changes.

## Serving the files

Any HTTP server works, as long as it returns the file with a
`Content-Length: ` header spelled exactly so (ArduinoHttpClient ignores
`content-length:`).  With Python 3:

```
python3 -m http.server 8000 --directory "<build folder>"
```

On Windows the command is often `python` or `py` instead of `python3`.
Without `--directory`, the server serves the folder it is started from.

## Library API

The library only stores and installs an update; getting the bytes is up to
the sketch (HTTP, MQTT, a file on SD, ...).  The examples download over HTTP
with ArduinoHttpClient.

```cpp
#include <ota.h>

ota_write_begin(OTA_SKETCH, size);   // or OTA_LOADER; size of the whole file
ota_write(buf, len);                 // repeat until all the bytes are written
ota_write_end();                     // fails if the size does not match
ota_sketch_ready();                  // or ota_loader_ready()
ota_sketch_start();                  // or ota_loader_start(); reboots
```

`ota_write*()` return 0 or a negative errno, `ota_*_ready()` 0 or a negative
value, `ota_*_start()` does not return (see `src/api/ota.h`).  Nothing is
installed until `ota_*_ready()` succeeds.  `ota_write_end()` deletes an
incomplete file, and until it is called `ota_*_ready()` refuses the update.
After a reset in the middle of a download, start again from
`ota_write_begin()`: don't call `ota_*_ready()` on what was left on disk.

## Notes

- `millis()` counts from the loader's boot, not from the sketch start.
  After a sketch-only update the loader spends a few seconds installing it
  before the sketch runs, so a guard like
  `while (!Serial && millis() < 5000)` may already have expired.  Measure
  from the start of `setup()` instead:
  `unsigned long t = millis(); while (!Serial && millis() - t < 5000) {}`.
- The download is plain HTTP, with no authentication and no signature.
  Use it only on a network you trust.

## Failed updates on MCUboot boards

MCUboot swaps an update in as a test (swap-using-offset):

- A truncated download or a file that is not an MCUboot image is refused by
  `ota_write_end()` or `ota_*_ready()`; nothing changes.
- An image whose hash or signature does not verify is erased by MCUboot and
  the running sketch keeps booting.
- A valid image runs once as a test, on the boot right after the update, and
  must call `ota_confirm()` within `CONFIG_LOADER_TRIAL_WINDOW_MS` (60 s). If
  it does not, or the board resets before that (a crash, or the watchdog after
  a lockup), MCUboot swaps the previous image back.
- Until the running image is confirmed, `ota_write_begin()` fails with
  `-EBUSY`: slot1 holds the image to revert to.
- A USB upload (double-tap reset, or `arduino-cli upload`) always overwrites
  the running image for good, without a swap, also during the trial. The
  1200-bps touch of `arduino-cli upload` confirms the image in its trial, so
  the previous one is not swapped back first; a double tap without a download
  still swaps it back.

Use `<sketch>.ino.signed.elf-zsk.bin` (`<sketch>.ino.signed.bin-zsk.bin`
with `link_mode=static`), not the `.signed.dfu.` copy: that one is padded for
USB uploads.

**The update must call `ota_confirm()`.**  A sketch without it, such as
Blink, is swapped back after the trial window.  On MCUboot boards, export an
update that contains the OTA code and calls `ota_confirm()`, as the examples
do.  Don't make the confirmation wait for the Serial Monitor: the examples
wait for it 5 s at most, as the image must confirm within the window even with
nobody watching.

## Examples

- **OTAWiFi** — sketch or loader + sketch update over WiFi (`OTA_FULL`).
- **OTAEthernet** — sketch or loader + sketch update over Ethernet, DHCP
  (`OTA_FULL`).
